#pragma once

// Acesso à instrução CPUID, adaptado da página "CPUID" da OSDev Wiki:
//   [OSDev] https://wiki.osdev.org/CPUID  (revisão oldid=29188, editada em 19/07/2024)
// Cada item diz de qual seção da página veio. O que não está na página tem a própria fonte:
//   [SDM1]  Intel 64 and IA-32 Architectures Software Developer's Manual, Vol. 1, cap. 21 "CPUID"
//   [APM3]  AMD64 Architecture Programmer's Manual, Vol. 3, apêndice E
//   [TLFS]  Microsoft, "Hypervisor Top Level Functional Specification", seção "Hypervisor CPUID Leaves"
//           https://learn.microsoft.com/virtualization/hyper-v-on-windows/tlfs/feature-discovery
//
// Diferenças em relação à página:
//   - A OSDev usa asm inline do GCC; o MSVC não aceita asm inline em x64, então as funções
//     usam os intrínsecos __cpuid/__cpuidex de <intrin.h>, que geram a mesma instrução CPUID.
//   - As strings de fabricante viraram constexpr em vez de #define, e os bits usam 1u << n
//     (sem o u, 1 << 31 estoura o int).

#include <intrin.h>

#include <cstdint>
#include <cstring>
#include <string_view>

namespace hw::x86
{
    // ------------------------------------------------------------------ Disponibilidade
    // [OSDev "Checking CPUID availability"]: a CPU tem CPUID se o bit ID (0x200000) do EFLAGS
    // puder ser alterado.
    constexpr uint32_t EFLAGS_ID = 0x00200000;

    inline bool cpuid_available()
    {
#if defined(_M_X64)
        // Todo processador x86-64 tem CPUID: o próprio modo 64 bits é detectado por ele [APM3].
        return true;
#else
        // A rotina em assembly da OSDev, com os intrínsecos que viram pushfd/popfd.
        // (A página avisa que em C o compilador poderia mexer no EFLAGS no meio do caminho;
        // __readeflags/__writeeflags evitam isso por serem traduzidos direto para pushfd/popfd.)
        const unsigned int original = __readeflags();
        __writeeflags(original ^ EFLAGS_ID);
        const bool changed = ((__readeflags() ^ original) & EFLAGS_ID) != 0;
        __writeeflags(original);
        return changed;
#endif
    }

    // ------------------------------------------------------------------ Códigos (EAX)
    // [OSDev "Using CPUID from GCC"], enum cpuid_requests (código de domínio público do Clicker).
    enum cpuid_requests : uint32_t
    {
        CPUID_GETVENDORSTRING,                  // 0: fabricante + maior código básico
        CPUID_GETFEATURES,                      // 1: assinatura (família/modelo) + bits de recurso
        CPUID_GETTLB,                           // 2
        CPUID_GETSERIAL,                        // 3
        CPUID_INTELEXTENDED = 0x80000000,       // maior código estendido
        CPUID_INTELFEATURES,                    // 0x80000001: recursos estendidos (AMD64)
        CPUID_INTELBRANDSTRING,                 // 0x80000002..4: nome comercial, 16 caracteres cada
        CPUID_INTELBRANDSTRINGMORE,
        CPUID_INTELBRANDSTRINGEND,
    };

    // Não estão na OSDev:
    constexpr uint32_t CPUID_GETEXTENDEDFEATURES = 0x00000007;   // recursos estendidos (subleaf em ECX) [SDM1][APM3]
    constexpr uint32_t CPUID_HYPERVISORVENDOR = 0x40000000;      // fabricante do hypervisor [TLFS]

    // ------------------------------------------------------------------ Execução
    // [OSDev "Using CPUID from GCC"]: cpuid(code, a, d) devolve só EAX e EDX.
    inline void cpuid(uint32_t code, uint32_t* a, uint32_t* d)
    {
        int regs[4];
        __cpuid(regs, static_cast<int>(code));
        *a = static_cast<uint32_t>(regs[0]);
        *d = static_cast<uint32_t>(regs[3]);
    }

    // [OSDev "Using CPUID from GCC"]: cpuid_string(code, where) grava where[0..3] = EAX, EBX,
    // ECX, EDX e devolve EAX.
    inline int cpuid_string(uint32_t code, uint32_t where[4])
    {
        __cpuid(reinterpret_cast<int*>(where), static_cast<int>(code));
        return static_cast<int>(where[0]);
    }

