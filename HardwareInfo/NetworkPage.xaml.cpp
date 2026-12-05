#include "pch.h"
#include "NetworkPage.xaml.h"
#if __has_include("NetworkPage.g.cpp")
#include "NetworkPage.g.cpp"
#endif

#include "Ui.h"
#include <hwcore/NetworkInfo.h>

using namespace winrt;
using namespace winrt::Microsoft::UI::Xaml;

namespace
{
    std::wstring LinkSpeed(uint64_t bitsPerSec)
    {
        if (bitsPerSec == 0)
            return L"—";
        if (bitsPerSec >= 1'000'000'000)
            return std::format(L"{:.1f} Gbps", bitsPerSec / 1e9);
        if (bitsPerSec >= 1'000'000)
            return std::format(L"{:.0f} Mbps", bitsPerSec / 1e6);
        return std::format(L"{:.0f} kbps", bitsPerSec / 1e3);
    }
}

namespace winrt::HardwareInfo::implementation
{
    void NetworkPage::Init(AppState&)
    {
        auto adapters = hw::QueryNetworkAdapters();
        std::stable_partition(adapters.begin(), adapters.end(), [](auto const& a) { return a.connected; });

        for (auto const& a : adapters)
        {
            auto rows = ui::Rows();
            ui::AddRow(rows, L"Hardware", ui::OrDash(a.description), 120);
            ui::AddRow(rows, L"Tipo", ui::OrDash(a.type), 120);
            ui::AddRow(rows, L"MAC", ui::OrDash(a.macAddress), 120);
            auto status = ui::AddRow(rows, L"Status", a.connected ? L"Conectado" : L"Desconectado", 120);
            if (auto brush = ui::Resource(a.connected ? L"SystemFillColorSuccessBrush" : L"TextFillColorTertiaryBrush"))
                status.ValueForeground(brush.as<Media::Brush>());
            ui::AddRow(rows, L"Velocidade", LinkSpeed(a.linkSpeedBitsPerSec), 120);
            if (!a.ipv4.empty())
                ui::AddRow(rows, L"IPv4", ui::Join(a.ipv4, L"\n"), 120);
            if (!a.ipv6.empty())
                ui::AddRow(rows, L"IPv6", ui::Join(a.ipv6, L"\n"), 120);

            const bool wifi = a.type.find(L"Wi") != std::wstring::npos || a.type.find(L"802.11") != std::wstring::npos;
            const wchar_t* glyph = wifi ? L"\uE701" : (a.type.find(L"Ethernet") != std::wstring::npos ? L"\uE839" : L"\uEDA3");
            auto card = ui::Card(glyph, ui::OrDash(a.name), rows);
            if (!a.connected)
                card.Opacity(0.7);
            AdapterCards().Children().Append(card);
        }
        if (adapters.empty())
            NoAdapterCard().Visibility(Visibility::Visible);
    }
}
