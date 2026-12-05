#include "hwcore/CpuidFlags.h"
#include "Cpuid.h"

#include <algorithm>
#include <format>
#include <span>

// Catálogo dos bits de recurso do CPUID em processadores x86/x64 Intel e AMD.
//
// Cada item tem um comentário com a fonte, usando estas abreviações:
//   SDM1   Intel 64 and IA-32 Architectures Software Developer's Manual, Vol. 1,
//          doc. 253665-093US, capítulo 21 "CPUID"; "T21-10" = tabela 21-10.
//          (As tabelas de bits do CPUID saíram do Vol. 2 e foram para o Vol. 1, cap. 21.)
//   ISE    Intel Architecture Instruction Set Extensions and Future Features,
//          doc. 319433-062, tabela 1-3 (recursos ainda não incluídos no SDM).
//   APM3   AMD64 Architecture Programmer's Manual, Vol. 3, pub. 24594 rev. 3.36,
//          apêndice E "Obtaining Processor Information Via the CPUID Instruction";
//          "E.3.2" = seção E.3.2.
//   Linux  arch/x86/include/asm/cpufeatures.h do kernel Linux: bits antigos que os
//          manuais atuais marcam como reservados, ou que a AMD usa mas ainda não
//          documentou no APM 3.36 (ex.: AVX-512 no Zen 4).
//
// A execução do CPUID (cpuid_string, códigos CPUID_*) vem de Cpuid.h, adaptado da OSDev Wiki
// (https://wiki.osdev.org/CPUID). Os bits da folha 1 também estão lá, no enum CPUID_FEAT_*.
//
// Dentro de cada registrador os bits estão agrupados em: comuns (Intel e AMD),
// exclusivos Intel e exclusivos AMD.

namespace hw
{
    namespace
    {
        enum Reg { EAX = 0, EBX = 1, ECX = 2, EDX = 3 };   // posição no array where[] de cpuid_string (Cpuid.h)

        constexpr CpuidVendor Both = CpuidVendor::Both;
        constexpr CpuidVendor Intel = CpuidVendor::Intel;
        constexpr CpuidVendor Amd = CpuidVendor::Amd;

        struct FlagDef
        {
            CpuidVendor vendor;
            int bit;
            const wchar_t* name;
            const wchar_t* description;
            const wchar_t* chip = nullptr;
        };

        // ---------------------------------------------------------------- Leaf 1
        const FlagDef kLeaf1Edx[] =
        {
            // Comuns (Intel e AMD)
            { Both,   0, L"FPU",     L"Unidade de ponto flutuante x87 integrada ao processador." },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2
            { Both,   1, L"VME",     L"Extensões do modo virtual 8086 (rodar programas de 16 bits do DOS em modo protegido)." },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2
            { Both,   2, L"DE",      L"Debugging Extensions: breakpoints em portas de I/O e bit CR4.DE." },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2
            { Both,   3, L"PSE",     L"Page Size Extension: páginas de 4 MB em modo 32 bits, além das de 4 KB." },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2
            { Both,   4, L"TSC",     L"Time Stamp Counter: contador de ciclos lido com RDTSC (base de medição de tempo de alta resolução)." },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2
            { Both,   5, L"MSR",     L"Model Specific Registers: instruções RDMSR/WRMSR, só executáveis em ring 0 (kernel)." },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2
            { Both,   6, L"PAE",     L"Physical Address Extension: endereços físicos acima de 4 GB em modo 32 bits; base do bit NX e do x64." },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2
            { Both,   7, L"MCE",     L"Machine Check Exception: exceção #MC para erros de hardware." },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2
            { Both,   8, L"CX8",     L"Instrução CMPXCHG8B: compare-and-swap atômico de 64 bits (usado em locks)." },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2
            { Both,   9, L"APIC",    L"APIC local integrado: controlador de interrupções de cada núcleo." },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2
            { Both,  11, L"SEP",     L"SYSENTER/SYSEXIT: chamadas de sistema rápidas em modo 32 bits." },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2
            { Both,  12, L"MTRR",    L"Memory Type Range Registers: definem como cada faixa de memória física usa a cache." },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2
            { Both,  13, L"PGE",     L"Page Global Enable: páginas globais (do kernel) não são descartadas da TLB ao trocar CR3." },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2
            { Both,  14, L"MCA",     L"Machine Check Architecture: registradores que reportam erros de hardware (WHEA no Windows)." },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2
            { Both,  15, L"CMOV",    L"Instruções de movimentação condicional (CMOVcc), que evitam desvios." },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2
            { Both,  16, L"PAT",     L"Page Attribute Table: tipo de cache por página (ex.: write-combining para memória de vídeo)." },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2
            { Both,  17, L"PSE-36",  L"PSE de 36 bits: páginas de 4 MB acima de 4 GB de memória física." },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2
            { Both,  19, L"CLFSH",   L"Instrução CLFLUSH: remove uma linha específica de todas as caches." },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2
            { Both,  23, L"MMX",     L"MMX: primeira extensão SIMD do x86, com registradores de 64 bits para inteiros.", L"MMX" },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2
            { Both,  24, L"FXSR",    L"FXSAVE/FXRSTOR: salvar/restaurar o estado x87/SSE na troca de contexto." },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2
            { Both,  25, L"SSE",     L"SSE: registradores XMM de 128 bits e operações SIMD em float.", L"SSE" },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2
            { Both,  26, L"SSE2",    L"SSE2: SIMD em double e inteiros nos registradores XMM (obrigatório no x64).", L"SSE2" },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2
            { Both,  28, L"HTT",     L"O pacote pode ter mais de um processador lógico (multi-core e/ou Hyper-Threading)." },   // Intel: SDM1 T21-10 · AMD: APM3 E.3.2

            // Exclusivos Intel
            { Intel, 18, L"PSN",     L"Processor Serial Number (só no Pentium III, removido por questões de privacidade)." },   // Intel: SDM1 T21-10
            { Intel, 21, L"DS",      L"Debug Store: grava em memória o histórico de desvios e eventos de desempenho." },   // Intel: SDM1 T21-10
            { Intel, 22, L"ACPI",    L"Controle térmico e de clock por software via MSRs (ACPI)." },   // Intel: SDM1 T21-10
            { Intel, 27, L"SS",      L"Self Snoop: o processador gerencia a coerência das próprias caches." },   // Intel: SDM1 T21-10
            { Intel, 29, L"TM",      L"Thermal Monitor: reduz o clock automaticamente quando a CPU esquenta demais." },   // Intel: SDM1 T21-10
            { Intel, 30, L"IA64",    L"Processador IA-64 (Itanium) emulando x86. Obsoleto." },   // Linux (bit antigo do Itanium; hoje reservado no SDM)
            { Intel, 31, L"PBE",     L"Pending Break Enable: acorda a CPU parada (por throttling térmico) quando chega uma interrupção." },   // Intel: SDM1 T21-10
        };

