#include "hwcore/Format.h"

#include <windows.h>

#include <cwchar>

namespace hw
{
    std::wstring FormatBytes(uint64_t bytes)
    {
        static const wchar_t* units[] = { L"B", L"KB", L"MB", L"GB", L"TB", L"PB" };

        double value = static_cast<double>(bytes);
        int unit = 0;

        while (value >= 1024.0 && unit < 5)
        {
            value /= 1024.0;
            ++unit;
        }

        wchar_t buffer[32];
        if (unit == 0)
            swprintf_s(buffer, L"%llu B", static_cast<unsigned long long>(bytes));
        else if (value >= 100.0 || value == static_cast<double>(static_cast<uint64_t>(value)))
            swprintf_s(buffer, L"%.0f %s", value, units[unit]);
        else
            swprintf_s(buffer, L"%.1f %s", value, units[unit]);

        return buffer;
    }

    std::wstring FormatDuration(uint64_t milliseconds)
    {
        uint64_t seconds = milliseconds / 1000;
        uint64_t days = seconds / 86400;
        seconds %= 86400;

        wchar_t buffer[48];
        swprintf_s(buffer, L"%llud %02llu:%02llu:%02llu",
            static_cast<unsigned long long>(days),
            static_cast<unsigned long long>(seconds / 3600),
            static_cast<unsigned long long>((seconds / 60) % 60),
            static_cast<unsigned long long>(seconds % 60));

        return buffer;
    }

    std::wstring Trim(std::wstring text)
    {
        const wchar_t* whitespace = L" \t\r\n";

        size_t first = text.find_first_not_of(whitespace);
        if (first == std::wstring::npos)
            return {};

        size_t last = text.find_last_not_of(whitespace);
        return text.substr(first, last - first + 1);
    }

    std::wstring FromAnsi(std::string_view text)
    {
        if (text.empty())
            return {};

        int length = MultiByteToWideChar(CP_ACP, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
        std::wstring result(length, L'\0');
        MultiByteToWideChar(CP_ACP, 0, text.data(), static_cast<int>(text.size()), result.data(), length);

        return result;
    }
}