    // Igual a cpuid_string, mas com ECX = subleaf. A OSDev não cobre subleafs; o leaf 7 precisa
    // deles [SDM1][APM3].
    inline int cpuid_string_count(uint32_t code, uint32_t subleaf, uint32_t where[4])
    {
        __cpuidex(reinterpret_cast<int*>(where), static_cast<int>(code), static_cast<int>(subleaf));
        return static_cast<int>(where[0]);
    }

    // ------------------------------------------------------------------ Fabricante
    // [OSDev "CPU Vendor ID String"]: com EAX = 0 a CPU devolve o fabricante em EBX, EDX e ECX,
    // nessa ordem (12 caracteres), e em EAX o maior código básico suportado.
    inline uint32_t cpuid_vendor(char vendor[13])
    {
        uint32_t where[4];
        cpuid_string(CPUID_GETVENDORSTRING, where);
        std::memcpy(vendor + 0, &where[1], 4);   // EBX
        std::memcpy(vendor + 4, &where[3], 4);   // EDX
        std::memcpy(vendor + 8, &where[2], 4);   // ECX
        vendor[12] = '\0';
        return where[0];
    }

    // [TLFS]: com EAX = 0x40000000 o hypervisor devolve o nome dele em EBX, ECX e EDX (ordem
    // diferente do leaf 0). Só faz sentido se CPUID_FEAT_ECX_HYPERVISOR estiver ligado.
    inline uint32_t cpuid_hypervisor_vendor(char vendor[13])
    {
        uint32_t where[4];
        cpuid_string(CPUID_HYPERVISORVENDOR, where);
        std::memcpy(vendor + 0, &where[1], 4);   // EBX
        std::memcpy(vendor + 4, &where[2], 4);   // ECX
        std::memcpy(vendor + 8, &where[3], 4);   // EDX
        vendor[12] = '\0';
        return where[0];
    }

    // [OSDev "CPU Vendor ID String"]: "Vendor strings from CPUs."
    constexpr const char* CPUID_VENDOR_AMD           = "AuthenticAMD";
    constexpr const char* CPUID_VENDOR_AMD_OLD       = "AMDisbetter!";   // amostras de engenharia do AMD K5
    constexpr const char* CPUID_VENDOR_INTEL         = "GenuineIntel";
    constexpr const char* CPUID_VENDOR_VIA           = "VIA VIA VIA ";
    constexpr const char* CPUID_VENDOR_TRANSMETA     = "GenuineTMx86";
    constexpr const char* CPUID_VENDOR_TRANSMETA_OLD = "TransmetaCPU";
    constexpr const char* CPUID_VENDOR_CYRIX         = "CyrixInstead";
    constexpr const char* CPUID_VENDOR_CENTAUR       = "CentaurHauls";
    constexpr const char* CPUID_VENDOR_NEXGEN        = "NexGenDriven";
    constexpr const char* CPUID_VENDOR_UMC           = "UMC UMC UMC ";
    constexpr const char* CPUID_VENDOR_SIS           = "SiS SiS SiS ";
    constexpr const char* CPUID_VENDOR_NSC           = "Geode by NSC";
    constexpr const char* CPUID_VENDOR_RISE          = "RiseRiseRise";
    constexpr const char* CPUID_VENDOR_VORTEX        = "Vortex86 SoC";
    constexpr const char* CPUID_VENDOR_AO486         = "MiSTer AO486";
    constexpr const char* CPUID_VENDOR_AO486_OLD     = "GenuineAO486";
    constexpr const char* CPUID_VENDOR_ZHAOXIN       = "  Shanghai  ";
    constexpr const char* CPUID_VENDOR_HYGON         = "HygonGenuine";
    constexpr const char* CPUID_VENDOR_ELBRUS        = "E2K MACHINE ";

