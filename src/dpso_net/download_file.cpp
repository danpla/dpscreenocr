#include "download_file.h"

#include <string>

#include "dpso_utils/os.h"
#include "dpso_utils/str.h"
#include "dpso_utils/stream/file_stream.h"

#include "error.h"
#include "request.h"


namespace dpso::net {


// TODO: Continue interrupted downloads with range requests:
// https://developer.mozilla.org/en-US/docs/Web/HTTP/Range_requests


void downloadFile(
    std::string_view url,
    std::string_view userAgent,
    std::string_view filePath,
    const DownloadProgressHandler& progressHandler)
{
    const auto partPath = std::string{filePath} + ".part";

    std::optional<FileStream> partFile;
    try {
        partFile.emplace(partPath, FileStream::Mode::write);
    } catch (os::Error& e) {
        throw Error{str::format(
            "FileStream(\"{}\", Mode::write): {}",
            partPath, e.what())};
    }

    auto response = makeGetRequest(url, userAgent);

    const auto fileSize = response->getSize();
    std::int64_t partSize{};

    std::uint8_t buf[16 * 1024];
    while (true) {
        const auto numRead = response->read(buf, sizeof(buf));

        try {
            partFile->write(buf, numRead);
        } catch (StreamError& e) {
            throw Error{str::format(
                "FileStream::write() to \"{}\": {}",
                partPath, e.what())};
        }

        partSize += numRead;

        if (progressHandler
                && !progressHandler(
                    partSize, fileSize, buf, numRead)) {
            partFile.reset();

            try {
                os::removeFile(partPath);
            } catch (os::Error&) {
            }

            return;
        }

        if (numRead < sizeof(buf))
            break;
    }

    try {
        partFile->sync();
    } catch (os::Error& e) {
        throw Error{str::format(
            "FileStream::sync() for \"{}\": {}", partPath, e.what())};
    }

    partFile.reset();

    try {
        os::replace(partPath, filePath);
    } catch (os::Error& e) {
        throw Error{str::format(
            "os::replace(\"{}\", \"{}\"): {}",
            partPath, filePath, e.what())};
    }
}


}
