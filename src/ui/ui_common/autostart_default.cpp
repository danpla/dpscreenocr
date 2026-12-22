#include "autostart_default.h"

#include <array>
#include <string>

#include "dpso_utils/error_get.h"
#include "dpso_utils/error_set.h"
#include "dpso_utils/str.h"

#include "app_info.h"
#include "cmdline_opts.h"
#include "exe_path.h"
#include "file_names.h"


UiAutostart* uiAutostartCreateDefault(void)
{
    const std::array args{
        ui::getExePath().c_str(), ui::cmdLineOptHide};

    const UiAutostartArgs autostartArgs{
        uiAppName, uiAppFileName, args.data(), args.size()};

    if (auto* result = uiAutostartCreate(&autostartArgs))
        return result;

    std::string argsStr{"{"};
    for (auto iter = args.begin(); iter < args.end(); ++iter) {
        if (iter > args.begin())
            argsStr += ", ";

        argsStr += dpso::str::format("\"{}\"", *iter);
    }
    argsStr += '}';

    dpso::setError(
        "uiAutostartCreate({{\"{}\", \"{}\", {}}}): {}",
        uiAppName, uiAppFileName, argsStr, dpsoGetError());
    return {};
}
