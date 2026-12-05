#include "hwcore/CpuInfo.h"
#include "hwcore/Format.h"
#include "Cpuid.h"
#include "Internal.h"

#include <intrin.h>

#include <algorithm>
#include <map>

namespace hw
{
    namespace
    {
        // Usa as funções e constantes de Cpuid.h, adaptadas de https://wiki.osdev.org/CPUID.
        void ReadCpuid(CpuInfo& cpu)
        {
            using namespace x86;

            if (!cpuid_available())
                return;

            uint32_t where[4] {};

            // EAX = 0: fabricante (EBX, EDX, ECX) + maior código básico
            char vendor[13] {};
            const uint32_t maxLeaf = cpuid_vendor(vendor);
            cpu.vendor = FromAnsi(vendor);
            if (const wchar_t* name = FindVendorName(kCpuVendors, vendor))
                cpu.vendorName = name;

            // EAX = 0x80000002..4: nome comercial (3 × 16 caracteres)
            const uint32_t maxExtendedLeaf = static_cast<uint32_t>(cpuid_string(CPUID_INTELEXTENDED, where));

            if (maxExtendedLeaf >= CPUID_INTELBRANDSTRINGEND)
            {
                uint32_t brand[12 + 1] {};   // 48 caracteres + terminador
                cpuid_string(CPUID_INTELBRANDSTRING, brand + 0);
                cpuid_string(CPUID_INTELBRANDSTRINGMORE, brand + 4);
                cpuid_string(CPUID_INTELBRANDSTRINGEND, brand + 8);
                cpu.brand = Trim(FromAnsi(reinterpret_cast<const char*>(brand)));
            }

            uint32_t featuresEcx = 0, extendedEcx = 0;

            // EAX = 1: família/modelo/stepping em EAX, bits de recurso em ECX/EDX
            if (maxLeaf >= CPUID_GETFEATURES)
            {
                cpuid_string(CPUID_GETFEATURES, where);
                const uint32_t eax = where[0];
                featuresEcx = where[2];

                unsigned int baseFamily = (eax >> 8) & 0xF;
                unsigned int baseModel = (eax >> 4) & 0xF;
                unsigned int extendedFamily = (eax >> 20) & 0xFF;
                unsigned int extendedModel = (eax >> 16) & 0xF;

                cpu.stepping = eax & 0xF;
                cpu.family = baseFamily == 0xF ? baseFamily + extendedFamily : baseFamily;
                cpu.model = (baseFamily == 0x6 || baseFamily == 0xF) ? (extendedModel << 4) + baseModel : baseModel;
            }

            if (maxExtendedLeaf >= CPUID_INTELFEATURES)
            {
                cpuid_string(CPUID_INTELFEATURES, where);
                extendedEcx = where[2];
            }

            // Todos os bits de recurso catalogados (ver CpuidFlags.cpp).
            cpu.cpuid = QueryCpuidRegisters();

            // Os principais viram "chips", nesta ordem.
            const wchar_t* chips[] =
            {
                L"MMX", L"SSE", L"SSE2", L"SSE3", L"SSSE3", L"SSE4.1", L"SSE4.2", L"SSE4A", L"x86-64",
                L"AES", L"AVX", L"AVX2", L"AVX-512F", L"FMA3", L"SHA", L"BMI1", L"BMI2", L"POPCNT",
                L"F16C", L"RDRAND", L"VT-x", L"AMD-V",
            };

            for (const wchar_t* chip : chips)
            {
                if (const CpuidFlag* flag = FindCpuidChip(cpu, chip); flag && flag->supported)
                    cpu.instructionSets.push_back(chip);
            }

            cpu.virtualizationSupported = (featuresEcx & CPUID_FEAT_ECX_VMX) || (extendedEcx & CPUID_FEAT_EXT_ECX_SVM);
            cpu.hypervisorPresent = (featuresEcx & CPUID_FEAT_ECX_HYPERVISOR) != 0;

            if (cpu.hypervisorPresent)
            {
                char hypervisor[13] {};
                cpuid_hypervisor_vendor(hypervisor);
                cpu.hypervisorVendor = Trim(FromAnsi(hypervisor));
                if (const wchar_t* name = FindVendorName(kHypervisorVendors, hypervisor))
                    cpu.hypervisorName = name;
            }
        }

