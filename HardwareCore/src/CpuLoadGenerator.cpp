#include "hwcore/CpuLoadGenerator.h"
#include "hwcore/CpuMonitor.h"
#include "Internal.h"

#include <algorithm>
#include <atomic>
#include <bit>
#include <mutex>
#include <thread>
#include <vector>

namespace hw
{
    namespace
    {
        // Duração de um ciclo trabalho+descanso. Curto o bastante para o uso parecer
        // constante em qualquer gráfico (que costuma amostrar a cada 0,5-1 s).
        constexpr double kCycleSeconds = 0.050;

        // Depois dessa janela a contabilidade de compensação recomeça do zero.
        constexpr double kAccountingWindowSeconds = 1.0;

        // Controle em malha fechada: período de medição e ganho do integrador.
        constexpr DWORD kControlPeriodMs = 250;
        constexpr double kControlGain = 0.4;

        double NowSeconds()
        {
            static const double frequency = []
            {
                LARGE_INTEGER f;
                QueryPerformanceFrequency(&f);
                return static_cast<double>(f.QuadPart);
            }();

            LARGE_INTEGER counter;
            QueryPerformanceCounter(&counter);
            return static_cast<double>(counter.QuadPart) / frequency;
        }

        // Divisão por tentativa: propositalmente "burra" para gastar CPU de verdade.
        bool IsPrime(uint64_t n)
        {
            if (n < 2)
                return false;
            if (n % 2 == 0)
                return n == 2;

            for (uint64_t d = 3; d * d <= n; d += 2)
            {
                if (n % d == 0)
                    return false;
            }

            return true;
        }
    }

    struct CpuLoadGenerator::Impl
    {
        struct Slot
        {
            GROUP_AFFINITY affinity {};

            // Correção somada ao alvo (pontos percentuais), calculada pela thread de controle.
            // Ex.: alvo 50%, outros processos usando 10% do core -> offset ~ -10.
            std::atomic<double> offset { 0.0 };
        };

        std::atomic<int> targetPercent { 0 };
        std::atomic<bool> compensate { true };
        std::atomic<uint64_t> primesFound { 0 };
        std::atomic<uint64_t> largestPrime { 0 };

        HANDLE stopEvent = nullptr;     // manual-reset: acorda todas as threads de uma vez
        std::vector<std::unique_ptr<Slot>> slots;
        std::vector<std::thread> threads;
        std::thread controller;
        mutable std::mutex mutex;

        void StartThreads();
        void Worker(Slot& slot, uint64_t firstCandidate);
        void Controller();
        void IdleFor(HANDLE timer, double seconds) const;
        double DutyFor(const Slot& slot, int target) const;
    };

    double CpuLoadGenerator::Impl::DutyFor(const Slot& slot, int target) const
    {
        if (target <= 0)
            return 0.0;
        if (target >= 100)
            return 100.0;
        if (!compensate.load(std::memory_order_relaxed))
            return target;

        return std::clamp(target + slot.offset.load(std::memory_order_relaxed), 0.0, 100.0);
    }

    void CpuLoadGenerator::Impl::StartThreads()
    {
        std::vector<GROUP_AFFINITY> processors = detail::EnumerateLogicalProcessors();

        ResetEvent(stopEvent);
        slots.clear();
        threads.reserve(processors.size());

        for (size_t i = 0; i < processors.size(); ++i)
        {
            auto slot = std::make_unique<Slot>();
            slot->affinity = processors[i];

            // Cada thread começa num trecho diferente da reta numérica.
            uint64_t firstCandidate = 1'000'000'001ull + i * 100'000'000ull;
            threads.emplace_back(&Impl::Worker, this, std::ref(*slot), firstCandidate);
            slots.push_back(std::move(slot));
        }

        controller = std::thread(&Impl::Controller, this);
    }

