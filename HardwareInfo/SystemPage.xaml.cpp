#include "pch.h"
#include "SystemPage.xaml.h"
#if __has_include("SystemPage.g.cpp")
#include "SystemPage.g.cpp"
#endif

#include "Ui.h"
#include <hwcore/Format.h>
#include <hwcore/SystemInfo.h>

namespace winrt::HardwareInfo::implementation
{
    void SystemPage::Init(AppState&)
    {
        const auto os = hw::QueryOsInfo();
        OsName().Value(ui::OrDash(os.productName));
        OsVersion().Value(ui::OrDash(os.displayVersion));
        OsBuild().Value(ui::OrDash(os.build));
        ComputerName().Value(ui::OrDash(os.computerName));
        UserName().Value(ui::OrDash(os.userName));
        FirmwareType().Value(ui::OrDash(os.firmwareType));
        SecureBoot().Value(ui::OrDash(os.secureBoot));
        Uptime().Value(hw::FormatDuration(os.uptimeMs));
    }

    void SystemPage::Tick(bool visible)
    {
        if (!visible)
            return;
        Uptime().Value(hw::FormatDuration(GetTickCount64()));

        const auto p = hw::QueryPowerInfo();
        PowerSource().Value(p.onAcPower ? L"Tomada" : L"Bateria");
        if (!p.hasBattery)
        {
            Battery().Value(L"Sem bateria");
            BatteryState().Value(L"—");
            Remaining().Value(L"—");
            return;
        }
        Battery().Percent(p.batteryPercent >= 0 ? p.batteryPercent : 0);
        Battery().Value(p.batteryPercent >= 0 ? std::format(L"{}%", p.batteryPercent) : L"—");
        BatteryState().Value(p.charging ? L"Carregando" : (p.onAcPower ? L"Conectada" : L"Descarregando"));
        Remaining().Value(p.secondsRemaining >= 0 ? hw::FormatDuration(static_cast<uint64_t>(p.secondsRemaining) * 1000) : L"—");
    }
}
