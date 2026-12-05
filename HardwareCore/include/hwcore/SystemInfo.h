#pragma once

#include <cstdint>
#include <string>

namespace hw
{
    struct OsInfo
    {
        std::wstring productName;      // "Windows 11 Pro"
        std::wstring displayVersion;   // "24H2"
        std::wstring build;            // "26100.2033"
        std::wstring computerName;
        std::wstring userName;
        std::wstring firmwareType;     // "UEFI" / "BIOS (Legacy)"
        std::wstring secureBoot;       // "Ativado" / "Desativado" / "N/A"
        uint64_t uptimeMs = 0;
    };

    OsInfo QueryOsInfo();

    struct PowerInfo
    {
        bool hasBattery = false;
        bool onAcPower = true;
        bool charging = false;
        int batteryPercent = -1;       // -1 = desconhecido
        int secondsRemaining = -1;     // -1 = desconhecido / na tomada
    };

    PowerInfo QueryPowerInfo();
}