        const FlagDef kLeaf1Ecx[] =
        {
            // Comuns (Intel e AMD)
            { Both,   0, L"SSE3",          L"SSE3: operações horizontais e conversões adicionais em XMM.", L"SSE3" },   // Intel: SDM1 T21-9 · AMD: APM3 E.3.2
            { Both,   1, L"PCLMULQDQ",     L"Multiplicação sem carry de 64 bits (acelera CRC e AES-GCM)." },   // Intel: SDM1 T21-9 · AMD: APM3 E.3.2
            { Both,   3, L"MONITOR",       L"MONITOR/MWAIT: o núcleo dorme até alguém escrever num endereço (usado no laço ocioso do kernel)." },   // Intel: SDM1 T21-9 · AMD: APM3 E.3.2
            { Both,   9, L"SSSE3",         L"Supplemental SSE3: embaralhamento de bytes (PSHUFB), valor absoluto, etc.", L"SSSE3" },   // Intel: SDM1 T21-9 · AMD: APM3 E.3.2
            { Both,  12, L"FMA",           L"FMA3: multiplicação e soma fundidas (a*b+c) com um único arredondamento.", L"FMA3" },   // Intel: SDM1 T21-9 · AMD: APM3 E.3.2
            { Both,  13, L"CX16",          L"CMPXCHG16B: compare-and-swap atômico de 128 bits (listas lock-free; exigido pelo Windows x64)." },   // Intel: SDM1 T21-9 · AMD: APM3 E.3.2
            { Both,  17, L"PCID",          L"Process-Context Identifiers: entradas da TLB marcadas por processo; reduz o custo da troca de contexto e do KPTI (Meltdown)." },   // Intel: SDM1 T21-9 · AMD: Zen 3+ (Linux; APM3 3.36 ainda não documenta)
            { Both,  19, L"SSE4_1",        L"SSE4.1: produto escalar, blend, arredondamento, min/max de inteiros.", L"SSE4.1" },   // Intel: SDM1 T21-9 · AMD: APM3 E.3.2
            { Both,  20, L"SSE4_2",        L"SSE4.2: CRC32 e comparação de strings (PCMPxSTRx).", L"SSE4.2" },   // Intel: SDM1 T21-9 · AMD: APM3 E.3.2
            { Both,  21, L"x2APIC",        L"x2APIC: APIC acessado via MSRs, com IDs de 32 bits (mais de 255 processadores)." },   // Intel: SDM1 T21-9 · AMD: APM3 E.3.2
            { Both,  22, L"MOVBE",         L"MOVBE: carrega/grava invertendo a ordem dos bytes (big-endian)." },   // Intel: SDM1 T21-9 · AMD: APM3 E.3.2
            { Both,  23, L"POPCNT",        L"POPCNT: conta quantos bits estão ligados em um número.", L"POPCNT" },   // Intel: SDM1 T21-9 · AMD: APM3 E.3.2
            { Both,  25, L"AES",           L"AES-NI: instruções que executam rodadas da criptografia AES em hardware.", L"AES" },   // Intel: SDM1 T21-9 · AMD: APM3 E.3.2
            { Both,  26, L"XSAVE",         L"XSAVE/XRSTOR: salvar/restaurar estados estendidos (AVX etc.) na troca de contexto." },   // Intel: SDM1 T21-9 · AMD: APM3 E.3.2
            { Both,  27, L"OSXSAVE",       L"O sistema operacional habilitou XSAVE (CR4.OSXSAVE). Sem isso, programas não podem usar AVX." },   // Intel: SDM1 T21-9 · AMD: APM3 E.3.2
            { Both,  28, L"AVX",           L"AVX: registradores YMM de 256 bits e instruções com 3 operandos.", L"AVX" },   // Intel: SDM1 T21-9 · AMD: APM3 E.3.2
            { Both,  29, L"F16C",          L"Conversão entre float de 16 bits (meia precisão) e 32 bits.", L"F16C" },   // Intel: SDM1 T21-9 · AMD: APM3 E.3.2
            { Both,  30, L"RDRAND",        L"RDRAND: números aleatórios gerados por hardware (fonte de entropia).", L"RDRAND" },   // Intel: SDM1 T21-9 · AMD: APM3 E.3.2
            { Both,  31, L"HYPERVISOR",    L"Este código está rodando dentro de uma máquina virtual / sob um hypervisor (ex.: Hyper-V, VBS)." },   // Intel: não usado (sempre 0) · AMD: APM3 E.3.2 (reservado ao hypervisor) · Linux

            // Exclusivos Intel
            { Intel,  2, L"DTES64",        L"Debug Store com endereços de 64 bits." },   // Intel: SDM1 T21-9
            { Intel,  4, L"DS-CPL",        L"Debug Store filtrado por nível de privilégio (CPL)." },   // Intel: SDM1 T21-9
            { Intel,  5, L"VMX",           L"Intel VT-x: virtualização por hardware (necessário para Hyper-V, VMware, WSL2).", L"VT-x" },   // Intel: SDM1 T21-9
            { Intel,  6, L"SMX",           L"Safer Mode Extensions: instrução GETSEC do Intel TXT (boot medido/confiável)." },   // Intel: SDM1 T21-9
            { Intel,  7, L"EST",           L"Enhanced SpeedStep: o SO pode mudar frequência e tensão (P-states)." },   // Intel: SDM1 T21-9
            { Intel,  8, L"TM2",           L"Thermal Monitor 2: reduz frequência e tensão quando a CPU esquenta." },   // Intel: SDM1 T21-9
            { Intel, 10, L"CNXT-ID",       L"L1 Context ID: a cache L1 pode operar em modo adaptativo ou compartilhado." },   // Intel: SDM1 T21-9
            { Intel, 11, L"SDBG",          L"Interface de depuração do silício (MSR IA32_DEBUG_INTERFACE)." },   // Intel: SDM1 T21-9
            { Intel, 14, L"xTPR",          L"Controle de atualização do xTPR (prioridade de tarefa enviada ao chipset)." },   // Intel: SDM1 T21-9
            { Intel, 15, L"PDCM",          L"MSR de capacidades de desempenho e depuração (IA32_PERF_CAPABILITIES)." },   // Intel: SDM1 T21-9
            { Intel, 18, L"DCA",           L"Direct Cache Access: dispositivos (ex.: placa de rede) escrevem direto na cache." },   // Intel: SDM1 T21-9
            { Intel, 24, L"TSC-Deadline",  L"O timer do APIC pode disparar quando o TSC atinge um valor (timer one-shot preciso)." },   // Intel: SDM1 T21-9
        };

