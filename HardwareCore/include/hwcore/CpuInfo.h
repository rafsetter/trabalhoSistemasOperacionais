#pragma once

#include "hwcore/CpuidFlags.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace hw
{
    enum class CacheType { Unified, Instruction, Data, Trace };

    struct CacheLevel
    {
        int level = 0;
        CacheType type = CacheType::Unified;
        uint32_t sizeBytes = 0;     // tamanho de UMA instância
        uint32_t lineSize = 0;
        int associativity = 0;      // 0xFF = totalmente associativa
        int count = 0;              // quantas instâncias existem (ex.: uma por core)
    };

    struct CpuInfo
    {
        std::wstring vendor;        // string do CPUID: "GenuineIntel", "AuthenticAMD"
        std::wstring vendorName;    // "Intel", "AMD"... (vazio se a string não for conhecida)
        std::wstring brand;         // "AMD Ryzen 7 5800X 8-Core Processor"
        std::wstring architecture;  // "x64", "ARM64"...

        uint32_t family = 0;
        uint32_t model = 0;
        uint32_t stepping = 0;

        int packages = 0;
        int physicalCores = 0;
        int logicalProcessors = 0;
        int performanceCores = 0;   // CPUs híbridas (Intel 12ª geração+): P-cores
        int efficiencyCores = 0;    // E-cores (0 se não for híbrida)
        int numaNodes = 0;

        uint32_t baseMhz = 0;

        std::vector<CacheLevel> caches;
        std::vector<std::wstring> instructionSets;  // rótulos dos principais recursos presentes ("SSE4.2", "AVX2"...)
        std::vector<CpuidRegister> cpuid;           // catálogo completo de bits CPUID, com o que esta CPU tem

        bool hypervisorPresent = false;
        std::wstring hypervisorVendor;          // string do CPUID 0x40000000: "Microsoft Hv", "VMwareVMware"...
        std::wstring hypervisorName;            // "Microsoft Hyper-V", "VMware"... (vazio se desconhecido)
        bool virtualizationSupported = false;   // VT-x / AMD-V
    };

    CpuInfo QueryCpuInfo();

    // Bit do catálogo CPUID correspondente a um rótulo de instructionSets (nullptr se não existir).
    const CpuidFlag* FindCpuidChip(const CpuInfo& cpu, std::wstring_view chip);

    // "8 x 48 KB (12-way)"
    std::wstring DescribeCache(const CacheLevel& cache);

    // Resumo de um nível inteiro. Ex.: L1 -> "8 x 48 KB D + 8 x 32 KB I". "" se não existir.
    std::wstring DescribeCacheLevel(const CpuInfo& cpu, int level);

    const wchar_t* CacheTypeName(CacheType type);
}
