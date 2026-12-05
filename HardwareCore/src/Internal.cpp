#include "Internal.h"

#include <pdhmsg.h>
#include <powerbase.h>

#pragma comment(lib, "powrprof.lib")
#pragma comment(lib, "pdh.lib")

namespace hw::detail
{
    namespace
    {
        // Estrutura documentada em CallNtPowerInformation, mas não declarada nos headers do SDK.
        struct ProcessorPowerInformation
        {
            ULONG Number;
            ULONG MaxMhz;
            ULONG CurrentMhz;
            ULONG MhzLimit;
            ULONG MaxIdleState;
            ULONG CurrentIdleState;
        };
    }

    std::vector<BYTE> QueryLogicalProcessorInfo(LOGICAL_PROCESSOR_RELATIONSHIP relationship)
    {
        DWORD length = 0;
        GetLogicalProcessorInformationEx(relationship, nullptr, &length);

        std::vector<BYTE> buffer(length);
        if (length == 0 ||
            !GetLogicalProcessorInformationEx(
                relationship,
                reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buffer.data()),
                &length))
        {
            return {};
        }

        buffer.resize(length);
        return buffer;
    }

    std::vector<GROUP_AFFINITY> EnumerateLogicalProcessors()
    {
        std::vector<GROUP_AFFINITY> processors;

        ForEachProcessorEntry(QueryLogicalProcessorInfo(RelationGroup), [&](const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX& entry)
        {
            for (WORD group = 0; group < entry.Group.ActiveGroupCount; ++group)
            {
                KAFFINITY mask = entry.Group.GroupInfo[group].ActiveProcessorMask;

                for (int bit = 0; bit < static_cast<int>(sizeof(KAFFINITY) * 8); ++bit)
                {
                    if (mask & (KAFFINITY(1) << bit))
                    {
                        GROUP_AFFINITY affinity {};
                        affinity.Group = group;
                        affinity.Mask = KAFFINITY(1) << bit;
                        processors.push_back(affinity);
                    }
                }
            }
        });

        return processors;
    }

    std::pair<ULONG, ULONG> QueryProcessorMhz()
    {
        DWORD count = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
        if (count == 0)
            return { 0, 0 };

        std::vector<ProcessorPowerInformation> info(count);
        LONG status = CallNtPowerInformation(
            ProcessorInformation,
            nullptr,
            0,
            info.data(),
            static_cast<ULONG>(info.size() * sizeof(ProcessorPowerInformation)));

        if (status != 0)
            return { 0, 0 };

        return { info[0].MaxMhz, info[0].CurrentMhz };
    }

    std::wstring ReadRegistryString(HKEY root, const wchar_t* subKey, const wchar_t* value)
    {
        DWORD size = 0;
        if (RegGetValueW(root, subKey, value, RRF_RT_REG_SZ, nullptr, nullptr, &size) != ERROR_SUCCESS || size == 0)
            return {};

        std::wstring text(size / sizeof(wchar_t), L'\0');
        if (RegGetValueW(root, subKey, value, RRF_RT_REG_SZ, nullptr, text.data(), &size) != ERROR_SUCCESS)
            return {};

        text.resize(wcslen(text.c_str()));
        return text;
    }

    bool ReadRegistryDword(HKEY root, const wchar_t* subKey, const wchar_t* value, DWORD& result)
    {
        DWORD size = sizeof(result);
        return RegGetValueW(root, subKey, value, RRF_RT_REG_DWORD, nullptr, &result, &size) == ERROR_SUCCESS;
    }

    std::vector<std::pair<std::wstring, double>> ReadCounterArray(PDH_HCOUNTER counter)
    {
        std::vector<std::pair<std::wstring, double>> values;
        if (!counter)
            return values;

        DWORD bufferSize = 0;
        DWORD itemCount = 0;
        PDH_STATUS status = PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &bufferSize, &itemCount, nullptr);
        if (status != static_cast<PDH_STATUS>(PDH_MORE_DATA) || bufferSize == 0)
            return values;

        std::vector<BYTE> buffer(bufferSize);
        auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buffer.data());

        if (PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &bufferSize, &itemCount, items) != ERROR_SUCCESS)
            return values;

        values.reserve(itemCount);
        for (DWORD i = 0; i < itemCount; ++i)
        {
            if (items[i].FmtValue.CStatus == PDH_CSTATUS_VALID_DATA || items[i].FmtValue.CStatus == PDH_CSTATUS_NEW_DATA)
                values.emplace_back(items[i].szName, items[i].FmtValue.doubleValue);
        }

        return values;
    }
}
