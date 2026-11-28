#pragma once

#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>


namespace dpso::ocr {


enum OcrFeature {
    ocrFeatureTextSegmentation = 1 << 0
};


using OcrFeatures = unsigned;


class Recognizer {
public:
    // Grayscale image for OCR.
    struct Image {
        const std::uint8_t* data;
        int width;
        int height;
        int pitch;
    };

    // Returns false to cancel OCR.
    using CancelChecker = std::function<bool()>;

    virtual ~Recognizer() = default;

    virtual OcrFeatures getFeatures() const = 0;

    virtual int getNumLangs() const = 0;

    // See dpsoOcrGetLangCode()
    virtual std::string getLangCode(int langIdx) const = 0;

    // See dpsoOcrGetDefaultLangCode()
    virtual std::string getDefaultLangCode() const = 0;

    // See dpsoOcrGetLangName()
    virtual std::string getLangName(int langIdx) const = 0;

    // Throws RecognizerError
    virtual void reloadLangs() = 0;

    // Returns an empty string if the recognition was canceled via
    // cancelChecker. Throws RecognizerError.
    virtual std::string recognize(
        const Image& image,
        const std::vector<int>& langIndices,
        OcrFeatures ocrFeatures,
        const CancelChecker& cancelChecker) = 0;
};


}
