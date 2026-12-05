#include "hwcore/SystemInfo.h"
#include "Internal.h"

namespace hw
{
    OsInfo QueryOsInfo()
    {
        OsInfo os;

        const wchar_t* currentVersion = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";

        os.productName = detail::ReadRegistryString(HKEY_LOCAL_MACHINE, currentVersion, L"ProductName");
        os.displayVersion = detail::ReadRegistryString(HKEY_LOCAL_MACHINE, currentVersion, L"DisplayVersion");
        if (os.displayVersion.empty())
            os.displayVersion = detail::ReadRegistryString(HKEY_LOCAL_MACHINE, currentVersion, L"ReleaseId");

        std::wstring build = detail::ReadRegistryString(HKEY_LOCAL_MACHINE, currentVersion, L"CurrentBuildNumber");
        DWORD revision = 0;
        os.build = build;
        if (detail::ReadRegistryDword(HKEY_LOCAL_MACHINE, currentVersion, L"UBR", revision))
            os.build += L"." + std::to_wstring(revision);

        // O registro do Windows 11 continua dizendo "Windows 10" no ProductName.
        if (_wtoi(build.c_str()) >= 22000)
        {
            size_t position = os.productName.find(L"Windows 10");
            if (position != std::wstring::npos)
                os.productName.replace(position, 10, L"Windows 11");
        }

        wchar_t name[256] {};
        DWORD size = static_cast<DWORD>(std::size(name));
        if (GetComputerNameExW(ComputerNamePhysicalDnsHostname, name, &size))
            os.computerName = name;

        size = static_cast<DWORD>(std::size(name));
        if (GetUserNameW(name, &size))
            os.userName = name;

        FIRMWARE_TYPE firmware = FirmwareTypeUnknown;
        if (GetFirmwareType(&firmware))
        {
            if (firmware == FirmwareTypeUefi)
                os.firmwareType = L"UEFI";
            else if (firmware == FirmwareTypeBios)
                os.firmwareType = L"BIOS (Legacy)";
        }

        DWORD secureBoot = 0;
        if (detail::ReadRegistryDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\SecureBoot\\State", L"UEFISecureBootEnabled", secureBoot))
            os.secureBoot = secureBoot ? L"Ativado" : L"Desativado";
        else
            os.secureBoot = L"N/A";

        os.uptimeMs = GetTickCount64();

        return os;
    }

    PowerInfo QueryPowerInfo()
    {
        PowerInfo power;

        SYSTEM_POWER_STATUS status {};
        if (!GetSystemPowerStatus(&status))
            return power;

        // BatteryFlag 128 = sem bateria, 255 = desconhecido.
        power.hasBattery = status.BatteryFlag != 128 && status.BatteryFlag != 255;
        power.onAcPower = status.ACLineStatus == 1;
        power.charging = (status.BatteryFlag & 8) != 0;

        if (status.BatteryLifePercent != 255)
            power.batteryPercent = status.BatteryLifePercent;

        if (status.BatteryLifeTime != static_cast<DWORD>(-1))
            power.secondsRemaining = static_cast<int>(status.BatteryLifeTime);

        return power;
    }
}
