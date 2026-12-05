#include "hwcore/StorageInfo.h"
#include "hwcore/Format.h"
#include "Internal.h"

#include <winioctl.h>

#include <algorithm>

namespace hw
{
    namespace
    {
        // Handle "sem acesso" (dwDesiredAccess = 0): permite os IOCTLs de consulta
        // sem precisar de administrador. Ler setores exigiria GENERIC_READ (admin).
        class DeviceHandle
        {
        public:
            explicit DeviceHandle(const std::wstring& path)
                : m_handle(CreateFileW(path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr))
            {
            }

            ~DeviceHandle()
            {
                if (IsValid())
                    CloseHandle(m_handle);
            }

            DeviceHandle(const DeviceHandle&) = delete;
            DeviceHandle& operator=(const DeviceHandle&) = delete;

            bool IsValid() const { return m_handle != INVALID_HANDLE_VALUE; }

            bool Control(DWORD code, const void* input, DWORD inputSize, void* output, DWORD outputSize, DWORD* returned = nullptr) const
            {
                DWORD bytes = 0;
                BOOL ok = DeviceIoControl(m_handle, code, const_cast<void*>(input), inputSize, output, outputSize, &bytes, nullptr);
                if (returned)
                    *returned = bytes;
                return ok != FALSE;
            }

            bool QueryProperty(STORAGE_PROPERTY_ID property, void* output, DWORD outputSize, DWORD* returned = nullptr) const
            {
                STORAGE_PROPERTY_QUERY query {};
                query.PropertyId = property;
                query.QueryType = PropertyStandardQuery;
                return Control(IOCTL_STORAGE_QUERY_PROPERTY, &query, sizeof(query), output, outputSize, returned);
            }

        private:
            HANDLE m_handle;
        };

        const wchar_t* BusTypeName(STORAGE_BUS_TYPE type)
        {
            switch (type)
            {
                case BusTypeScsi:              return L"SCSI";
                case BusTypeAtapi:             return L"ATAPI";
                case BusTypeAta:               return L"ATA";
                case BusType1394:              return L"FireWire";
                case BusTypeSsa:               return L"SSA";
                case BusTypeFibre:             return L"Fibre Channel";
                case BusTypeUsb:               return L"USB";
                case BusTypeRAID:              return L"RAID";
                case BusTypeiScsi:             return L"iSCSI";
                case BusTypeSas:               return L"SAS";
                case BusTypeSata:              return L"SATA";
                case BusTypeSd:                return L"SD";
                case BusTypeMmc:               return L"MMC";
                case BusTypeVirtual:           return L"Virtual";
                case BusTypeFileBackedVirtual: return L"VHD";
                case BusTypeSpaces:            return L"Storage Spaces";
                case BusTypeNvme:              return L"NVMe";
                case BusTypeSCM:               return L"SCM";
                case BusTypeUfs:               return L"UFS";
                default:                       return L"Desconhecido";
            }
        }

        const wchar_t* DriveTypeName(UINT type)
        {
            switch (type)
            {
                case DRIVE_REMOVABLE: return L"Removível";
                case DRIVE_FIXED:     return L"Fixo";
                case DRIVE_REMOTE:    return L"Rede";
                case DRIVE_CDROM:     return L"CD/DVD";
                case DRIVE_RAMDISK:   return L"RAM disk";
                default:              return L"Desconhecido";
            }
        }
    }

    std::vector<PhysicalDisk> QueryPhysicalDisks()
    {
        std::vector<PhysicalDisk> disks;

        // Os números podem ter buracos (disco removido), então testa todos.
        for (int index = 0; index < 64; ++index)
        {
            DeviceHandle device(L"\\\\.\\PhysicalDrive" + std::to_wstring(index));
            if (!device.IsValid())
                continue;

            PhysicalDisk disk;
            disk.index = index;

            std::vector<BYTE> buffer(4096);
            DWORD returned = 0;

            if (device.QueryProperty(StorageDeviceProperty, buffer.data(), static_cast<DWORD>(buffer.size()), &returned))
            {
                const auto* descriptor = reinterpret_cast<const STORAGE_DEVICE_DESCRIPTOR*>(buffer.data());

                auto text = [&](DWORD offset) -> std::wstring
                {
                    if (offset == 0 || offset >= returned)
                        return {};
                    const char* start = reinterpret_cast<const char*>(buffer.data() + offset);
                    return Trim(FromAnsi(std::string_view(start, strnlen(start, returned - offset))));
                };

                std::wstring vendor = text(descriptor->VendorIdOffset);
                std::wstring product = text(descriptor->ProductIdOffset);

                disk.model = vendor.empty() ? product : vendor + L" " + product;
                disk.firmware = text(descriptor->ProductRevisionOffset);
                disk.busType = BusTypeName(descriptor->BusType);
                disk.removable = descriptor->RemovableMedia != FALSE;
            }

            DEVICE_SEEK_PENALTY_DESCRIPTOR seekPenalty {};
            if (device.QueryProperty(StorageDeviceSeekPenaltyProperty, &seekPenalty, sizeof(seekPenalty)))
                disk.mediaType = seekPenalty.IncursSeekPenalty ? L"HDD" : L"SSD";

            std::vector<BYTE> geometry(1024);
            if (device.Control(IOCTL_DISK_GET_DRIVE_GEOMETRY_EX, nullptr, 0, geometry.data(), static_cast<DWORD>(geometry.size())))
                disk.sizeBytes = reinterpret_cast<const DISK_GEOMETRY_EX*>(geometry.data())->DiskSize.QuadPart;

            // Temperatura reportada pelo próprio disco (Windows 10 1809+, nem todo disco/driver suporta).
            std::vector<BYTE> temperature(1024);
            if (device.QueryProperty(StorageDeviceTemperatureProperty, temperature.data(), static_cast<DWORD>(temperature.size()), &returned) &&
                returned >= sizeof(STORAGE_TEMPERATURE_DATA_DESCRIPTOR))
            {
                const auto* data = reinterpret_cast<const STORAGE_TEMPERATURE_DATA_DESCRIPTOR*>(temperature.data());
                if (data->InfoCount > 0 && data->TemperatureInfo[0].Temperature > -100)
                    disk.temperatureC = data->TemperatureInfo[0].Temperature;
            }

            disks.push_back(disk);
        }

        return disks;
    }

