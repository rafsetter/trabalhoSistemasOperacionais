#include "pch.h"
#include "MemoryPage.xaml.h"
#if __has_include("MemoryPage.g.cpp")
#include "MemoryPage.g.cpp"
#endif

#include "Ui.h"
#include <hwcore/Format.h>
#include <hwcore/MemoryInfo.h>

using namespace winrt;
using namespace winrt::Microsoft::UI::Xaml;

namespace winrt::HardwareInfo::implementation
{
    void MemoryPage::Init(AppState& state)
    {
        auto const& smbios = state.smbios;
        SlotsRow().Value(smbios.memorySlots
            ? std::format(L"{} de {}", smbios.memoryModules.size(), smbios.memorySlots)
            : std::to_wstring(smbios.memoryModules.size()));
        CapacityRow().Value(smbios.maxMemoryBytes ? hw::FormatBytes(smbios.maxMemoryBytes) : L"—");

        for (auto const& m : smbios.memoryModules)
        {
            auto rows = ui::Rows();
            ui::AddRow(rows, L"Tamanho", hw::FormatBytes(m.sizeBytes), 150);
            ui::AddRow(rows, L"Tipo", std::format(L"{}  ·  {}", ui::OrDash(m.type), ui::OrDash(m.formFactor)), 150);
            std::wstring speed = m.configuredSpeedMTs ? std::format(L"{} MT/s", m.configuredSpeedMTs) : L"—";
            if (m.speedMTs && m.speedMTs != m.configuredSpeedMTs)
                speed += std::format(L"  (máx. {} MT/s)", m.speedMTs);
            ui::AddRow(rows, L"Velocidade", speed, 150);
            ui::AddRow(rows, L"Fabricante", ui::OrDash(m.manufacturer), 150);
            ui::AddRow(rows, L"Part number", ui::OrDash(m.partNumber), 150);
            if (m.configuredVoltageMv)
                ui::AddRow(rows, L"Voltagem", std::format(L"{:.2f} V", m.configuredVoltageMv / 1000.0), 150);
            if (m.rank)
                ui::AddRow(rows, L"Rank", std::to_wstring(m.rank), 150);
            ui::AddRow(rows, L"Banco", ui::OrDash(m.bankLocator), 150);
            ModuleCards().Children().Append(ui::Card(L"\uEEA0", ui::OrDash(m.deviceLocator), rows));
        }
        if (!smbios.memoryModules.empty())
            ModulesHeader().Visibility(Visibility::Visible);
    }

    void MemoryPage::Tick(bool visible)
    {
        if (!visible)
            return;
        const auto s = hw::QueryMemoryStatus();
        const uint64_t used = s.totalPhysicalBytes - s.availablePhysicalBytes;
        UsageRow().Percent(s.loadPercent);
        UsageRow().Value(std::format(L"{} de {} ({}%)", hw::FormatBytes(used), hw::FormatBytes(s.totalPhysicalBytes), s.loadPercent));
        CommitRow().Percent(s.commitLimitBytes ? 100.0 * s.commitTotalBytes / s.commitLimitBytes : 0.0);
        CommitRow().Value(std::format(L"{} de {}", hw::FormatBytes(s.commitTotalBytes), hw::FormatBytes(s.commitLimitBytes)));

        InstalledRow().Value(s.installedBytes ? hw::FormatBytes(s.installedBytes) : L"—");
        UsableRow().Value(hw::FormatBytes(s.totalPhysicalBytes));
        AvailableRow().Value(hw::FormatBytes(s.availablePhysicalBytes));
        CacheRow().Value(hw::FormatBytes(s.systemCacheBytes));
        PagedRow().Value(hw::FormatBytes(s.kernelPagedBytes));
        NonPagedRow().Value(hw::FormatBytes(s.kernelNonPagedBytes));
        PageSizeRow().Value(hw::FormatBytes(s.pageSizeBytes));
        ProcessesRow().Value(std::to_wstring(s.processCount));
        ThreadsRow().Value(std::to_wstring(s.threadCount));
        HandlesRow().Value(std::to_wstring(s.handleCount));
    }
}