        // ---------------------------------------------------------------- Leaf 6
        const FlagDef kLeaf6Eax[] =
        {
            // Comuns (Intel e AMD)
            { Both,   2, L"ARAT",             L"O timer do APIC continua contando mesmo em estados de sono profundos (C-states)." },   // Intel: SDM1 T21-16 · AMD: APM3 E.3.5

            // Exclusivos Intel
            { Intel,  0, L"DTS",              L"Digital Thermal Sensor: sensor de temperatura por núcleo (lido via MSR, exige driver)." },   // Intel: SDM1 T21-16
            { Intel,  1, L"TURBO",            L"Intel Turbo Boost: o núcleo pode passar do clock base quando há folga térmica." },   // Intel: SDM1 T21-16
            { Intel,  4, L"PLN",              L"Notificação de limite de energia (power limit)." },   // Intel: SDM1 T21-16
            { Intel,  5, L"ECMD",             L"Modulação de clock estendida (duty cycle mais fino no throttling)." },   // Intel: SDM1 T21-16
            { Intel,  6, L"PTM",              L"Gerenciamento térmico do pacote inteiro (não só por núcleo)." },   // Intel: SDM1 T21-16
            { Intel,  7, L"HWP",              L"Hardware P-states (Speed Shift): o próprio processador escolhe a frequência, sem esperar o SO." },   // Intel: SDM1 T21-16
            { Intel,  8, L"HWP_NOTIFY",       L"Interrupção quando as capacidades/limites do HWP mudam." },   // Intel: SDM1 T21-16
            { Intel,  9, L"HWP_ACT_WINDOW",   L"Janela de atividade do HWP (quanto tempo observar antes de mudar o clock)." },   // Intel: SDM1 T21-16
            { Intel, 10, L"HWP_EPP",          L"Energy Performance Preference: o SO informa se prefere desempenho ou economia (plano de energia)." },   // Intel: SDM1 T21-16
            { Intel, 11, L"HWP_PKG_REQ",      L"Pedidos de HWP para o pacote inteiro." },   // Intel: SDM1 T21-16
            { Intel, 13, L"HDC",              L"Hardware Duty Cycling: o hardware força pausas curtas para economizar energia." },   // Intel: SDM1 T21-16
            { Intel, 14, L"TURBO_MAX_3",      L"Turbo Boost Max 3.0: alguns núcleos \"favoritos\" sobem mais o clock." },   // Intel: SDM1 T21-16
            { Intel, 15, L"HWP_CAP_CHANGE",   L"Interrupção quando o desempenho máximo do HWP muda." },   // Intel: SDM1 T21-16
            { Intel, 16, L"HWP_PECI",         L"O controlador da placa (via PECI) pode sobrescrever os pedidos de HWP." },   // Intel: SDM1 T21-16
            { Intel, 17, L"HWP_FLEX",         L"HWP flexível." },   // Intel: SDM1 T21-16
            { Intel, 18, L"HWP_FAST",         L"Acesso rápido ao MSR IA32_HWP_REQUEST." },   // Intel: SDM1 T21-16
            { Intel, 19, L"HW_FEEDBACK",      L"Hardware Feedback Interface: a CPU informa ao SO a capacidade de cada núcleo." },   // Intel: SDM1 T21-16
            { Intel, 20, L"HWP_IGNORE_IDLE",  L"Pedidos de HWP de processadores lógicos ociosos são ignorados." },   // Intel: SDM1 T21-16
            { Intel, 23, L"THREAD_DIRECTOR",  L"Intel Thread Director: ajuda o escalonador do SO a escolher entre P-cores e E-cores." },   // Intel: SDM1 T21-16
            { Intel, 24, L"DPTI",             L"Interrupção térmica direcionada ao pacote (Directed Package Thermal Interrupt)." },   // Linux (X86_FEATURE_DPTI; ainda não está no SDM)
        };

        const FlagDef kLeaf6Ecx[] =
        {
            // Comuns (Intel e AMD)
            { Both,   0, L"APERFMPERF",  L"MSRs APERF/MPERF: permitem medir a frequência efetiva real de cada núcleo." },   // Intel: SDM1 T21-16 · AMD: APM3 E.3.5

            // Exclusivos Intel
            { Intel,  3, L"EPB",         L"Energy Performance Bias: dica de software entre desempenho e economia de energia." },   // Intel: SDM1 T21-16
        };

        // ---------------------------------------------------------------- Leaf 7, subleaf 0
        const FlagDef kLeaf7Ebx[] =
        {
            // Comuns (Intel e AMD)
            { Both,   0, L"FSGSBASE",         L"RDFSBASE/WRFSBASE etc.: ler/gravar a base dos segmentos FS/GS em ring 3 (usados por TLS)." },   // Intel: SDM1 T21-19 · AMD: APM3 E.3.6
            { Both,   3, L"BMI1",             L"Bit Manipulation 1: ANDN, BEXTR, BLSI, BLSR, TZCNT...", L"BMI1" },   // Intel: SDM1 T21-19 · AMD: APM3 E.3.6
            { Both,   5, L"AVX2",             L"AVX2: operações de inteiros em 256 bits, gather, permutações.", L"AVX2" },   // Intel: SDM1 T21-19 · AMD: APM3 E.3.6
            { Both,   7, L"SMEP",             L"Supervisor Mode Execution Prevention: o kernel não pode executar código de páginas de usuário." },   // Intel: SDM1 T21-19 · AMD: APM3 E.3.6
            { Both,   8, L"BMI2",             L"Bit Manipulation 2: BZHI, MULX, PDEP, PEXT, RORX, SARX...", L"BMI2" },   // Intel: SDM1 T21-19 · AMD: APM3 E.3.6
            { Both,   9, L"ERMS",             L"Enhanced REP MOVSB/STOSB: memcpy/memset com REP MOVSB ficam rápidos." },   // Intel: SDM1 T21-19 · AMD: Zen 3+ (Linux; APM3 3.36 ainda não documenta)
            { Both,  10, L"INVPCID",          L"INVPCID: invalida entradas da TLB de um PCID específico." },   // Intel: SDM1 T21-19 · AMD: APM3 E.3.6
            { Both,  12, L"RDT-M",            L"Resource Director Monitoring: mede uso de cache L3/banda por processo." },   // Intel: SDM1 T21-19 · AMD: APM3 E.3.6
            { Both,  15, L"RDT-A",            L"Resource Director Allocation: reservar fatias da cache L3 para certos processos." },   // Intel: SDM1 T21-19 · AMD: APM3 E.3.6
            { Both,  16, L"AVX512F",          L"AVX-512 Foundation: registradores ZMM de 512 bits e máscaras (k0–k7).", L"AVX-512F" },   // Intel: SDM1 T21-19 · AMD: Zen 4+ (Linux; APM3 3.36 ainda não documenta)
            { Both,  17, L"AVX512DQ",         L"AVX-512: operações com doubleword e quadword." },   // Intel: SDM1 T21-19 · AMD: Zen 4+ (Linux; APM3 3.36 ainda não documenta)
            { Both,  18, L"RDSEED",           L"RDSEED: semente aleatória de entropia pura, para inicializar geradores." },   // Intel: SDM1 T21-19 · AMD: APM3 E.3.6
            { Both,  19, L"ADX",              L"ADCX/ADOX: somas com carry em duas cadeias paralelas (criptografia com números grandes)." },   // Intel: SDM1 T21-19 · AMD: APM3 E.3.6
            { Both,  20, L"SMAP",             L"Supervisor Mode Access Prevention: o kernel não pode ler/gravar memória de usuário sem pedir (STAC/CLAC)." },   // Intel: SDM1 T21-19 · AMD: APM3 E.3.6
            { Both,  21, L"AVX512_IFMA",      L"AVX-512: multiplicação e soma de inteiros de 52 bits." },   // Intel: SDM1 T21-19 · AMD: Zen 4+ (Linux; APM3 3.36 ainda não documenta)
            { Both,  23, L"CLFLUSHOPT",       L"CLFLUSHOPT: versão otimizada do CLFLUSH." },   // Intel: SDM1 T21-19 · AMD: APM3 E.3.6
            { Both,  24, L"CLWB",             L"CLWB: grava uma linha da cache na memória sem invalidá-la (memória persistente)." },   // Intel: SDM1 T21-19 · AMD: APM3 E.3.6
            { Both,  28, L"AVX512CD",         L"AVX-512 Conflict Detection: detecta índices repetidos para vetorizar laços." },   // Intel: SDM1 T21-19 · AMD: Zen 4+ (Linux; APM3 3.36 ainda não documenta)
            { Both,  29, L"SHA",              L"SHA-NI: rodadas dos hashes SHA-1 e SHA-256 em hardware.", L"SHA" },   // Intel: SDM1 T21-19 · AMD: APM3 E.3.6
            { Both,  30, L"AVX512BW",         L"AVX-512: operações com byte e word." },   // Intel: SDM1 T21-19 · AMD: Zen 4+ (Linux; APM3 3.36 ainda não documenta)
            { Both,  31, L"AVX512VL",         L"AVX-512 Vector Length: instruções AVX-512 também em 128 e 256 bits." },   // Intel: SDM1 T21-19 · AMD: Zen 4+ (Linux; APM3 3.36 ainda não documenta)

            // Exclusivos Intel
            { Intel,  1, L"TSC_ADJUST",       L"MSR IA32_TSC_ADJUST: ajustar o TSC sem perder a sincronia entre núcleos." },   // Intel: SDM1 T21-19
            { Intel,  2, L"SGX",              L"Software Guard Extensions: enclaves de memória protegidos até do kernel." },   // Intel: SDM1 T21-19
            { Intel,  4, L"HLE",              L"Hardware Lock Elision (TSX): executa seções críticas sem pegar o lock de fato." },   // Intel: SDM1 T21-19
            { Intel,  6, L"FDP_EXCPTN_ONLY",  L"O ponteiro de dados da FPU só é atualizado em exceções x87." },   // Intel: SDM1 T21-19
            { Intel, 11, L"RTM",              L"Restricted Transactional Memory (TSX): XBEGIN/XEND para memória transacional." },   // Intel: SDM1 T21-19
            { Intel, 13, L"FPU_CSDS_DEPR",    L"Os campos CS e DS da FPU x87 foram removidos (sempre zero)." },   // Intel: SDM1 T21-19
            { Intel, 14, L"MPX",              L"Memory Protection Extensions: checagem de limites de ponteiros. Descontinuado." },   // Intel: SDM1 T21-19
            { Intel, 25, L"INTEL_PT",         L"Intel Processor Trace: rastreia em hardware o fluxo de execução do programa." },   // Intel: SDM1 T21-19
            { Intel, 26, L"AVX512PF",         L"AVX-512 Prefetch (só Xeon Phi)." },   // Intel: SDM1 T21-19
            { Intel, 27, L"AVX512ER",         L"AVX-512 Exponencial e Recíproco (só Xeon Phi)." },   // Intel: SDM1 T21-19
        };

