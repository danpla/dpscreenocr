#include "engine/tesseract/recognizer.h"

#include <cassert>
#include <vector>

#include <tesseract/baseapi.h>
#include <tesseract/ocrclass.h>

#include "dpso_utils/os.h"
#include "dpso_utils/str.h"

#include "engine/recognizer_error.h"
#include "engine/tesseract/lang_names.h"
#include "engine/tesseract/lang_utils.h"
#include "engine/tesseract/utils.h"


namespace dpso::ocr::tesseract {
namespace {


class Recognizer : public ocr::Recognizer {
public:
    explicit Recognizer(std::string_view dataDir)
        : dataDir{dataDir}
    {
        try {
            sysDataDir = os::convertUtf8PathToSys(dataDir);
        } catch (os::Error& e) {
            throw RecognizerError{str::format(
                "Can't convert dataDir to system encoding: {}",
                e.what())};
        }

        reloadLangCodes();
    }

    OcrFeatures getFeatures() const override
    {
        return ocrFeatureTextSegmentation;
    }

    int getNumLangs() const override
    {
        return langCodes.size();
    }

    std::string getLangCode(int langIdx) const override
    {
        return langCodes[langIdx];
    }

    std::string getDefaultLangCode() const override
    {
        return "eng";
    }

    std::string getLangName(int langIdx) const override
    {
        return std::string{
            tesseract::getLangName(langCodes[langIdx])};
    }

    void reloadLangs() override
    {
        reloadLangCodes();
    }

    std::string recognize(
        const Image& image,
        const std::vector<int>& langIndices,
        OcrFeatures ocrFeatures,
        const CancelChecker& cancelChecker) override;
private:
    std::string dataDir;
    std::string sysDataDir;
    ::tesseract::TessBaseAPI tess;
    std::vector<std::string> langCodes;
    std::vector<int> lastLangIndices;
    ::tesseract::PageSegMode pageSegMode{};

    void reloadLangCodes()
    {
        try {
            langCodes = getAvailableLangs(dataDir);
        } catch (Error& e) {
            throw RecognizerError{str::format(
                "Can't get available languages: {}", e.what())};
        }

        lastLangIndices.clear();
    }

    void initTess(const std::vector<int>& langIndices);
};


struct CancelData {
    #if TESSERACT_MAJOR_VERSION >= 5
    ::tesseract::ETEXT_DESC
    #else
    ETEXT_DESC
    #endif
        textDesc{};
    const Recognizer::CancelChecker& cancelChecker;
    bool canceled{};

    explicit CancelData(
            const Recognizer::CancelChecker& cancelChecker)
        : cancelChecker{cancelChecker}
    {
        textDesc.cancel = cancelFunc;
        textDesc.cancel_this = this;
    }

    static bool cancelFunc(void* data, int /*words*/)
    {
        auto* cancelData = static_cast<CancelData*>(data);
        assert(cancelData);

        if (!cancelData->cancelChecker)
            return false;

        cancelData->canceled = !cancelData->cancelChecker();
        return cancelData->canceled;
    }
};


std::string Recognizer::recognize(
    const Image& image,
    const std::vector<int>& langIndices,
    OcrFeatures ocrFeatures,
    const CancelChecker& cancelChecker)
{
    if (langIndices.empty())
        throw RecognizerError{"langIndices is empty"};

    // Tesseract versions before 5.5.6 have a bug where using a single
    // language for Init() does not reload languages if this language
    // was first in the list used for the previous Init(). For
    // example, Init() with "eng" will do nothing if "eng+deu" was
    // used before.
    //
    // https://github.com/tesseract-ocr/tesseract/issues/4777
    //
    // As a workaround, we explicitly reset Tesseract when the
    // language list changes.
    if (langIndices != lastLangIndices) {
        lastLangIndices.clear();
        initTess(langIndices);
        lastLangIndices = langIndices;
    }

    tess.SetPageSegMode(
        ocrFeatures & ocrFeatureTextSegmentation
        ? ::tesseract::PSM_AUTO : pageSegMode);

    tess.SetImage(
        image.data, image.width, image.height, 1, image.pitch);

    CancelData cancelData{cancelChecker};
    if (tess.Recognize(&cancelData.textDesc) != 0)
        throw RecognizerError{"TessBaseAPI::Recognize() failed"};

    if (cancelData.canceled)
        return {};

    std::unique_ptr<char[]> text{tess.GetUTF8Text()};
    if (!text)
        throw RecognizerError{"TessBaseAPI::GetUTF8Text() failed"};

    const auto textLen = prettifyText(text.get());

    return {text.get(), textLen};
}


void Recognizer::initTess(const std::vector<int>& langIndices)
{
    tess.End();

    std::string langsStr;
    std::size_t numVerticalLangs{};

    for (const auto langIdx : langIndices) {
        const auto& langCode = langCodes[langIdx];

        if (!langsStr.empty())
            langsStr += '+';

        langsStr += langCode;

        if (str::endsWith(langCode, "_vert"))
            ++numVerticalLangs;
    }

    if (numVerticalLangs == 0)
        // PSM_SINGLE_BLOCK implies horizontal text.
        pageSegMode = ::tesseract::PSM_SINGLE_BLOCK;
    else if (numVerticalLangs == langIndices.size())
        pageSegMode = ::tesseract::PSM_SINGLE_BLOCK_VERT_TEXT;
    else
        // If we have both vertical and horizontal languages, force
        // automatic segmentation so that Tesseract can pick the right
        // language based on the actual orientation of text in each
        // block. Using a specific PSM_SINGLE_BLOCK* instead will
        // always break OCR of text with the opposite orientation.
        pageSegMode = ::tesseract::PSM_AUTO;

    if (tess.Init(sysDataDir.c_str(), langsStr.c_str()) != 0)
        throw RecognizerError{"TessBaseAPI::Init() failed"};

    // Silence "Estimating resolution as ..." and other debug messages
    // printed to stderr by default.
    #ifdef NDEBUG
    tess.SetVariable(
        "debug_file",
        #ifdef __unix__
        "/dev/null"
        #elif defined(_WIN32)
        "nul"
        #else
        "" // Default value: print to stderr.
        #endif
        );
    #endif
}


}


std::unique_ptr<ocr::Recognizer> createRecognizer(
    std::string_view dataDir)
{
    return std::make_unique<Recognizer>(dataDir);
}


}
