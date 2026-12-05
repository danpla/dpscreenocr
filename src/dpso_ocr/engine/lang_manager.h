#pragma once

#include <cstdint>
#include <functional>
#include <string>


namespace dpso::ocr {


class LangManager {
public:
    // The progress is a percentage. Returns false to terminate
    // installation.
    using ProgressHandler = std::function<bool(int progress)>;

    virtual ~LangManager() = default;

    virtual int getNumLangs() const = 0;

    virtual std::string getLangCode(int langIdx) const = 0;

    virtual std::string getLangName(int langIdx) const = 0;

    // See DpsoOcrLangState
    enum class LangState {
        notInstalled,
        installed,
        updateAvailable
    };

    virtual LangState getLangState(int langIdx) const = 0;

    // See DpsoOcrLangSize
    struct LangSize {
        std::int64_t external;
        std::int64_t local;
    };

    virtual LangSize getLangSize(int langIdx) const = 0;

    // See dpsoOcrLangManagerStartFetchExternalLangs() and
    // dpsoOcrLangManagerLoadFetchedExternalLangs().
    //
    // The method doesn't have to be exception-safe: if an exception
    // is thrown during merging new fetched languages over the list of
    // local languages, the LangManager may be left with the list that
    // is only partially updated with external languages.
    //
    // Throws LangManagerError.
    virtual void fetchExternalLangs() = 0;

    // See dpsoOcrLangManagerStartInstall().
    //
    // Does nothing if the language state is LangState::installed.
    //
    // Throws LangManagerError.
    virtual void installLang(
        int langIdx, const ProgressHandler& progressHandler) = 0;

    // See dpsoOcrLangManagerRemoveLang().
    //
    // Does nothing if the language state is LangState::notInstalled.
    //
    // Throws LangManagerError.
    virtual void removeLang(int langIdx) = 0;
};


}