        const FlagDef kLeaf7Ecx[] =
        {
            // Comuns (Intel e AMD)
            { Both,   1, L"AVX512_VBMI",       L"AVX-512: permutação de bytes (VPERMB)." },   // Intel: SDM1 T21-20 · AMD: Zen 4+ (Linux; APM3 3.36 ainda não documenta)
            { Both,   2, L"UMIP",              L"User-Mode Instruction Prevention: bloqueia SGDT, SIDT, SLDT, SMSW e STR em ring 3." },   // Intel: SDM1 T21-20 · AMD: APM3 E.3.6
            { Both,   3, L"PKU",               L"Protection Keys: 16 chaves que alteram permissões de páginas sem mexer na tabela de páginas." },   // Intel: SDM1 T21-20 · AMD: APM3 E.3.6
            { Both,   4, L"OSPKE",             L"O sistema operacional habilitou as Protection Keys (CR4.PKE)." },   // Intel: SDM1 T21-20 · AMD: APM3 E.3.6
            { Both,   6, L"AVX512_VBMI2",      L"AVX-512: compressão/expansão de bytes e deslocamentos concatenados." },   // Intel: SDM1 T21-20 · AMD: Zen 4+ (Linux; APM3 3.36 ainda não documenta)
            { Both,   7, L"CET_SS",            L"CET Shadow Stack: pilha paralela protegida que bloqueia ataques ROP (sobrescrita de retorno)." },   // Intel: SDM1 T21-20 · AMD: APM3 E.3.6
            { Both,   8, L"GFNI",              L"Galois Field: aritmética em GF(2^8) (criptografia, códigos de correção)." },   // Intel: SDM1 T21-20 · AMD: Zen 4+ (Linux; APM3 3.36 ainda não documenta)
            { Both,   9, L"VAES",              L"AES vetorial em 256/512 bits." },   // Intel: SDM1 T21-20 · AMD: APM3 E.3.6
            { Both,  10, L"VPCLMULQDQ",        L"Multiplicação sem carry vetorial em 256/512 bits." },   // Intel: SDM1 T21-20 · AMD: APM3 E.3.6
            { Both,  11, L"AVX512_VNNI",       L"AVX-512 Vector Neural Network: produto escalar de inteiros (inferência de IA)." },   // Intel: SDM1 T21-20 · AMD: Zen 4+ (Linux; APM3 3.36 ainda não documenta)
            { Both,  12, L"AVX512_BITALG",     L"AVX-512: contagem de bits por byte/word." },   // Intel: SDM1 T21-20 · AMD: Zen 4+ (Linux; APM3 3.36 ainda não documenta)
            { Both,  14, L"AVX512_VPOPCNTDQ",  L"AVX-512: POPCNT vetorial em dword/qword." },   // Intel: SDM1 T21-20 · AMD: Zen 4+ (Linux; APM3 3.36 ainda não documenta)
            { Both,  16, L"LA57",              L"Paginação de 5 níveis: endereços virtuais de 57 bits (128 PB)." },   // Intel: SDM1 T21-20 · AMD: APM3 E.3.6
            { Both,  22, L"RDPID",             L"RDPID: lê o ID do processador lógico atual rapidamente." },   // Intel: SDM1 T21-20 · AMD: APM3 E.3.6
            { Both,  24, L"BUS_LOCK_DETECT",   L"Gera exceção quando um programa trava o barramento (lock em dado desalinhado)." },   // Intel: SDM1 T21-20 · AMD: APM3 E.3.6
            { Both,  27, L"MOVDIRI",           L"MOVDIRI: escrita direta de 32/64 bits que não passa pela cache." },   // Intel: SDM1 T21-20 · AMD: Zen 5+ (Linux; APM3 3.36 ainda não documenta)
            { Both,  28, L"MOVDIR64B",         L"MOVDIR64B: escrita direta e atômica de 64 bytes (comandos para dispositivos)." },   // Intel: SDM1 T21-20 · AMD: Zen 5+ (Linux; APM3 3.36 ainda não documenta)

            // Exclusivos Intel
            { Intel,  0, L"PREFETCHWT1",       L"PREFETCHWT1: prefetch com intenção de escrita (só Xeon Phi)." },   // Intel: SDM1 T21-20
            { Intel,  5, L"WAITPKG",           L"UMONITOR/UMWAIT/TPAUSE: espera eficiente em modo usuário." },   // Intel: SDM1 T21-20
            { Intel, 13, L"TME",               L"Total Memory Encryption: toda a RAM é criptografada pelo controlador de memória." },   // Intel: SDM1 T21-20
            { Intel, 23, L"KL",                L"Key Locker: chaves AES guardadas em hardware, invisíveis ao software." },   // Intel: SDM1 T21-20
            { Intel, 25, L"CLDEMOTE",          L"CLDEMOTE: dica para mover uma linha da cache para um nível mais distante." },   // Intel: SDM1 T21-20
            { Intel, 29, L"ENQCMD",            L"ENQCMD: envia comandos para filas de trabalho compartilhadas de dispositivos." },   // Intel: SDM1 T21-20
            { Intel, 30, L"SGX_LC",            L"SGX Launch Configuration: o SO escolhe quais enclaves podem rodar." },   // Intel: SDM1 T21-20
            { Intel, 31, L"PKS",               L"Protection Keys para páginas do kernel (supervisor)." },   // Intel: SDM1 T21-20
        };

