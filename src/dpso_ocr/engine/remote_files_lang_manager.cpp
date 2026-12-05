#include "engine/remote_files_lang_manager.h"

#include <cassert>

#include "dpso_json/json.h"

#include "dpso_net/download_file.h"
#include "dpso_net/error.h"
#include "dpso_net/get_data.h"

#include "dpso_utils/os.h"
#include "dpso_utils/sha256.h"
#include "dpso_utils/sha256_file.h"
#include "dpso_utils/str.h"

#include "engine/lang_code_validator.h"
#include "engine/lang_manager_error.h"


namespace dpso::ocr {


[[noreturn]]
static void rethrowNetErrorAsLangManagerError(
    const std::string& message)
{
    try {
        throw;
    } catch (net::ConnectionError&) {
        throw LangManagerNetworkConnectionError{message};
    } catch (net::Error&) {
        throw LangManagerError{message};
    }
}


RemoteFilesLangManager::RemoteFilesLangManager(
        std::string_view dataDir,
        std::string_view fileExt,
        std::string_view userAgent,
        std::string_view infoFileUrl,
        const std::vector<std::string>& localLangCodes)
    : dataDir{dataDir}
    , fileExt{fileExt}
    , userAgent{userAgent}
    , infoFileUrl{infoFileUrl}
{
    langInfos.reserve(localLangCodes.size());
    for (const auto& langCode : localLangCodes) {
        const auto filePath = getFilePath(langCode);

        std::int64_t fileSize;
        try {
            fileSize = os::getFileSize(filePath);
        } catch (os::Error& e) {
            throw LangManagerError{str::format(
                "Can't get size of \"{}\": {}", filePath, e.what())};
        }

        langInfos.push_back(
            {langCode, LangState::installed, {-1, fileSize}, {}});
    }
}


bool RemoteFilesLangManager::shouldIgnoreLang(
    std::string_view /*langCode*/) const
{
    return false;
}


int RemoteFilesLangManager::getNumLangs() const
{
    return langInfos.size();
}


std::string RemoteFilesLangManager::getLangCode(int langIdx) const
{
    return langInfos[langIdx].code;
}


std::string RemoteFilesLangManager::getLangName(int langIdx) const
{
    return getLangName(langInfos[langIdx].code);
}


LangManager::LangState RemoteFilesLangManager::getLangState(
    int langIdx) const
{
    return langInfos[langIdx].state;
}


RemoteFilesLangManager::LangSize
RemoteFilesLangManager::getLangSize(int langIdx) const
{
    return langInfos[langIdx].size;
}


void RemoteFilesLangManager::fetchExternalLangs()
{
    clearRemoteLangs();

    for (const auto& remoteLangInfo : getRemoteLangs(
            infoFileUrl, userAgent))
        if (!shouldIgnoreLang(remoteLangInfo.code))
            addRemoteLang(remoteLangInfo);
}


void RemoteFilesLangManager::installLang(
    int langIdx, const ProgressHandler& progressHandler)
{
    auto& langInfo = langInfos[langIdx];

    if (langInfo.state == LangState::installed)
        return;

    try {
        os::makeDirs(dataDir);
    } catch (os::Error& e) {
        throw LangManagerError{str::format(
            "Can't create directory \"{}\": {}", dataDir, e.what())};
    }

    const auto filePath = getFilePath(langInfo.code);

    // Note that we can't assume that the file size or SHA-256 from
    // the JSON info is still relevant to the downloaded language,
    // because the files on the remote server can change at any time
    // after the JSON info is fetched.

    // We get the file size from the download progress handler as an
    // optimization to avoid querying the file system after the
    // download is complete.
    std::int64_t fileSize{};

    // Calculating SHA-256 during downloading is an optimization to
    // avoid a separate SHA-256 pass for the downloaded file in
    // getSha256HexDigestWithCaching().
    Sha256 sha256;
    bool canceled{};

    assert(langInfo.size.external >= 0);

    try {
        net::downloadFile(
            langInfo.url,
            userAgent,
            filePath,
            [&](std::int64_t curSize,
                std::optional<std::int64_t> totalSize,
                const std::uint8_t* chunk,
                std::int64_t chunkSize)
            {
                fileSize = curSize;
                sha256.update(chunk, chunkSize);

                if (!progressHandler)
                    return true;

                // If totalSize (the "Content-Length" HTTP header
                // field) is unavailable, fall back to the size from
                // the JSON info. We don't rely on the JSON size
                // unconditionally, as it may be outdated (e.g., when
                // the file on the server is updated after JSON is
                // fetched).
                const auto size = totalSize.value_or(
                    langInfo.size.external);

                const auto progress = size == 0
                    ? 100
                    : (static_cast<float>(curSize) / size * 100);

                canceled = !progressHandler(progress);
                return !canceled;
            });
    } catch (net::Error& e) {
        rethrowNetErrorAsLangManagerError(str::format(
            "Can't download \"{}\" to \"{}\": {}",
            langInfo.url, filePath, e.what()));
    }

    if (canceled)
        return;

    langInfo.state = LangState::installed;
    langInfo.size.local = fileSize;

    const auto sha256Digest = sha256.getDigest();

    try {
        saveSha256File(
            filePath,
            str::toHex(sha256Digest.data(), sha256Digest.size()));
    } catch (Sha256FileError&) {
        // Don't treat this as an error, as the language is in fact
        // already installed. Instead, we will handle the same error
        // when loading SHA-256 via getSha256HexDigestWithCaching() in
        // fetchExternalLangs().
    }
}


void RemoteFilesLangManager::removeLang(int langIdx)
{
    auto& langInfo = langInfos[langIdx];

    if (langInfo.state == LangState::notInstalled)
        return;

    const auto filePath = getFilePath(langInfos[langIdx].code);

    try {
        os::removeFile(filePath);
    } catch (os::Error& e) {
        throw LangManagerError{str::format(
            "Can't remove \"{}\": {}", filePath, e.what())};
    }

    if (langInfo.size.external != -1) {
        langInfo.state = LangState::notInstalled;
        langInfo.size.local = -1;
    } else
        langInfos.erase(langInfos.begin() + langIdx);

    try {
        removeSha256File(filePath);
    } catch (Sha256FileError&) {
    }
}


std::vector<RemoteFilesLangManager::RemoteLangInfo>
RemoteFilesLangManager::parseJsonFileInfos(std::string_view jsonData)
{
    const auto fileInfos = json::Array::load(jsonData);

    std::vector<RemoteLangInfo> result;
    result.reserve(fileInfos.getSize());

    for (std::size_t i{}; i < fileInfos.getSize(); ++i) {
        const auto fileInfo = fileInfos.getObject(i);

        try {
            const auto code = fileInfo.getStr("code");
            try {
                validateLangCode(code);
            } catch (LangCodeError& e) {
                throw json::Error{str::format(
                    "Invalid code \"{}\": {}", code, e.what())};
            }

            const auto size = fileInfo.getInt("size");
            if (size < 0)
                throw json::Error{"Size < 0"};

            result.push_back(
                {
                    std::string{code},
                    std::string{fileInfo.getStr("sha256")},
                    size,
                    std::string{fileInfo.getStr("url")}});
        } catch (json::Error& e) {
            throw json::Error{str::format(
                "File info at index {}: {}", i, e.what())};
        }
    }

    return result;
}


std::vector<RemoteFilesLangManager::RemoteLangInfo>
RemoteFilesLangManager::getRemoteLangs(
    std::string_view infoFileUrl, std::string_view userAgent)
{
    std::string jsonData;
    try {
        jsonData = net::getData(infoFileUrl, userAgent);
    } catch (net::Error& e) {
        rethrowNetErrorAsLangManagerError(str::format(
            "Can't get data from \"{}\": {}",
            infoFileUrl, e.what()));
    }

    try {
        return parseJsonFileInfos(jsonData);
    } catch (json::Error& e) {
        throw LangManagerError{str::format(
            "Can't parse JSON info file from \"{}\": {}",
            infoFileUrl, e.what())};
    }
}


void RemoteFilesLangManager::clearRemoteLangs()
{
    for (auto iter = langInfos.begin(); iter < langInfos.end();) {
        if (iter->state == LangState::notInstalled) {
            iter = langInfos.erase(iter);
            continue;
        }

        iter->state = LangState::installed;
        iter->size.external = -1;
        iter->url.clear();

        ++iter;
    }
}


void RemoteFilesLangManager::mergeRemoteLang(
    LangInfo& langInfo, const RemoteLangInfo& remoteLangInfo)
{
    assert(langInfo.code == remoteLangInfo.code);

    // Old remote langs should be cleared before adding new ones.
    assert(langInfo.state == LangState::installed);

    langInfo.size.external = remoteLangInfo.size;
    langInfo.url = remoteLangInfo.url;

    // As an optimization, don't calculate SHA-256 if file sizes are
    // different.
    if (langInfo.size.local != remoteLangInfo.size) {
        langInfo.state = LangState::updateAvailable;
        return;
    }

    const auto filePath = getFilePath(langInfo.code);

    try {
        if (getSha256HexDigestWithCaching(filePath)
                != remoteLangInfo.sha256)
            langInfo.state = LangState::updateAvailable;
    } catch (Sha256FileError& e) {
        throw LangManagerError{str::format(
            "Can't get SHA-256 of \"{}\": {}", filePath, e.what())};
    }
}


void RemoteFilesLangManager::addRemoteLang(
    const RemoteLangInfo& remoteLangInfo)
{
    for (auto& langInfo : langInfos)
        if (langInfo.code == remoteLangInfo.code) {
            mergeRemoteLang(langInfo, remoteLangInfo);
            return;
        }

    langInfos.push_back(
        {
            remoteLangInfo.code,
            LangState::notInstalled,
            {remoteLangInfo.size, -1},
            remoteLangInfo.url});
}


std::string RemoteFilesLangManager::getFilePath(
    const std::string& langCode) const
{
    return os::joinPath({dataDir, langCode + fileExt});
}


}
