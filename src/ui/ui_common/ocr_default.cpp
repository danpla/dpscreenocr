#include "ocr_default.h"

#include <cassert>

#include "dpso_utils/error_get.h"
#include "dpso_utils/error_set.h"
#include "dpso_utils/str.h"

#include "app_info.h"
#include "ocr_default_data_dir.h"
#include "user_agent.h"


using namespace dpso;


DpsoOcr* dpsoOcrCreateDefault(int engineIdx)
{
    DpsoOcrEngineInfo engineInfo;
    dpsoOcrGetEngineInfo(engineIdx, &engineInfo);

    const auto dataDir = ui::getDefaultOcrDataDir(engineInfo.id);
    if (dataDir.empty()) {
        setError(
            "ui::getDefaultOcrDataDir(\"{}\"): {}",
            engineInfo.id, dpsoGetError());
        return {};
    }

    auto* result = dpsoOcrCreate(engineIdx, dataDir.c_str());
    if (!result)
        setError(
            "dpsoOcrCreate(..., \"{}\"): {}",
            dataDir, dpsoGetError());

    return result;
}


static std::string getInfoFileUrl(const DpsoOcrEngineInfo& engineInfo)
{
    std::string result{uiAppWebsite};
    assert(!result.empty());

    if (result.back() != '/')
        result += '/';

    result += str::format(
        "ocr_engine_data/{}_data.json", engineInfo.id);

    return result;
}


DpsoOcrLangManager* dpsoOcrLangManagerCreateDefault(int engineIdx)
{
    DpsoOcrEngineInfo engineInfo;
    dpsoOcrGetEngineInfo(engineIdx, &engineInfo);

    const auto dataDir = ui::getDefaultOcrDataDir(engineInfo.id);
    if (dataDir.empty()) {
        setError(
            "ui::getDefaultOcrDataDir(\"{}\"): {}",
            engineInfo.id, dpsoGetError());
        return {};
    }

    const auto userAgent = ui::getUserAgent();
    const auto infoFileUrl = getInfoFileUrl(engineInfo);

    auto* result = dpsoOcrLangManagerCreate(
        engineIdx,
        dataDir.c_str(),
        userAgent.c_str(),
        infoFileUrl.c_str());
    if (!result)
        setError(
            "dpsoOcrLangManagerCreate(..., \"{}\", \"{}\", \"{}\"): "
            "{}",
            dataDir, userAgent, infoFileUrl, dpsoGetError());

    return result;
}
