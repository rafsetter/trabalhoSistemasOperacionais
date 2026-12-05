#include "hwcore/GpuInfo.h"
#include "hwcore/Format.h"
#include "Internal.h"

#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>

#include <algorithm>
#include <cwchar>

#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3d11.lib")

using Microsoft::WRL::ComPtr;

namespace hw
{
    namespace
    {
        const wchar_t* VendorName(UINT vendorId)
        {
            switch (vendorId)
            {
                case 0x10DE: return L"NVIDIA";
                case 0x1002:
                case 0x1022: return L"AMD";
                case 0x8086: return L"Intel";
                case 0x1414: return L"Microsoft";
                case 0x5143: return L"Qualcomm";
                case 0x13B5: return L"ARM";
                case 0x15AD: return L"VMware";
                case 0x80EE: return L"VirtualBox";
                default:     return L"Desconhecido";
            }
        }

        std::wstring DriverVersion(IDXGIAdapter1* adapter)
        {
            // O DXGI devolve a versão do driver user-mode como 4 números de 16 bits.
            LARGE_INTEGER version {};
            if (FAILED(adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice), &version)))
                return {};

            wchar_t text[64];
            swprintf_s(text, L"%u.%u.%u.%u",
                HIWORD(version.HighPart), LOWORD(version.HighPart),
                HIWORD(version.LowPart), LOWORD(version.LowPart));
            return text;
        }

        std::wstring FeatureLevel(IDXGIAdapter1* adapter)
        {
            const D3D_FEATURE_LEVEL levels[] =
            {
                D3D_FEATURE_LEVEL_12_1, D3D_FEATURE_LEVEL_12_0,
                D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0,
                D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0,
                D3D_FEATURE_LEVEL_9_3,  D3D_FEATURE_LEVEL_9_2, D3D_FEATURE_LEVEL_9_1,
            };

            // Com ppDevice = nullptr o D3D11 só informa o maior nível suportado, sem criar o device.
            D3D_FEATURE_LEVEL level {};
            HRESULT hr = D3D11CreateDevice(adapter, D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0,
                levels, static_cast<UINT>(std::size(levels)), D3D11_SDK_VERSION, nullptr, &level, nullptr);

            if (FAILED(hr))
                return {};

            wchar_t text[16];
            swprintf_s(text, L"%u_%u", (level >> 12) & 0xF, (level >> 8) & 0xF);
            return text;
        }

        bool ParseLuid(const std::wstring& instance, uint32_t& low, int32_t& high)
        {
            size_t position = instance.find(L"luid_0x");
            if (position == std::wstring::npos)
                return false;

            unsigned int h = 0, l = 0;
            if (swscanf_s(instance.c_str() + position, L"luid_0x%x_0x%x", &h, &l) != 2)
                return false;

            high = static_cast<int32_t>(h);
            low = l;
            return true;
        }

        GpuUsage& FindOrAdd(std::vector<GpuUsage>& list, uint32_t low, int32_t high)
        {
            for (GpuUsage& usage : list)
            {
                if (usage.luidLow == low && usage.luidHigh == high)
                    return usage;
            }

            GpuUsage& usage = list.emplace_back();
            usage.luidLow = low;
            usage.luidHigh = high;
            return usage;
        }
    }

    std::vector<GpuInfo> QueryGpus()
    {
        std::vector<GpuInfo> gpus;

        ComPtr<IDXGIFactory1> factory;
        if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))
            return gpus;

        ComPtr<IDXGIAdapter1> adapter;
        for (UINT i = 0; factory->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; ++i)
        {
            DXGI_ADAPTER_DESC1 desc {};
            if (FAILED(adapter->GetDesc1(&desc)))
                continue;

            if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
                continue;

            GpuInfo gpu;
            gpu.name = Trim(desc.Description);
            gpu.vendorId = desc.VendorId;
            gpu.vendor = VendorName(desc.VendorId);
            gpu.deviceId = desc.DeviceId;
            gpu.subSysId = desc.SubSysId;
            gpu.revision = desc.Revision;
            gpu.dedicatedVideoMemory = desc.DedicatedVideoMemory;
            gpu.dedicatedSystemMemory = desc.DedicatedSystemMemory;
            gpu.sharedSystemMemory = desc.SharedSystemMemory;
            gpu.luidLow = desc.AdapterLuid.LowPart;
            gpu.luidHigh = desc.AdapterLuid.HighPart;
            gpu.driverVersion = DriverVersion(adapter.Get());
            gpu.featureLevel = FeatureLevel(adapter.Get());

            gpus.push_back(gpu);
        }

        return gpus;
    }

    std::vector<DisplayInfo> QueryDisplays()
    {
        std::vector<DisplayInfo> displays;

        DISPLAY_DEVICEW adapter { sizeof(adapter) };
        for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &adapter, 0); ++i)
        {
            if (adapter.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP)
            {
                DisplayInfo display;
                display.adapterName = adapter.DeviceString;
                display.primary = (adapter.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) != 0;

                DISPLAY_DEVICEW monitor { sizeof(monitor) };
                if (EnumDisplayDevicesW(adapter.DeviceName, 0, &monitor, 0))
                    display.monitorName = monitor.DeviceString;

                DEVMODEW mode {};
                mode.dmSize = sizeof(mode);
                if (EnumDisplaySettingsW(adapter.DeviceName, ENUM_CURRENT_SETTINGS, &mode))
                {
                    display.width = mode.dmPelsWidth;
                    display.height = mode.dmPelsHeight;
                    display.refreshHz = mode.dmDisplayFrequency;
                    display.bitsPerPixel = mode.dmBitsPerPel;
                }

                displays.push_back(display);
            }

            adapter = DISPLAY_DEVICEW { sizeof(adapter) };
        }

        return displays;
    }

    std::vector<Resolution> QueryResolutions(Resolution& current)
    {
        // nullptr = monitor principal. Cada índice é um modo (resolução + cores + frequência).
        std::vector<Resolution> list;
        DEVMODEW mode {};
        mode.dmSize = sizeof(mode);
        for (DWORD i = 0; EnumDisplaySettingsW(nullptr, i, &mode); ++i)
        {
            if (mode.dmPelsWidth >= 800 && mode.dmPelsHeight >= 600)
                list.push_back({ mode.dmPelsWidth, mode.dmPelsHeight });
        }

        current = {};
        if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode))
        {
            current = { mode.dmPelsWidth, mode.dmPelsHeight };
            list.push_back(current);
        }

        std::sort(list.begin(), list.end(), [](const Resolution& a, const Resolution& b)
        {
            return a.width != b.width ? a.width > b.width : a.height > b.height;
        });
        list.erase(std::unique(list.begin(), list.end(), [](const Resolution& a, const Resolution& b)
        {
            return a.width == b.width && a.height == b.height;
        }), list.end());
        return list;
    }

    struct GpuMonitor::Impl
    {
        PDH_HQUERY query = nullptr;
        PDH_HCOUNTER engineCounter = nullptr;
        PDH_HCOUNTER dedicatedCounter = nullptr;
        PDH_HCOUNTER sharedCounter = nullptr;
    };

    GpuMonitor::GpuMonitor()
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

        add(L"\\GPU Engine(*)\\Utilization Percentage", m_impl->engineCounter);
        add(L"\\GPU Adapter Memory(*)\\Dedicated Usage", m_impl->dedicatedCounter);
        add(L"\\GPU Adapter Memory(*)\\Shared Usage", m_impl->sharedCounter);

        PdhCollectQueryData(m_impl->query);
    }

    GpuMonitor::~GpuMonitor()
    {
        if (m_impl->query)
            PdhCloseQuery(m_impl->query);
    }

    std::vector<GpuUsage> GpuMonitor::Sample()
    {
        std::vector<GpuUsage> result;

        if (!m_impl->query || PdhCollectQueryData(m_impl->query) != ERROR_SUCCESS)
            return result;

        // Instâncias têm a forma "pid_1234_luid_0x00000000_0x0000D1B8_phys_0_eng_0_engtype_3D":
        // soma todos os processos por (adaptador, tipo de engine).
        for (const auto& [instance, value] : detail::ReadCounterArray(m_impl->engineCounter))
        {
            uint32_t low;
            int32_t high;
            if (!ParseLuid(instance, low, high))
                continue;

            size_t position = instance.find(L"engtype_");
            std::wstring engine = position != std::wstring::npos ? instance.substr(position + 8) : L"?";

            FindOrAdd(result, low, high).engines[engine] += value;
        }

        for (GpuUsage& usage : result)
        {
            for (auto& [engine, value] : usage.engines)
            {
                value = std::min(value, 100.0);
                usage.utilizationPercent = std::max(usage.utilizationPercent, value);
            }
        }

        for (const auto& [instance, value] : detail::ReadCounterArray(m_impl->dedicatedCounter))
        {
            uint32_t low;
            int32_t high;
            if (ParseLuid(instance, low, high))
                FindOrAdd(result, low, high).dedicatedUsedBytes = static_cast<uint64_t>(value);
        }

        for (const auto& [instance, value] : detail::ReadCounterArray(m_impl->sharedCounter))
        {
            uint32_t low;
            int32_t high;
            if (ParseLuid(instance, low, high))
                FindOrAdd(result, low, high).sharedUsedBytes = static_cast<uint64_t>(value);
        }

        return result;
    }
}
