#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace hw
{
    // "15.8 GB", "512 KB"...
    std::wstring FormatBytes(uint64_t bytes);

    // "2d 03:14:05"
    std::wstring FormatDuration(uint64_t milliseconds);

    std::wstring Trim(std::wstring text);
    std::wstring FromAnsi(std::string_view text);
}
