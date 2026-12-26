#pragma once

#include <cstdio>

#include "str.h"


namespace dpso::str {


inline void print(
    std::FILE* fp,
    std::string_view fmt,
    std::initializer_list<std::string_view> args)
{
    const auto str = str::format(fmt, args);
    std::fwrite(str.data(), 1, str.size(), fp);
}


template<typename... Args>
void print(std::FILE* fp, std::string_view fmt, const Args&... args)
{
    print(fp, fmt, {formatArg::get(args)...});
}


inline void print(
    std::string_view fmt,
    std::initializer_list<std::string_view> args)
{
    print(stdout, fmt, args);
}


template<typename... Args>
void print(std::string_view fmt, const Args&... args)
{
    print(fmt, {formatArg::get(args)...});
}


}
