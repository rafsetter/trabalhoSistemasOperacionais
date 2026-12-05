#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace hw
{
    struct GpuInfo
    {
        std::wstring name;
        std::wstring vendor;
        uint32_t vendorId = 0;
        uint32_t deviceId = 0;
        uint32_t subSysId = 0;
        uint32_t revision = 0;
        uint64_t dedicatedVideoMemory = 0;   // VRAM
        uint64_t dedicatedSystemMemory = 0;
        uint64_t sharedSystemMemory = 0;     // RAM que a GPU pode usar
        std::wstring driverVersion;
        std::wstring featureLevel;           // maior Direct3D feature level suportado
        bool software = false;               // ex.: "Microsoft Basic Render Driver"
        uint32_t luidLow = 0;                // identifica o adaptador (liga com GpuMonitor)
        int32_t luidHigh = 0;
    };

    // Inclui apenas adaptadores de hardware (sem o renderizador por software).
    std::vector<GpuInfo> QueryGpus();

    struct DisplayInfo
    {
        std::wstring adapterName;
        std::wstring monitorName;
        uint32_t width = 0;
        uint32_t height = 0;
        uint32_t refreshHz = 0;
        uint32_t bitsPerPixel = 0;
        bool primary = false;
    };

    std::vector<DisplayInfo> QueryDisplays();

    struct Resolution
    {
        uint32_t width = 0;
        uint32_t height = 0;
    };

    // Resoluções que o monitor principal aceita, da maior para a menor (a mesma lista das
    // Configurações de vídeo do Windows, que também esconde as menores que 800 x 600).
    // "current" recebe a resolução em uso agora.
    std::vector<Resolution> QueryResolutions(Resolution& current);

    struct GpuUsage
    {
        uint32_t luidLow = 0;
        int32_t luidHigh = 0;
        double utilizationPercent = 0.0;          // engine mais ocupada (como o Gerenciador de Tarefas)
        std::map<std::wstring, double> engines;   // "3D", "Copy", "VideoDecode"... -> %
        uint64_t dedicatedUsedBytes = 0;
        uint64_t sharedUsedBytes = 0;
    };

    // Usa os contadores de desempenho "GPU Engine" e "GPU Adapter Memory" (Windows 10 1709+).
    class GpuMonitor
    {
    public:
        GpuMonitor();
        ~GpuMonitor();

        GpuMonitor(const GpuMonitor&) = delete;
        GpuMonitor& operator=(const GpuMonitor&) = delete;

        std::vector<GpuUsage> Sample();

    private:
        struct Impl;
        std::unique_ptr<Impl> m_impl;
    };
}
