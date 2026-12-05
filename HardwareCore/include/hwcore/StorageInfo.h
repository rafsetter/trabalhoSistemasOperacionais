#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace hw
{
    struct PhysicalDisk
    {
        int index = 0;                 // \\.\PhysicalDriveN
        std::wstring model;
        std::wstring firmware;
        std::wstring busType;          // "NVMe", "SATA", "USB"...
        std::wstring mediaType;        // "SSD", "HDD" ou "" se desconhecido
        uint64_t sizeBytes = 0;
        bool removable = false;
        int temperatureC = -1;         // -1 = não disponível
    };

    std::vector<PhysicalDisk> QueryPhysicalDisks();

    struct Volume
    {
        std::wstring root;             // "C:\"
        std::wstring label;
        std::wstring fileSystem;       // "NTFS", "FAT32"...
        std::wstring driveType;        // "Fixo", "Removível", "Rede"...
        uint64_t totalBytes = 0;
        uint64_t freeBytes = 0;
        std::vector<int> diskIndices;  // em quais discos físicos o volume está
    };

    std::vector<Volume> QueryVolumes();

    struct DiskActivity
    {
        int index = 0;
        double activePercent = 0.0;
        double readBytesPerSec = 0.0;
        double writeBytesPerSec = 0.0;
    };

    class DiskMonitor
    {
    public:
        DiskMonitor();
        ~DiskMonitor();

        DiskMonitor(const DiskMonitor&) = delete;
        DiskMonitor& operator=(const DiskMonitor&) = delete;

        std::vector<DiskActivity> Sample();

    private:
        struct Impl;
        std::unique_ptr<Impl> m_impl;
    };
}
