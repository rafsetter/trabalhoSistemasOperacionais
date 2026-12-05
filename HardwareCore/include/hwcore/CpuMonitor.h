#pragma once

#include <memory>
#include <vector>

namespace hw
{
    struct CpuUsageSample
    {
        double totalPercent = 0.0;
        std::vector<double> perProcessorPercent;   // um valor por processador lógico
        double currentMhz = 0.0;                   // frequência efetiva estimada
    };

    // Mede o uso de CPU pela diferença entre duas leituras dos tempos
    // idle/kernel/user de cada processador (NtQuerySystemInformation).
    // Chame Sample() periodicamente (ex.: a cada 500-1000 ms).
    class CpuMonitor
    {
    public:
        CpuMonitor();
        ~CpuMonitor();

        CpuMonitor(const CpuMonitor&) = delete;
        CpuMonitor& operator=(const CpuMonitor&) = delete;

        CpuUsageSample Sample();

    private:
        struct Impl;
        std::unique_ptr<Impl> m_impl;
    };
}
