#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace hw
{
    // Dados da tabela SMBIOS/DMI do firmware, lida em user mode com
    // GetSystemFirmwareTable('RSMB').

    struct BiosInfo
    {
        std::wstring vendor;
        std::wstring version;
        std::wstring releaseDate;
    };

    struct BoardInfo
    {
        std::wstring manufacturer;
        std::wstring product;
        std::wstring version;
    };

    struct SystemProductInfo
    {
        std::wstring manufacturer;
        std::wstring product;
        std::wstring family;
    };

    struct SmbiosProcessor
    {
        std::wstring socketDesignation;   // texto livre do fabricante: "AM4", "U3E1", "CPU 1"...
        std::wstring socketType;          // do campo "Processor Upgrade": "Socket AM4", "Socket LGA1700"...
        std::wstring manufacturer;
        std::wstring version;
        uint32_t externalClockMhz = 0;    // clock do barramento
        uint32_t maxSpeedMhz = 0;
        uint32_t currentSpeedMhz = 0;
        double voltage = 0.0;
        int coreCount = 0;
        int threadCount = 0;
    };

    struct MemoryModule
    {
        std::wstring deviceLocator;       // "DIMM A1", "ChannelA-DIMM0"...
        std::wstring bankLocator;
        std::wstring manufacturer;
        std::wstring partNumber;
        std::wstring type;                // "DDR4", "DDR5"...
        std::wstring formFactor;          // "DIMM", "SODIMM"...
        uint64_t sizeBytes = 0;
        uint32_t speedMTs = 0;            // velocidade máxima suportada (MT/s)
        uint32_t configuredSpeedMTs = 0;  // velocidade em uso (MT/s)
        uint32_t configuredVoltageMv = 0;
        int rank = 0;
    };

    struct SmbiosData
    {
        bool available = false;
        int majorVersion = 0;
        int minorVersion = 0;

        BiosInfo bios;
        BoardInfo board;
        SystemProductInfo system;
        std::vector<SmbiosProcessor> processors;
        std::vector<MemoryModule> memoryModules;  // apenas slots ocupados
        int memorySlots = 0;
        uint64_t maxMemoryBytes = 0;
    };

    SmbiosData QuerySmbios();
}