    // [OSDev "CPU Vendor ID String"]: "Vendor strings from hypervisors."
    constexpr const char* CPUID_VENDOR_QEMU          = "TCGTCGTCGTCG";
    constexpr const char* CPUID_VENDOR_KVM           = " KVMKVMKVM  ";
    constexpr const char* CPUID_VENDOR_VMWARE        = "VMwareVMware";
    constexpr const char* CPUID_VENDOR_VIRTUALBOX    = "VBoxVBoxVBox";
    constexpr const char* CPUID_VENDOR_XEN           = "XenVMMXenVMM";
    constexpr const char* CPUID_VENDOR_HYPERV        = "Microsoft Hv";
    constexpr const char* CPUID_VENDOR_PARALLELS     = " prl hyperv ";
    constexpr const char* CPUID_VENDOR_PARALLELS_ALT = " lrpepyh vr ";   // Parallels às vezes troca a ordem dos bytes
    constexpr const char* CPUID_VENDOR_BHYVE         = "bhyve bhyve ";
    constexpr const char* CPUID_VENDOR_QNX           = " QNXQVMBSQG ";

    struct VendorEntry
    {
        const char* id;
        const wchar_t* name;
    };

    // Nome legível de cada string acima (os nomes são nossos; as strings são da OSDev).
    inline constexpr VendorEntry kCpuVendors[] =
    {
        { CPUID_VENDOR_AMD,           L"AMD" },
        { CPUID_VENDOR_AMD_OLD,       L"AMD (amostra de engenharia do K5)" },
        { CPUID_VENDOR_INTEL,         L"Intel" },
        { CPUID_VENDOR_VIA,           L"VIA" },
        { CPUID_VENDOR_TRANSMETA,     L"Transmeta" },
        { CPUID_VENDOR_TRANSMETA_OLD, L"Transmeta" },
        { CPUID_VENDOR_CYRIX,         L"Cyrix" },
        { CPUID_VENDOR_CENTAUR,       L"Centaur (IDT/VIA)" },
        { CPUID_VENDOR_NEXGEN,        L"NexGen" },
        { CPUID_VENDOR_UMC,           L"UMC" },
        { CPUID_VENDOR_SIS,           L"SiS" },
        { CPUID_VENDOR_NSC,           L"National Semiconductor (Geode)" },
        { CPUID_VENDOR_RISE,          L"Rise" },
        { CPUID_VENDOR_VORTEX,        L"DM&P (Vortex86)" },
        { CPUID_VENDOR_AO486,         L"ao486 (FPGA MiSTer)" },
        { CPUID_VENDOR_AO486_OLD,     L"ao486 (FPGA MiSTer)" },
        { CPUID_VENDOR_ZHAOXIN,       L"Zhaoxin" },
        { CPUID_VENDOR_HYGON,         L"Hygon" },
        { CPUID_VENDOR_ELBRUS,        L"MCST (Elbrus)" },
    };

    inline constexpr VendorEntry kHypervisorVendors[] =
    {
        { CPUID_VENDOR_QEMU,          L"QEMU (TCG)" },
        { CPUID_VENDOR_KVM,           L"KVM" },
        { CPUID_VENDOR_VMWARE,        L"VMware" },
        { CPUID_VENDOR_VIRTUALBOX,    L"VirtualBox" },
        { CPUID_VENDOR_XEN,           L"Xen" },
        { CPUID_VENDOR_HYPERV,        L"Microsoft Hyper-V" },
        { CPUID_VENDOR_PARALLELS,     L"Parallels" },
        { CPUID_VENDOR_PARALLELS_ALT, L"Parallels" },
        { CPUID_VENDOR_BHYVE,         L"bhyve" },
        { CPUID_VENDOR_QNX,           L"QNX Hypervisor" },
    };

    // Nome legível da string de fabricante, ou nullptr se ela não estiver na tabela.
    template <size_t N>
    const wchar_t* FindVendorName(const VendorEntry (&table)[N], std::string_view id)
    {
        for (const VendorEntry& entry : table)
        {
            if (id == entry.id)
                return entry.name;
        }
        return nullptr;
    }

