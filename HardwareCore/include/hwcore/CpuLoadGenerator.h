#pragma once

#include <cstdint>
#include <memory>

namespace hw
{
    // Gera carga artificial de CPU: uma thread por processador lógico, cada uma
    // presa (afinidade) ao seu processador. Em cada ciclo de 50 ms a thread fica
    // uma fração do tempo procurando números primos e o resto dormindo.
    //
    // Com a compensação ligada (padrão), uma thread de controle mede o uso real de
    // cada core a cada 250 ms e ajusta essa fração para que o uso TOTAL do core
    // (nossa carga + outros processos) fique no alvo. Desligada, só a nossa carga
    // fica no alvo e o uso de fundo soma por cima.
    class CpuLoadGenerator
    {
    public:
        CpuLoadGenerator();
        ~CpuLoadGenerator();

        CpuLoadGenerator(const CpuLoadGenerator&) = delete;
        CpuLoadGenerator& operator=(const CpuLoadGenerator&) = delete;

        // 0..100. As threads são criadas na primeira vez que o alvo passa de 0.
        void SetTargetPercent(int percent);
        int TargetPercent() const;

        void SetCompensateBackground(bool enabled);
        bool CompensateBackground() const;

        // Fração média de trabalho que as nossas threads estão usando agora (0..100).
        double AverageDutyPercent() const;

        int ThreadCount() const;
        uint64_t PrimesFound() const;
        uint64_t LargestPrime() const;

        void Stop();

    private:
        struct Impl;
        std::unique_ptr<Impl> m_impl;
    };
}