        const FlagDef kLeaf7Edx[] =
        {
            // Comuns (Intel e AMD)
            { Both,   4, L"FSRM",                 L"Fast Short REP MOV: REP MOVSB rápido também para cópias curtas." },   // Intel: SDM1 T21-21 · AMD: Zen 3+ (Linux; APM3 3.36 ainda não documenta)
            { Both,   8, L"AVX512_VP2INTERSECT",  L"AVX-512: interseção de dois vetores em máscaras." },   // Intel: SDM1 T21-21 · AMD: Zen 5+ (Linux; APM3 3.36 ainda não documenta)

            // Exclusivos Intel
            { Intel,  2, L"AVX512_4VNNIW",        L"AVX-512: redes neurais com 4 iterações (só Xeon Phi)." },   // Intel: SDM1 T21-21
            { Intel,  3, L"AVX512_4FMAPS",        L"AVX-512: FMA com 4 iterações (só Xeon Phi)." },   // Intel: SDM1 T21-21
            { Intel,  5, L"UINTR",                L"User Interrupts: interrupções entre processos sem passar pelo kernel." },   // Intel: SDM1 T21-21
            { Intel,  9, L"SRBDS_CTRL",           L"Controle da mitigação SRBDS (vazamento de dados do RDRAND entre núcleos)." },   // Intel: SDM1 T21-21
            { Intel, 10, L"MD_CLEAR",             L"VERW limpa buffers internos: mitigação das falhas MDS (ZombieLoad, RIDL)." },   // Intel: SDM1 T21-21
            { Intel, 11, L"RTM_ALWAYS_ABORT",     L"Transações RTM sempre abortam (TSX desativado por microcódigo)." },   // Intel: SDM1 T21-21
            { Intel, 13, L"TSX_FORCE_ABORT",      L"MSR TSX_FORCE_ABORT disponível (desativar TSX)." },   // Intel: SDM1 T21-21
            { Intel, 14, L"SERIALIZE",            L"SERIALIZE: força o término de todas as instruções anteriores." },   // Intel: SDM1 T21-21
            { Intel, 15, L"HYBRID",               L"Arquitetura híbrida: o processador tem núcleos de tipos diferentes (P-cores e E-cores)." },   // Intel: SDM1 T21-21
            { Intel, 16, L"TSXLDTRK",             L"Suspender o rastreamento de leituras dentro de transações TSX." },   // Intel: SDM1 T21-21
            { Intel, 18, L"PCONFIG",              L"PCONFIG: configura chaves da criptografia de memória (MKTME)." },   // Intel: SDM1 T21-21
            { Intel, 19, L"ARCH_LBR",             L"Last Branch Records arquiteturais: histórico dos últimos desvios tomados." },   // Intel: SDM1 T21-21
            { Intel, 20, L"CET_IBT",              L"CET Indirect Branch Tracking: desvios indiretos só podem cair em ENDBR (bloqueia JOP)." },   // Intel: SDM1 T21-21
            { Intel, 22, L"AMX_BF16",             L"AMX: multiplicação de matrizes em bfloat16 (IA)." },   // Intel: SDM1 T21-21
            { Intel, 23, L"AVX512_FP16",          L"AVX-512 com float de 16 bits." },   // Intel: SDM1 T21-21
            { Intel, 24, L"AMX_TILE",             L"Advanced Matrix Extensions: registradores de matriz (tiles)." },   // Intel: SDM1 T21-21
            { Intel, 25, L"AMX_INT8",             L"AMX: multiplicação de matrizes em int8 (IA)." },   // Intel: SDM1 T21-21
            { Intel, 26, L"IBRS_IBPB",            L"IBRS/IBPB: controle de especulação de desvios indiretos (mitigação Spectre v2)." },   // Intel: SDM1 T21-21
            { Intel, 27, L"STIBP",                L"STIBP: impede que um hyper-thread influencie a previsão de desvios do outro." },   // Intel: SDM1 T21-21
            { Intel, 28, L"L1D_FLUSH",            L"Comando para esvaziar a cache L1 de dados (mitigação L1TF/Foreshadow)." },   // Intel: SDM1 T21-21
            { Intel, 29, L"ARCH_CAPABILITIES",    L"MSR IA32_ARCH_CAPABILITIES: lista de quais falhas de especulação a CPU NÃO tem." },   // Intel: SDM1 T21-21
            { Intel, 30, L"CORE_CAPABILITIES",    L"MSR IA32_CORE_CAPABILITIES disponível." },   // Intel: SDM1 T21-21
            { Intel, 31, L"SSBD",                 L"Speculative Store Bypass Disable: mitigação Spectre v4." },   // Intel: SDM1 T21-21
        };

        // ---------------------------------------------------------------- Leaf 7, subleaf 1
        const FlagDef kLeaf7s1Eax[] =
        {
            // Comuns (Intel e AMD)
            { Both,   4, L"AVX_VNNI",          L"VNNI (produto escalar para IA) em 128/256 bits, sem precisar de AVX-512." },   // Intel: SDM1 T21-22 · AMD: Zen 5+ (Linux; APM3 3.36 ainda não documenta)
            { Both,   5, L"AVX512_BF16",       L"AVX-512 com bfloat16 (IA)." },   // Intel: SDM1 T21-22 · AMD: Zen 4+ (Linux; APM3 3.36 ainda não documenta)

            // Exclusivos Intel
            { Intel,  0, L"SHA512",            L"Instruções para o hash SHA-512." },   // Intel: SDM1 T21-22
            { Intel,  1, L"SM3",               L"Instruções para o hash chinês SM3." },   // Intel: SDM1 T21-22
            { Intel,  2, L"SM4",               L"Instruções para a cifra chinesa SM4." },   // Intel: SDM1 T21-22
            { Intel,  3, L"RAO_INT",           L"Operações atômicas remotas em inteiros (executadas perto da memória)." },   // ISE T1-3
            { Intel,  6, L"LASS",              L"Linear Address Space Separation: separa endereços de usuário e kernel em hardware." },   // Intel: SDM1 T21-22
            { Intel,  7, L"CMPCCXADD",         L"Compara e soma atomicamente se uma condição for verdadeira." },   // Intel: SDM1 T21-22
            { Intel,  8, L"ARCH_PERFMON_EXT",  L"Leaf 23h de monitoramento de desempenho estendido." },   // Intel: SDM1 T21-22
            { Intel, 10, L"FZLRM",             L"REP MOVSB de tamanho zero é rápido." },   // Intel: SDM1 T21-22
            { Intel, 11, L"FSRS",              L"REP STOSB curto é rápido." },   // Intel: SDM1 T21-22
            { Intel, 12, L"FSRC",              L"REP CMPSB/SCASB curtos são rápidos." },   // Intel: SDM1 T21-22
            { Intel, 17, L"FRED",              L"Flexible Return and Event Delivery: novo mecanismo de entrada/saída do kernel (substitui IDT/SYSCALL)." },   // Intel: SDM1 T21-22
            { Intel, 18, L"LKGS",              L"LKGS: carrega a base do GS do kernel (usado junto com FRED)." },   // Intel: SDM1 T21-22
            { Intel, 19, L"WRMSRNS",           L"WRMSR sem serialização (mais rápido)." },   // Intel: SDM1 T21-22
            { Intel, 21, L"AMX_FP16",          L"AMX com float de 16 bits." },   // Intel: SDM1 T21-22
            { Intel, 22, L"HRESET",            L"HRESET: limpa o histórico usado pelo Thread Director." },   // Intel: SDM1 T21-22
            { Intel, 23, L"AVX_IFMA",          L"Multiplicação e soma de inteiros de 52 bits em 256 bits." },   // Intel: SDM1 T21-22
            { Intel, 26, L"LAM",               L"Linear Address Masking: bits altos dos ponteiros podem guardar metadados (tags)." },   // Intel: SDM1 T21-22
            { Intel, 27, L"MSRLIST",           L"Ler/gravar vários MSRs com uma instrução." },   // Intel: SDM1 T21-22
        };