        void ReadTopology(CpuInfo& cpu)
        {
            std::map<std::pair<int, int>, CacheLevel> caches;
            std::vector<BYTE> efficiencyClasses;

            detail::ForEachProcessorEntry(detail::QueryLogicalProcessorInfo(RelationAll), [&](const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX& entry)
            {
                switch (entry.Relationship)
                {
                    case RelationProcessorCore:
                    {
                        cpu.physicalCores++;
                        efficiencyClasses.push_back(entry.Processor.EfficiencyClass);

                        for (WORD group = 0; group < entry.Processor.GroupCount; ++group)
                            cpu.logicalProcessors += static_cast<int>(__popcnt64(entry.Processor.GroupMask[group].Mask));
                        break;
                    }

                    case RelationProcessorPackage:
                        cpu.packages++;
                        break;

                    case RelationNumaNode:
                        cpu.numaNodes++;
                        break;

                    case RelationCache:
                    {
                        const CACHE_RELATIONSHIP& cache = entry.Cache;
                        auto key = std::make_pair(static_cast<int>(cache.Level), static_cast<int>(cache.Type));

                        CacheLevel& level = caches[key];
                        level.level = cache.Level;
                        level.type = static_cast<CacheType>(cache.Type);
                        level.sizeBytes = cache.CacheSize;
                        level.lineSize = cache.LineSize;
                        level.associativity = cache.Associativity;
                        level.count++;
                        break;
                    }

                    default:
                        break;
                }
            });

            for (const auto& [key, level] : caches)
                cpu.caches.push_back(level);

            // Em CPUs híbridas os P-cores têm EfficiencyClass maior que os E-cores.
            if (!efficiencyClasses.empty())
            {
                auto [minIt, maxIt] = std::minmax_element(efficiencyClasses.begin(), efficiencyClasses.end());

                if (*minIt == *maxIt)
                {
                    cpu.performanceCores = cpu.physicalCores;
                }
                else
                {
                    BYTE performanceClass = *maxIt;
                    cpu.performanceCores = static_cast<int>(std::count(efficiencyClasses.begin(), efficiencyClasses.end(), performanceClass));
                    cpu.efficiencyCores = cpu.physicalCores - cpu.performanceCores;
                }
            }
        }

        std::wstring ArchitectureName()
        {
            SYSTEM_INFO info {};
            GetNativeSystemInfo(&info);

            switch (info.wProcessorArchitecture)
            {
                case PROCESSOR_ARCHITECTURE_AMD64: return L"x64";
                case PROCESSOR_ARCHITECTURE_INTEL: return L"x86";
                case PROCESSOR_ARCHITECTURE_ARM64: return L"ARM64";
                case PROCESSOR_ARCHITECTURE_ARM:   return L"ARM";
                default:                           return L"Desconhecida";
            }
        }
    }

    CpuInfo QueryCpuInfo()
    {
        CpuInfo cpu;

        ReadCpuid(cpu);
        ReadTopology(cpu);
        cpu.architecture = ArchitectureName();
        cpu.baseMhz = detail::QueryProcessorMhz().first;

        return cpu;
    }

    const wchar_t* CacheTypeName(CacheType type)
    {
        switch (type)
        {
            case CacheType::Data:        return L"Dados";
            case CacheType::Instruction: return L"Instruções";
            case CacheType::Trace:       return L"Trace";
            default:                     return L"Unificada";
        }
    }

    const CpuidFlag* FindCpuidChip(const CpuInfo& cpu, std::wstring_view chip)
    {
        for (const CpuidRegister& reg : cpu.cpuid)
        {
            for (const CpuidFlag& flag : reg.flags)
            {
                if (flag.chip && chip == flag.chip)
                    return &flag;
            }
        }
        return nullptr;
    }

    std::wstring DescribeCache(const CacheLevel& cache)
    {
        std::wstring text;

        if (cache.count > 1)
            text = std::to_wstring(cache.count) + L" x ";

        text += FormatBytes(cache.sizeBytes);

        if (cache.associativity == 0xFF)
            text += L" (totalmente associativa)";
        else if (cache.associativity > 0)
            text += L" (" + std::to_wstring(cache.associativity) + L"-way)";

        return text;
    }

    std::wstring DescribeCacheLevel(const CpuInfo& cpu, int level)
    {
        std::wstring text;

        for (const CacheLevel& cache : cpu.caches)
        {
            if (cache.level != level)
                continue;

            if (!text.empty())
                text += L" + ";

            text += (cache.count > 1 ? std::to_wstring(cache.count) + L" x " : L"") + FormatBytes(cache.sizeBytes);

            if (cache.type == CacheType::Data)
                text += L" D";
            else if (cache.type == CacheType::Instruction)
                text += L" I";
        }

        return text;
    }
}