    // ------------------------------------------------------------------ Bits de recurso
    // [OSDev "CPU Features"]: bits de ECX e EDX com EAX = 1 (CPUID_GETFEATURES).
    // A página avisa que fabricantes diferentes podem dar significados diferentes a alguns
    // bits e que CPUs antigas devolvem lixo em ECX. O catálogo completo, com descrições e a
    // separação Intel/AMD, está em CpuidFlags.cpp.
    enum : uint32_t
    {
        CPUID_FEAT_ECX_SSE3         = 1u << 0,
        CPUID_FEAT_ECX_PCLMUL       = 1u << 1,
        CPUID_FEAT_ECX_DTES64       = 1u << 2,
        CPUID_FEAT_ECX_MONITOR      = 1u << 3,
        CPUID_FEAT_ECX_DS_CPL       = 1u << 4,
        CPUID_FEAT_ECX_VMX          = 1u << 5,
        CPUID_FEAT_ECX_SMX          = 1u << 6,
        CPUID_FEAT_ECX_EST          = 1u << 7,
        CPUID_FEAT_ECX_TM2          = 1u << 8,
        CPUID_FEAT_ECX_SSSE3        = 1u << 9,
        CPUID_FEAT_ECX_CID          = 1u << 10,
        CPUID_FEAT_ECX_SDBG         = 1u << 11,
        CPUID_FEAT_ECX_FMA          = 1u << 12,
        CPUID_FEAT_ECX_CX16         = 1u << 13,
        CPUID_FEAT_ECX_XTPR         = 1u << 14,
        CPUID_FEAT_ECX_PDCM         = 1u << 15,
        CPUID_FEAT_ECX_PCID         = 1u << 17,
        CPUID_FEAT_ECX_DCA          = 1u << 18,
        CPUID_FEAT_ECX_SSE4_1       = 1u << 19,
        CPUID_FEAT_ECX_SSE4_2       = 1u << 20,
        CPUID_FEAT_ECX_X2APIC       = 1u << 21,
        CPUID_FEAT_ECX_MOVBE        = 1u << 22,
        CPUID_FEAT_ECX_POPCNT       = 1u << 23,
        CPUID_FEAT_ECX_TSC          = 1u << 24,
        CPUID_FEAT_ECX_AES          = 1u << 25,
        CPUID_FEAT_ECX_XSAVE        = 1u << 26,
        CPUID_FEAT_ECX_OSXSAVE      = 1u << 27,
        CPUID_FEAT_ECX_AVX          = 1u << 28,
        CPUID_FEAT_ECX_F16C         = 1u << 29,
        CPUID_FEAT_ECX_RDRAND       = 1u << 30,
        CPUID_FEAT_ECX_HYPERVISOR   = 1u << 31,

        CPUID_FEAT_EDX_FPU          = 1u << 0,
        CPUID_FEAT_EDX_VME          = 1u << 1,
        CPUID_FEAT_EDX_DE           = 1u << 2,
        CPUID_FEAT_EDX_PSE          = 1u << 3,
        CPUID_FEAT_EDX_TSC          = 1u << 4,
        CPUID_FEAT_EDX_MSR          = 1u << 5,
        CPUID_FEAT_EDX_PAE          = 1u << 6,
        CPUID_FEAT_EDX_MCE          = 1u << 7,
        CPUID_FEAT_EDX_CX8          = 1u << 8,
        CPUID_FEAT_EDX_APIC         = 1u << 9,
        CPUID_FEAT_EDX_SEP          = 1u << 11,
        CPUID_FEAT_EDX_MTRR         = 1u << 12,
        CPUID_FEAT_EDX_PGE          = 1u << 13,
        CPUID_FEAT_EDX_MCA          = 1u << 14,
        CPUID_FEAT_EDX_CMOV         = 1u << 15,
        CPUID_FEAT_EDX_PAT          = 1u << 16,
        CPUID_FEAT_EDX_PSE36        = 1u << 17,
        CPUID_FEAT_EDX_PSN          = 1u << 18,
        CPUID_FEAT_EDX_CLFLUSH      = 1u << 19,
        CPUID_FEAT_EDX_DS           = 1u << 21,
        CPUID_FEAT_EDX_ACPI         = 1u << 22,
        CPUID_FEAT_EDX_MMX          = 1u << 23,
        CPUID_FEAT_EDX_FXSR         = 1u << 24,
        CPUID_FEAT_EDX_SSE          = 1u << 25,
        CPUID_FEAT_EDX_SSE2         = 1u << 26,
        CPUID_FEAT_EDX_SS           = 1u << 27,
        CPUID_FEAT_EDX_HTT          = 1u << 28,
        CPUID_FEAT_EDX_TM           = 1u << 29,
        CPUID_FEAT_EDX_IA64         = 1u << 30,
        CPUID_FEAT_EDX_PBE          = 1u << 31,
    };

    // Não está na OSDev: ECX com EAX = 0x80000001, bit 2 = SVM (AMD-V) [APM3 E.4.2].
    constexpr uint32_t CPUID_FEAT_EXT_ECX_SVM = 1u << 2;
}