    std::vector<Volume> QueryVolumes()
    {
        std::vector<Volume> volumes;

        wchar_t drives[512] {};
        DWORD length = GetLogicalDriveStringsW(static_cast<DWORD>(std::size(drives)), drives);
        if (length == 0 || length > std::size(drives))
            return volumes;

        // A lista vem como "C:\\\0D:\\\0\0".
        for (const wchar_t* root = drives; *root; root += wcslen(root) + 1)
        {
            Volume volume;
            volume.root = root;

            UINT type = GetDriveTypeW(root);
            volume.driveType = DriveTypeName(type);

            // Não toca em unidades de rede/CD sem mídia para não travar esperando.
            wchar_t label[MAX_PATH + 1] {};
            wchar_t fileSystem[MAX_PATH + 1] {};
            if (GetVolumeInformationW(root, label, MAX_PATH + 1, nullptr, nullptr, nullptr, fileSystem, MAX_PATH + 1))
            {
                volume.label = label;
                volume.fileSystem = fileSystem;

                ULARGE_INTEGER total {}, free {};
                if (GetDiskFreeSpaceExW(root, nullptr, &total, &free))
                {
                    volume.totalBytes = total.QuadPart;
                    volume.freeBytes = free.QuadPart;
                }
            }

            if (type == DRIVE_FIXED || type == DRIVE_REMOVABLE)
            {
                std::wstring path = L"\\\\.\\" + std::wstring(root, 2); // "\\.\C:"
                DeviceHandle device(path);

                std::vector<BYTE> buffer(sizeof(VOLUME_DISK_EXTENTS) + 16 * sizeof(DISK_EXTENT));
                if (device.IsValid() &&
                    device.Control(IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, nullptr, 0, buffer.data(), static_cast<DWORD>(buffer.size())))
                {
                    const auto* extents = reinterpret_cast<const VOLUME_DISK_EXTENTS*>(buffer.data());
                    for (DWORD i = 0; i < extents->NumberOfDiskExtents; ++i)
                    {
                        int disk = static_cast<int>(extents->Extents[i].DiskNumber);
                        if (std::find(volume.diskIndices.begin(), volume.diskIndices.end(), disk) == volume.diskIndices.end())
                            volume.diskIndices.push_back(disk);
                    }
                }
            }

            volumes.push_back(volume);
        }

        return volumes;
    }

    struct DiskMonitor::Impl
    {
        PDH_HQUERY query = nullptr;
        PDH_HCOUNTER idleCounter = nullptr;
        PDH_HCOUNTER readCounter = nullptr;
        PDH_HCOUNTER writeCounter = nullptr;
    };

    DiskMonitor::DiskMonitor()
        : m_impl(std::make_unique<Impl>())
    {
        if (PdhOpenQueryW(nullptr, 0, &m_impl->query) != ERROR_SUCCESS)
        {
            m_impl->query = nullptr;
            return;
        }

        auto add = [&](const wchar_t* path, PDH_HCOUNTER& counter)
        {
            if (PdhAddEnglishCounterW(m_impl->query, path, 0, &counter) != ERROR_SUCCESS)
                counter = nullptr;
        };

        add(L"\\PhysicalDisk(*)\\% Idle Time", m_impl->idleCounter);
        add(L"\\PhysicalDisk(*)\\Disk Read Bytes/sec", m_impl->readCounter);
        add(L"\\PhysicalDisk(*)\\Disk Write Bytes/sec", m_impl->writeCounter);

        PdhCollectQueryData(m_impl->query);
    }

    DiskMonitor::~DiskMonitor()
    {
        if (m_impl->query)
            PdhCloseQuery(m_impl->query);
    }

    std::vector<DiskActivity> DiskMonitor::Sample()
    {
        std::vector<DiskActivity> result;

        if (!m_impl->query || PdhCollectQueryData(m_impl->query) != ERROR_SUCCESS)
            return result;

        // Instâncias: "0 C:", "1 D: E:", "_Total". O número no começo é o índice do disco.
        auto entry = [&](const std::wstring& instance) -> DiskActivity*
        {
            if (instance.empty() || !iswdigit(instance[0]))
                return nullptr;

            int index = _wtoi(instance.c_str());
            for (DiskActivity& activity : result)
            {
                if (activity.index == index)
                    return &activity;
            }

            DiskActivity& activity = result.emplace_back();
            activity.index = index;
            return &activity;
        };

        for (const auto& [instance, value] : detail::ReadCounterArray(m_impl->idleCounter))
        {
            if (DiskActivity* activity = entry(instance))
                activity->activePercent = std::clamp(100.0 - value, 0.0, 100.0);
        }

        for (const auto& [instance, value] : detail::ReadCounterArray(m_impl->readCounter))
        {
            if (DiskActivity* activity = entry(instance))
                activity->readBytesPerSec = value;
        }

        for (const auto& [instance, value] : detail::ReadCounterArray(m_impl->writeCounter))
        {
            if (DiskActivity* activity = entry(instance))
                activity->writeBytesPerSec = value;
        }

        std::sort(result.begin(), result.end(), [](const DiskActivity& a, const DiskActivity& b) { return a.index < b.index; });
        return result;
    }
}