        const FlagDef kLeaf7s1Edx[] =
        {
            // Exclusivos Intel
            { Intel,  4, L"AVX_VNNI_INT8",   L"VNNI com int8 em 256 bits." },   // Intel: SDM1 T21-25
            { Intel,  5, L"AVX_NE_CONVERT",  L"Conversões entre FP16/BF16 e FP32." },   // Intel: SDM1 T21-25
            { Intel,  8, L"AMX_COMPLEX",     L"AMX com números complexos." },   // Intel: SDM1 T21-25
            { Intel, 10, L"AVX_VNNI_INT16",  L"VNNI com int16 em 256 bits." },   // Intel: SDM1 T21-25
            { Intel, 14, L"PREFETCHI",       L"Prefetch de código para a cache de instruções." },   // Intel: SDM1 T21-25
            { Intel, 18, L"CET_SSS",         L"Shadow stack do kernel pode ser usada com segurança." },   // Intel: SDM1 T21-25
            { Intel, 19, L"AVX10",           L"AVX10: nova versão convergente do AVX-512 (detalhes no leaf 24h)." },   // Intel: SDM1 T21-25
        };

        // ---------------------------------------------------------------- Leaf 0Dh, subleaf 1
        const FlagDef kLeafDs1Eax[] =
        {
            // Comuns (Intel e AMD)
            { Both,   0, L"XSAVEOPT",  L"XSAVEOPT: só grava as partes do estado que mudaram." },   // Intel: SDM1 T21-35 · AMD: APM3 E.3.10
            { Both,   1, L"XSAVEC",    L"XSAVEC: formato compactado (economiza memória por thread)." },   // Intel: SDM1 T21-35 · AMD: APM3 E.3.10
            { Both,   2, L"XGETBV_1",  L"XGETBV com ECX=1: informa quais estados estão em uso." },   // Intel: SDM1 T21-35 · AMD: APM3 E.3.10
            { Both,   3, L"XSAVES",    L"XSAVES/XRSTORS: versão de kernel, que também salva estados de supervisor." },   // Intel: SDM1 T21-35 · AMD: APM3 E.3.10

            // Exclusivos Intel
            { Intel,  4, L"XFD",       L"Extended Feature Disable: o kernel só aloca o estado AMX quando a thread usa." },   // Intel: SDM1 T21-35
        };

        // ---------------------------------------------------------------- Leafs estendidos
        const FlagDef kExt1Edx[] =
        {
            // Comuns (Intel e AMD)
            { Both,  11, L"SYSCALL",   L"SYSCALL/SYSRET: é por esta instrução que o Windows x64 entra no kernel em cada chamada de sistema." },   // Intel: SDM1 T21-90 · AMD: APM3 E.4.2
            { Both,  20, L"NX",        L"No-eXecute (XD na Intel): páginas marcadas como não executáveis. É a base do DEP no Windows." },   // Intel: SDM1 T21-90 · AMD: APM3 E.4.2
            { Both,  26, L"PAGE1GB",   L"Páginas de 1 GB (huge pages)." },   // Intel: SDM1 T21-90 · AMD: APM3 E.4.2
            { Both,  27, L"RDTSCP",    L"RDTSCP: lê o TSC e o ID do processador de forma atômica." },   // Intel: SDM1 T21-90 · AMD: APM3 E.4.2
            { Both,  29, L"LM",        L"Long Mode: o processador é x86-64 (AMD64 / Intel 64).", L"x86-64" },   // Intel: SDM1 T21-90 · AMD: APM3 E.4.2

            // Exclusivos AMD
            { Amd,   19, L"MP",        L"Capaz de multiprocessamento (AMD antigos)." },   // Linux (Athlon MP; hoje reservado no APM)
            { Amd,   22, L"MMXEXT",    L"Extensões MMX da AMD." },   // AMD: APM3 E.4.2
            { Amd,   25, L"FFXSR",     L"FXSAVE/FXRSTOR rápidos (AMD)." },   // AMD: APM3 E.4.2
            { Amd,   30, L"3DNOWEXT",  L"Extensões 3DNow! (AMD, obsoleto)." },   // AMD: APM3 E.4.2
            { Amd,   31, L"3DNOW",     L"3DNow!: SIMD de float da AMD (obsoleto)." },   // AMD: APM3 E.4.2
        };

        const FlagDef kExt1Ecx[] =
        {
            // Comuns (Intel e AMD)
            { Both,   0, L"LAHF_LM",        L"LAHF/SAHF funcionam em modo 64 bits." },   // Intel: SDM1 T21-90 · AMD: APM3 E.4.2
            { Both,   5, L"ABM",            L"Advanced Bit Manipulation: LZCNT (conta zeros à esquerda)." },   // Intel: SDM1 T21-90 · AMD: APM3 E.4.2
            { Both,   8, L"3DNOWPREFETCH",  L"PREFETCH/PREFETCHW: prefetch com intenção de escrita." },   // Intel: SDM1 T21-90 · AMD: APM3 E.4.2

            // Exclusivos AMD
            { Amd,    1, L"CMP_LEGACY",     L"Indicação legada de multi-core (AMD)." },   // AMD: APM3 E.4.2
            { Amd,    2, L"SVM",            L"AMD-V (Secure Virtual Machine): virtualização por hardware da AMD.", L"AMD-V" },   // AMD: APM3 E.4.2
            { Amd,    3, L"EXTAPIC",        L"Espaço de registradores do APIC estendido." },   // AMD: APM3 E.4.2
            { Amd,    4, L"CR8_LEGACY",     L"Acesso ao CR8 (prioridade de tarefa) em modo 32 bits." },   // AMD: APM3 E.4.2
            { Amd,    6, L"SSE4A",          L"SSE4a: EXTRQ/INSERTQ e gravações sem cache (só AMD).", L"SSE4A" },   // AMD: APM3 E.4.2
            { Amd,    7, L"MISALIGNSSE",    L"Acesso desalinhado permitido em instruções SSE." },   // AMD: APM3 E.4.2
            { Amd,    9, L"OSVW",           L"OS Visible Workaround: o SO é informado de erratas do processador." },   // AMD: APM3 E.4.2
            { Amd,   10, L"IBS",            L"Instruction Based Sampling: perfil de desempenho por instrução (AMD)." },   // AMD: APM3 E.4.2
            { Amd,   11, L"XOP",            L"XOP: instruções SIMD estendidas da AMD (família Bulldozer)." },   // AMD: APM3 E.4.2
            { Amd,   12, L"SKINIT",         L"SKINIT/STGI: inicialização segura (AMD)." },   // AMD: APM3 E.4.2
            { Amd,   13, L"WDT",            L"Watchdog timer do processador." },   // AMD: APM3 E.4.2
            { Amd,   15, L"LWP",            L"Lightweight Profiling (AMD)." },   // AMD: APM3 E.4.2
            { Amd,   16, L"FMA4",           L"FMA de 4 operandos (só AMD Bulldozer)." },   // AMD: APM3 E.4.2
            { Amd,   17, L"TCE",            L"Translation Cache Extension (AMD)." },   // AMD: APM3 E.4.2
            { Amd,   19, L"NODEID_MSR",     L"MSR com o ID do nó NUMA." },   // Linux (família 10h; hoje reservado no APM)
            { Amd,   21, L"TBM",            L"Trailing Bit Manipulation (AMD)." },   // AMD: APM3 E.4.2
            { Amd,   22, L"TOPOEXT",        L"Extensões de topologia (leafs 8000001Dh/1Eh)." },   // AMD: APM3 E.4.2
            { Amd,   23, L"PERFCTR_CORE",   L"Contadores de desempenho estendidos do núcleo." },   // AMD: APM3 E.4.2
            { Amd,   24, L"PERFCTR_NB",     L"Contadores de desempenho do Northbridge / Data Fabric." },   // AMD: APM3 E.4.2
            { Amd,   26, L"DBX",            L"Extensão de breakpoints de dados." },   // AMD: APM3 E.4.2
            { Amd,   27, L"PERFTSC",        L"TSC de desempenho." },   // AMD: APM3 E.4.2
            { Amd,   28, L"PERFCTR_LLC",    L"Contadores de desempenho da cache L3/L2I." },   // AMD: APM3 E.4.2
            { Amd,   29, L"MONITORX",       L"MONITORX/MWAITX: espera com timeout (AMD)." },   // AMD: APM3 E.4.2
            { Amd,   30, L"ADDR_MASK_EXT",  L"Extensão de máscara de endereço para breakpoints." },   // AMD: APM3 E.4.2
        };

