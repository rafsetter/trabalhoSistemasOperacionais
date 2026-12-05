#include "hwcore/CpuMonitor.h"
#include "Internal.h"

#include <winternl.h>

#include <algorithm>

#pragma comment(lib, "ntdll.lib")

namespace hw
{
    namespace
    {
        // Tempos acumulados (em unidades de 100 ns) de cada processador lógico.
        // Obs.: KernelTime já inclui o IdleTime.
        std::vector<SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION> ReadProcessorTimes()
        {
            std::vector<SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION> times(256);
            ULONG returned = 0;

            NTSTATUS status = NtQuerySystemInformation(
                SystemProcessorPerformanceInformation,
                times.data(),
                static_cast<ULONG>(times.size() * sizeof(times[0])),
                &returned);

            if (status < 0)
                return {};

            times.resize(returned / sizeof(times[0]));
            return times;
        }
    }

    struct CpuMonitor::Impl
    {
        std::vector<SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION> previous;
        PDH_HQUERY query = nullptr;
        PDH_HCOUNTER performanceCounter = nullptr;
        ULONG baseMhz = 0;
    };

    CpuMonitor::CpuMonitor()
        : m_impl(std::make_unique<Impl>())
    {
        m_impl->previous = ReadProcessorTimes();
        m_impl->baseMhz = detail::QueryProcessorMhz().first;

        // "% Processor Performance" = frequência atual / frequência base (é o que o Gerenciador
        // de Tarefas usa para mostrar a "Velocidade"). Nome em inglês funciona em qualquer idioma.
        if (PdhOpenQueryW(nullptr, 0, &m_impl->query) == ERROR_SUCCESS)
        {
            if (PdhAddEnglishCounterW(m_impl->query, L"\\Processor Information(_Total)\\% Processor Performance", 0, &m_impl->performanceCounter) != ERROR_SUCCESS)
                m_impl->performanceCounter = nullptr;

            PdhCollectQueryData(m_impl->query);
        }
    }

    CpuMonitor::~CpuMonitor()
    {
        if (m_impl->query)
            PdhCloseQuery(m_impl->query);
    }

    CpuUsageSample CpuMonitor::Sample()
    {
        CpuUsageSample sample;

        auto current = ReadProcessorTimes();
        size_t count = std::min(current.size(), m_impl->previous.size());

        long long totalBusy = 0;
        long long totalTime = 0;

        for (size_t i = 0; i < count; ++i)
        {
            long long idle = current[i].IdleTime.QuadPart - m_impl->previous[i].IdleTime.QuadPart;
            long long kernel = current[i].KernelTime.QuadPart - m_impl->previous[i].KernelTime.QuadPart;
            long long user = current[i].UserTime.QuadPart - m_impl->previous[i].UserTime.QuadPart;
            long long time = kernel + user;
            long long busy = time - idle;

            double percent = time > 0 ? 100.0 * static_cast<double>(busy) / static_cast<double>(time) : 0.0;
            sample.perProcessorPercent.push_back(std::clamp(percent, 0.0, 100.0));

            totalBusy += busy;
            totalTime += time;
        }

        sample.totalPercent = totalTime > 0
            ? std::clamp(100.0 * static_cast<double>(totalBusy) / static_cast<double>(totalTime), 0.0, 100.0)
            : 0.0;

        m_impl->previous = std::move(current);

        PDH_FMT_COUNTERVALUE value {};
        if (m_impl->performanceCounter &&
            PdhCollectQueryData(m_impl->query) == ERROR_SUCCESS &&
            PdhGetFormattedCounterValue(m_impl->performanceCounter, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, nullptr, &value) == ERROR_SUCCESS &&
            value.doubleValue > 0.0)
        {
            sample.currentMhz = m_impl->baseMhz * value.doubleValue / 100.0;
        }
        else
        {
            sample.currentMhz = detail::QueryProcessorMhz().second;
        }

        return sample;
    }
}