    void CpuLoadGenerator::Impl::IdleFor(HANDLE timer, double seconds) const
    {
        if (timer)
        {
            // Tempo relativo é negativo, em unidades de 100 ns.
            LARGE_INTEGER dueTime;
            dueTime.QuadPart = -static_cast<LONGLONG>(seconds * 10'000'000.0);

            if (SetWaitableTimer(timer, &dueTime, 0, nullptr, nullptr, FALSE))
            {
                HANDLE handles[] = { timer, stopEvent };
                WaitForMultipleObjects(2, handles, FALSE, INFINITE);
                return;
            }
        }

        WaitForSingleObject(stopEvent, static_cast<DWORD>(seconds * 1000.0));
    }

    void CpuLoadGenerator::Impl::Worker(Slot& slot, uint64_t candidate)
    {
        // Prende a thread a um único processador lógico para que a carga
        // apareça distribuída em todos os cores, e não pulando entre eles.
        GROUP_AFFINITY affinity = slot.affinity;
        SetThreadGroupAffinity(GetCurrentThread(), &affinity, nullptr);

        // Prioridade abaixo do normal: a interface continua respondendo mesmo em 100%.
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);

        // O Sleep() comum tem resolução de ~15,6 ms, o que estragaria ciclos de 50 ms.
        // O timer de alta resolução (Windows 10 1803+) acorda com erro < 1 ms.
        HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        if (!timer)
            timer = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);

        const uint64_t firstCandidate = candidate | 1;
        candidate = firstCandidate;

        int currentTarget = -1;
        double busyTotal = 0.0;
        double idleTotal = 0.0;

        while (WaitForSingleObject(stopEvent, 0) == WAIT_TIMEOUT)
        {
            int target = targetPercent.load(std::memory_order_relaxed);

            if (target != currentTarget)
            {
                currentTarget = target;
                busyTotal = idleTotal = 0.0;
            }

            if (target <= 0)
            {
                // Parada: só confere o alvo de vez em quando (custo ~0).
                WaitForSingleObject(stopEvent, 50);
                continue;
            }

            double duty = DutyFor(slot, target);

            if (duty < 0.5)
            {
                // Os outros processos já ocupam o core inteiro: só descansa.
                busyTotal = idleTotal = 0.0;
                IdleFor(timer, kCycleSeconds);
                continue;
            }

            // ---- Fase de trabalho: procura primos até completar a fatia do ciclo ----
            double start = NowSeconds();
            double busyUntil = start + kCycleSeconds * duty / 100.0;
            double now = start;

            do
            {
                if (IsPrime(candidate))
                {
                    primesFound.fetch_add(1, std::memory_order_relaxed);

                    uint64_t largest = largestPrime.load(std::memory_order_relaxed);
                    while (candidate > largest && !largestPrime.compare_exchange_weak(largest, candidate, std::memory_order_relaxed))
                    {
                    }
                }

                candidate += 2;
                if (candidate > firstCandidate + 50'000'000ull)
                    candidate = firstCandidate;

                now = NowSeconds();
            }
            while (now < busyUntil);

            busyTotal += now - start;

            if (duty >= 100.0)
                continue;

            // ---- Fase de descanso ----
            // Em vez de dormir sempre o mesmo tempo, calcula quanto falta dormir para que
            // trabalho / (trabalho + descanso) = duty. Assim, se o Windows acordar a thread
            // atrasada, o próximo descanso é encurtado e a média continua certa.
            double idleWanted = busyTotal * (100.0 - duty) / duty - idleTotal;

            if (idleWanted > 0.0)
            {
                double idleStart = NowSeconds();
                IdleFor(timer, idleWanted);
                idleTotal += NowSeconds() - idleStart;
            }

            if (busyTotal + idleTotal > kAccountingWindowSeconds)
                busyTotal = idleTotal = 0.0;
        }

        if (timer)
            CloseHandle(timer);
    }

    void CpuLoadGenerator::Impl::Controller()
    {
        // O monitor só enxerga os processadores do grupo desta thread (até 64).
        // Em máquinas com mais grupos, as threads dos outros grupos ficam sem correção.
        GROUP_AFFINITY ownGroup {};
        GetThreadGroupAffinity(GetCurrentThread(), &ownGroup);

        CpuMonitor monitor;
        int lastTarget = -1;

        while (WaitForSingleObject(stopEvent, kControlPeriodMs) == WAIT_TIMEOUT)
        {
            CpuUsageSample sample = monitor.Sample();
            int target = targetPercent.load(std::memory_order_relaxed);

            // A amostra logo após uma troca de alvo mistura o antes e o depois: descarta.
            bool targetChanged = target != lastTarget;
            lastTarget = target;

            if (targetChanged || target <= 0 || target >= 100 || !compensate.load(std::memory_order_relaxed))
                continue;

            for (const auto& slot : slots)
            {
                if (slot->affinity.Group != ownGroup.Group)
                    continue;

                size_t index = static_cast<size_t>(std::countr_zero(static_cast<unsigned long long>(slot->affinity.Mask)));
                if (index >= sample.perProcessorPercent.size())
                    continue;

                // Integrador simples: erro positivo (uso abaixo do alvo) aumenta a nossa fatia.
                double error = target - sample.perProcessorPercent[index];
                double offset = slot->offset.load(std::memory_order_relaxed) + kControlGain * error;
                slot->offset.store(std::clamp(offset, -static_cast<double>(target), 100.0 - target), std::memory_order_relaxed);
            }
        }
    }

    CpuLoadGenerator::CpuLoadGenerator()
        : m_impl(std::make_unique<Impl>())
    {
        m_impl->stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    }

    CpuLoadGenerator::~CpuLoadGenerator()
    {
        Stop();
        CloseHandle(m_impl->stopEvent);
    }

    void CpuLoadGenerator::SetTargetPercent(int percent)
    {
        percent = std::clamp(percent, 0, 100);
        m_impl->targetPercent.store(percent, std::memory_order_relaxed);

        std::lock_guard lock(m_impl->mutex);
        if (percent > 0 && m_impl->threads.empty())
            m_impl->StartThreads();
    }

    int CpuLoadGenerator::TargetPercent() const
    {
        return m_impl->targetPercent.load(std::memory_order_relaxed);
    }

    void CpuLoadGenerator::SetCompensateBackground(bool enabled)
    {
        m_impl->compensate.store(enabled, std::memory_order_relaxed);
    }

    bool CpuLoadGenerator::CompensateBackground() const
    {
        return m_impl->compensate.load(std::memory_order_relaxed);
    }

    double CpuLoadGenerator::AverageDutyPercent() const
    {
        std::lock_guard lock(m_impl->mutex);
        if (m_impl->slots.empty())
            return 0.0;

        int target = m_impl->targetPercent.load(std::memory_order_relaxed);
        double sum = 0.0;
        for (const auto& slot : m_impl->slots)
            sum += m_impl->DutyFor(*slot, target);

        return sum / static_cast<double>(m_impl->slots.size());
    }

    int CpuLoadGenerator::ThreadCount() const
    {
        std::lock_guard lock(m_impl->mutex);
        return static_cast<int>(m_impl->threads.size());
    }

    uint64_t CpuLoadGenerator::PrimesFound() const
    {
        return m_impl->primesFound.load(std::memory_order_relaxed);
    }

    uint64_t CpuLoadGenerator::LargestPrime() const
    {
        return m_impl->largestPrime.load(std::memory_order_relaxed);
    }

    void CpuLoadGenerator::Stop()
    {
        std::lock_guard lock(m_impl->mutex);

        m_impl->targetPercent.store(0, std::memory_order_relaxed);
        SetEvent(m_impl->stopEvent);

        for (std::thread& thread : m_impl->threads)
            thread.join();

        if (m_impl->controller.joinable())
            m_impl->controller.join();

        m_impl->threads.clear();
        m_impl->slots.clear();
    }
}