        const FlagDef kExt7Edx[] =
        {
            // Comuns (Intel e AMD)
            { Both,   8, L"INVARIANT_TSC",      L"TSC invariante: conta na mesma taxa em qualquer clock ou C-state; o Windows pode usá-lo como relógio (QueryPerformanceCounter)." },   // Intel: SDM1 T21-97 · AMD: APM3 E.4.6

            // Exclusivos AMD
            { Amd,    0, L"TS",                 L"Sensor de temperatura." },   // AMD: APM3 E.4.6
            { Amd,    1, L"FID",                L"Controle de frequência (Frequency ID)." },   // AMD: APM3 E.4.6
            { Amd,    2, L"VID",                L"Controle de tensão (Voltage ID)." },   // AMD: APM3 E.4.6
            { Amd,    3, L"TTP",                L"THERMTRIP: desliga a CPU em temperatura crítica." },   // AMD: APM3 E.4.6
            { Amd,    4, L"TM",                 L"Controle térmico por hardware (HTC)." },   // AMD: APM3 E.4.6
            { Amd,    6, L"100MHZSTEPS",        L"Multiplicador em passos de 100 MHz." },   // AMD: APM3 E.4.6
            { Amd,    7, L"HWPSTATE",           L"P-states controlados por hardware (AMD)." },   // AMD: APM3 E.4.6
            { Amd,    9, L"CPB",                L"Core Performance Boost (o \"Turbo\" da AMD)." },   // AMD: APM3 E.4.6
            { Amd,   10, L"EFFFREQRO",          L"Interface somente leitura de frequência efetiva (APERF/MPERF)." },   // AMD: APM3 E.4.6
            { Amd,   11, L"PROC_FEEDBACK",      L"Interface de feedback do processador." },   // AMD: APM3 E.4.6
            { Amd,   12, L"PROC_POWER_REPORT",  L"Relatório de consumo de energia do processador." },   // AMD: APM3 E.4.6
        };

        const FlagDef kExt8Ebx[] =
        {
            // Comuns (Intel e AMD)
            { Both,   9, L"WBNOINVD",         L"WBNOINVD: grava toda a cache na memória sem invalidá-la." },   // Intel: SDM1 T21-98 · AMD: APM3 E.4.7

            // Exclusivos AMD
            { Amd,    0, L"CLZERO",           L"CLZERO: zera uma linha inteira da cache (AMD)." },   // AMD: APM3 E.4.7
            { Amd,    1, L"IRPERF",           L"MSR que conta instruções aposentadas (executadas)." },   // AMD: APM3 E.4.7
            { Amd,    2, L"XSAVEERPTR",       L"XSAVE sempre salva os ponteiros de erro da FPU." },   // AMD: APM3 E.4.7
            { Amd,    3, L"INVLPGB",          L"INVLPGB: invalida a TLB de todos os núcleos de uma vez, sem IPI." },   // AMD: APM3 E.4.7
            { Amd,    4, L"RDPRU",            L"RDPRU: lê registradores de desempenho em modo usuário." },   // AMD: APM3 E.4.7
            { Amd,    6, L"MBE",              L"Controle de banda de memória por processo." },   // AMD: APM3 E.4.7
            { Amd,    8, L"MCOMMIT",          L"MCOMMIT: garante que gravações chegaram à memória." },   // AMD: APM3 E.4.7
            { Amd,   12, L"IBPB",             L"Indirect Branch Prediction Barrier: limpa o preditor de desvios (Spectre v2)." },   // AMD: APM3 E.4.7
            { Amd,   13, L"INT_WBINVD",       L"WBINVD pode ser interrompido." },   // AMD: APM3 E.4.7
            { Amd,   14, L"IBRS",             L"Indirect Branch Restricted Speculation (Spectre v2)." },   // AMD: APM3 E.4.7
            { Amd,   15, L"STIBP",            L"Single Thread Indirect Branch Predictors (Spectre v2 entre hyper-threads)." },   // AMD: APM3 E.4.7
            { Amd,   16, L"IBRS_ALWAYS_ON",   L"IBRS pode ficar sempre ligado sem custo extra." },   // AMD: APM3 E.4.7
            { Amd,   17, L"STIBP_ALWAYS_ON",  L"STIBP pode ficar sempre ligado sem custo extra." },   // AMD: APM3 E.4.7
            { Amd,   18, L"IBRS_PREFERRED",   L"IBRS é preferível a outras mitigações." },   // AMD: APM3 E.4.7
            { Amd,   19, L"IBRS_SAME_MODE",   L"IBRS protege também dentro do mesmo nível de privilégio." },   // AMD: APM3 E.4.7
            { Amd,   20, L"NO_EFER_LMSLE",    L"Long Mode Segment Limit Enable não é suportado." },   // AMD: APM3 E.4.7
            { Amd,   24, L"SSBD",             L"Speculative Store Bypass Disable (Spectre v4)." },   // AMD: APM3 E.4.7
            { Amd,   25, L"VIRT_SSBD",        L"SSBD controlado por MSR virtualizado." },   // AMD: APM3 E.4.7
            { Amd,   26, L"SSB_NO",           L"Não é vulnerável a Speculative Store Bypass." },   // AMD: APM3 E.4.7
            { Amd,   27, L"CPPC",             L"Collaborative Processor Performance Control (frequência via ACPI)." },   // AMD: APM3 E.4.7
            { Amd,   28, L"PSFD",             L"Desativar Predictive Store Forwarding." },   // AMD: APM3 E.4.7
            { Amd,   29, L"BTC_NO",           L"Não é vulnerável a Branch Type Confusion (Retbleed)." },   // AMD: APM3 E.4.7
            { Amd,   30, L"IBPB_RET",         L"IBPB também limpa a pilha de previsão de retornos." },   // AMD: APM3 E.4.7
        };

