#include "pch.h"
#include "MotherboardPage.xaml.h"
#if __has_include("MotherboardPage.g.cpp")
#include "MotherboardPage.g.cpp"
#endif

#include "Ui.h"
#include <hwcore/Format.h>

using namespace winrt;
using namespace winrt::Microsoft::UI::Xaml;

namespace winrt::HardwareInfo::implementation
{
    void MotherboardPage::Init(AppState& state)
    {
        auto const& smbios = state.smbios;
        if (!smbios.available)
        {
            SmbiosMissing().IsOpen(true);
            SmbiosPanel().Visibility(Visibility::Collapsed);
            return;
        }

        BoardMaker().Value(ui::OrDash(smbios.board.manufacturer));
        BoardModel().Value(ui::OrDash(smbios.board.product));
        BoardRevision().Value(ui::OrDash(smbios.board.version));

        BiosVendor().Value(ui::OrDash(smbios.bios.vendor));
        BiosVersion().Value(ui::OrDash(smbios.bios.version));
        BiosDate().Value(ui::OrDash(smbios.bios.releaseDate));

        SystemMaker().Value(ui::OrDash(smbios.system.manufacturer));
        SystemProduct().Value(ui::OrDash(smbios.system.product));
        SystemFamily().Value(ui::OrDash(smbios.system.family));

        SmbiosVersion().Value(std::format(L"{}.{}", smbios.majorVersion, smbios.minorVersion));
        MemorySlots().Value(smbios.memorySlots ? std::to_wstring(smbios.memorySlots) : L"—");
        MaxMemory().Value(smbios.maxMemoryBytes ? hw::FormatBytes(smbios.maxMemoryBytes) : L"—");
        SocketCount().Value(std::to_wstring(smbios.processors.size()));

        for (size_t i = 0; i < smbios.processors.size(); ++i)
        {
            auto const& p = smbios.processors[i];
            auto rows = ui::Rows();
            ui::AddRow(rows, L"Designação", ui::OrDash(p.socketDesignation));
            ui::AddRow(rows, L"Tipo de soquete", ui::OrDash(p.socketType));
            ui::AddRow(rows, L"Processador", ui::OrDash(p.version));
            ui::AddRow(rows, L"Fabricante", ui::OrDash(p.manufacturer));
            ui::AddRow(rows, L"Núcleos / Threads", std::format(L"{} / {}", p.coreCount, p.threadCount));
            ui::AddRow(rows, L"Clock atual / máximo", std::format(L"{} / {}", ui::Mhz(p.currentSpeedMhz), ui::Mhz(p.maxSpeedMhz)));
            ui::AddRow(rows, L"Barramento", ui::Mhz(p.externalClockMhz));
            if (p.voltage > 0)
                ui::AddRow(rows, L"Voltagem", std::format(L"{:.2f} V", p.voltage));
            SocketCards().Children().Append(ui::Card(L"\uE950", std::format(L"Soquete {}", i + 1), rows));
        }
    }
}
