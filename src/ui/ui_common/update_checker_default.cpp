#include "update_checker_default.h"

#include <cassert>
#include <string>

#include "dpso_utils/error_get.h"
#include "dpso_utils/error_set.h"

#include "app_info.h"
#include "user_agent.h"


static std::string getInfoFileUrl()
{
    if (!uiUpdateCheckerIsAvailable())
        return {};

    std::string result{uiAppWebsite};
    assert(!result.empty());

    if (result.back() != '/')
        result += '/';

    result += "version_info/";
    result += uiUpdateCheckerGetPlatformId();
    result += ".json";

    return result;
}


UiUpdateChecker* uiUpdateCheckerCreateDefault(void)
{
    const auto userAgent = ui::getUserAgent();
    const auto infoFileUrl = getInfoFileUrl();

    auto* result = uiUpdateCheckerCreate(
        uiAppVersion, userAgent.c_str(), infoFileUrl.c_str());
    if (!result)
        dpso::setError(
            "uiUpdateCheckerCreate(\"{}\", \"{}\", \"{}\"): {}",
            uiAppVersion, userAgent, infoFileUrl);

    return result;
}