        const FlagDef kExt1fEax[] =
        {
            // Exclusivos AMD
            { Amd,    0, L"SME",         L"Secure Memory Encryption: criptografia da RAM pelo controlador de memória (AMD)." },   // AMD: APM3 E.4.17
            { Amd,    1, L"SEV",         L"Secure Encrypted Virtualization: memória de cada VM criptografada com chave própria." },   // AMD: APM3 E.4.17
            { Amd,    2, L"PAGE_FLUSH",  L"MSR para descartar páginas criptografadas da cache." },   // AMD: APM3 E.4.17
            { Amd,    3, L"SEV_ES",      L"SEV-ES: também criptografa os registradores da VM." },   // AMD: APM3 E.4.17
            { Amd,    4, L"SEV_SNP",     L"SEV-SNP: protege a integridade da memória da VM contra o hypervisor." },   // AMD: APM3 E.4.17
            { Amd,    5, L"VMPL",        L"Níveis de privilégio dentro da VM (VMPL)." },   // AMD: APM3 E.4.17
        };

        struct RegisterDef
        {
            uint32_t leaf;
            uint32_t subleaf;
            bool hasSubleaf;
            Reg reg;
            const wchar_t* title;
            std::span<const FlagDef> flags;
        };

        const RegisterDef kRegisters[] =
        {
            { 0x00000001, 0, false, EDX, L"Recursos básicos (Pentium e anteriores)",          kLeaf1Edx },
            { 0x00000001, 0, false, ECX, L"Recursos básicos (SSE3 em diante)",                kLeaf1Ecx },
            { 0x00000006, 0, false, EAX, L"Gerenciamento térmico e de energia",               kLeaf6Eax },
            { 0x00000006, 0, false, ECX, L"Gerenciamento térmico e de energia",               kLeaf6Ecx },
            { 0x00000007, 0, true,  EBX, L"Recursos estendidos estruturados",                 kLeaf7Ebx },
            { 0x00000007, 0, true,  ECX, L"Recursos estendidos estruturados",                 kLeaf7Ecx },
            { 0x00000007, 0, true,  EDX, L"Recursos estendidos estruturados e mitigações",    kLeaf7Edx },
            { 0x00000007, 1, true,  EAX, L"Recursos estendidos estruturados (subleaf 1)",     kLeaf7s1Eax },
            { 0x00000007, 1, true,  EDX, L"Recursos estendidos estruturados (subleaf 1)",     kLeaf7s1Edx },
            { 0x0000000D, 1, true,  EAX, L"Variantes de XSAVE",                               kLeafDs1Eax },
            { 0x80000001, 0, false, EDX, L"Recursos estendidos (AMD64)",                      kExt1Edx },
            { 0x80000001, 0, false, ECX, L"Recursos estendidos (AMD64)",                      kExt1Ecx },
            { 0x80000007, 0, false, EDX, L"Gerenciamento avançado de energia",                kExt7Edx },
            { 0x80000008, 0, false, EBX, L"Recursos estendidos e mitigações (AMD)",           kExt8Ebx },
            { 0x8000001F, 0, false, EAX, L"Criptografia de memória (AMD)",                    kExt1fEax },
        };

        const wchar_t* RegisterName(Reg reg)
        {
            switch (reg)
            {
                case EAX: return L"EAX";
                case EBX: return L"EBX";
                case ECX: return L"ECX";
                default:  return L"EDX";
            }
        }
    }

    std::vector<CpuidRegister> QueryCpuidRegisters()
    {
        using namespace x86;

        if (!cpuid_available())
            return {};

        uint32_t where[4] {};

        const uint32_t maxLeaf = static_cast<uint32_t>(cpuid_string(CPUID_GETVENDORSTRING, where));
        const uint32_t maxExtendedLeaf = static_cast<uint32_t>(cpuid_string(CPUID_INTELEXTENDED, where));

        // Leaf 7 subleaf 0 devolve em EAX o maior subleaf válido.
        uint32_t maxLeaf7Subleaf = 0;
        if (maxLeaf >= CPUID_GETEXTENDEDFEATURES)
            maxLeaf7Subleaf = static_cast<uint32_t>(cpuid_string_count(CPUID_GETEXTENDEDFEATURES, 0, where));

        auto available = [&](uint32_t leaf, uint32_t subleaf)
        {
            if (leaf >= CPUID_INTELEXTENDED)
                return leaf <= maxExtendedLeaf;
            if (leaf > maxLeaf)
                return false;
            return leaf != CPUID_GETEXTENDEDFEATURES || subleaf <= maxLeaf7Subleaf;
        };

        std::vector<CpuidRegister> result;
        result.reserve(std::size(kRegisters));

        for (const RegisterDef& def : kRegisters)
        {
            CpuidRegister reg;
            reg.leaf = def.leaf;
            reg.subleaf = def.subleaf;
            reg.hasSubleaf = def.hasSubleaf;
            reg.registerName = RegisterName(def.reg);
            reg.title = def.title;
            reg.available = available(def.leaf, def.subleaf);

            if (reg.available)
            {
                cpuid_string_count(def.leaf, def.subleaf, where);
                reg.value = where[def.reg];
            }

            uint32_t catalogedMask = 0;
            for (const FlagDef& flag : def.flags)
            {
                CpuidFlag& out = reg.flags.emplace_back();
                out.bit = flag.bit;
                out.name = flag.name;
                out.description = flag.description;
                out.chip = flag.chip;
                out.vendor = flag.vendor;
                out.supported = reg.available && ((reg.value >> flag.bit) & 1u);
                catalogedMask |= 1u << flag.bit;
            }

            // Bits ligados que o catálogo não conhece (recurso mais novo que as fontes).
            for (int bit = 0; bit < 32; ++bit)
            {
                if (((reg.value & ~catalogedMask) >> bit) & 1u)
                {
                    CpuidFlag& out = reg.flags.emplace_back();
                    out.bit = bit;
                    out.name = L"?";
                    out.description = L"Bit ligado nesta CPU, mas não catalogado: recurso mais novo que os manuais usados como fonte, ou não documentado.";
                    out.cataloged = false;
                    out.supported = true;
                }
            }

            std::ranges::sort(reg.flags, {}, &CpuidFlag::bit);
            result.push_back(std::move(reg));
        }

        return result;
    }

    const wchar_t* CpuidVendorLabel(CpuidVendor vendor)
    {
        switch (vendor)
        {
            case CpuidVendor::Intel: return L"Intel";
            case CpuidVendor::Amd:   return L"AMD";
            default:                 return L"Intel e AMD";
        }
    }

    std::wstring CpuidRegisterLabel(const CpuidRegister& reg)
    {
        std::wstring leaf = reg.leaf >= 0x80000000 ? std::format(L"{:08X}h", reg.leaf) : std::format(L"{:02X}h", reg.leaf);
        if (reg.hasSubleaf)
            leaf += std::format(L".{}", reg.subleaf);
        return std::format(L"CPUID {} · {}", leaf, reg.registerName);
    }
}
