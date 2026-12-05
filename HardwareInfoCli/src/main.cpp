// Ferramenta de linha de comando para testar a HardwareCore sem interface gráfica.
//
//   HardwareInfoCli                     mostra todas as informações
//   HardwareInfoCli --load 50           gera 50% de carga em cada core e mostra o uso por 10 s
//   HardwareInfoCli --load 50 --seconds 30
//   HardwareInfoCli --load 50 --raw     sem compensar o uso de outros processos
//   HardwareInfoCli --gpu-load 50       gera 50% de carga na GPU (fractal num compute shader)
//   HardwareInfoCli --gpu-load 50 --adapter 1   na GPU de índice 1 (ordem do DXGI)
//   HardwareInfoCli --monitor           mostra uso de CPU/GPU/disco/memória por 10 s, sem gerar carga
//   HardwareInfoCli --cpuid             lista todos os bits de recurso do CPUID e quais esta CPU tem

#include "hwcore/HardwareCore.h"

#include <windows.h>

#include <fcntl.h>
#include <io.h>

#include <cstdio>
#include <cwchar>
#include <string>
#include <thread>

namespace
{
    void Section(const wchar_t* title)
    {
        wprintf(L"\n==== %ls ====\n", title);
    }

    void Field(const wchar_t* name, const std::wstring& value)
    {
        wprintf(L"  %-24ls %ls\n", name, value.empty() ? L"N/A" : value.c_str());
    }

    std::wstring Number(uint64_t value)
    {
        return std::to_wstring(value);
    }

    std::wstring Mhz(double mhz)
    {
        if (mhz <= 0)
            return {};
        wchar_t text[32];
        swprintf_s(text, L"%.0f MHz", mhz);
        return text;
    }

    void PrintCpu()
    {
        hw::CpuInfo cpu = hw::QueryCpuInfo();
        hw::SmbiosData smbios = hw::QuerySmbios();

        Section(L"CPU");
        Field(L"Modelo", cpu.brand);
        Field(L"Fabricante", cpu.vendorName.empty() ? cpu.vendor : cpu.vendorName + L" (" + cpu.vendor + L")");
        Field(L"Arquitetura", cpu.architecture);

        wchar_t signature[64];
        swprintf_s(signature, L"Família %X, Modelo %X, Stepping %X", cpu.family, cpu.model, cpu.stepping);
        Field(L"Assinatura", signature);

        if (!smbios.processors.empty())
        {
            const auto& p = smbios.processors.front();
            Field(L"Socket", p.socketType + L" (" + p.socketDesignation + L")");
            Field(L"Clock externo", Mhz(p.externalClockMhz));
            Field(L"Clock máx. (SMBIOS)", Mhz(p.maxSpeedMhz));
            if (p.voltage > 0)
            {
                wchar_t voltage[16];
                swprintf_s(voltage, L"%.2f V", p.voltage);
                Field(L"Tensão (SMBIOS)", voltage);
            }
        }

        Field(L"Clock base", Mhz(cpu.baseMhz));
        Field(L"Pacotes (sockets)", Number(cpu.packages));
        Field(L"Cores", Number(cpu.physicalCores));
        if (cpu.efficiencyCores > 0)
            Field(L"  P-cores / E-cores", Number(cpu.performanceCores) + L" / " + Number(cpu.efficiencyCores));
        Field(L"Threads", Number(cpu.logicalProcessors));
        Field(L"Nós NUMA", Number(cpu.numaNodes));

        for (const hw::CacheLevel& cache : cpu.caches)
        {
            std::wstring name = L"Cache L" + std::to_wstring(cache.level) + L" " + hw::CacheTypeName(cache.type);
            Field(name.c_str(), hw::DescribeCache(cache) + L", linha " + Number(cache.lineSize) + L" B");
        }

        for (int level = 1; level <= 4; ++level)
        {
            std::wstring name = L"Resumo L" + std::to_wstring(level);
            Field(name.c_str(), hw::DescribeCacheLevel(cpu, level));
        }

        std::wstring instructions;
        for (const auto& set : cpu.instructionSets)
            instructions += (instructions.empty() ? L"" : L", ") + set;
        Field(L"Instruções", instructions);
        Field(L"Hypervisor", cpu.hypervisorPresent ? L"Sim: " + (cpu.hypervisorName.empty() ? cpu.hypervisorVendor : cpu.hypervisorName + L" (" + cpu.hypervisorVendor + L")") : std::wstring(L"Não"));
    }

    // Todos os bits do catálogo CPUID: [x] = presente nesta CPU.
    void PrintCpuid()
    {
        int supported = 0, total = 0, unknown = 0;

        for (const hw::CpuidRegister& reg : hw::QueryCpuidRegisters())
        {
            Section(hw::CpuidRegisterLabel(reg).c_str());
            if (reg.available)
                wprintf(L"  %ls = 0x%08X  (%ls)\n", reg.registerName, reg.value, reg.title);
            else
                wprintf(L"  leaf não implementado nesta CPU  (%ls)\n", reg.title);

            for (const hw::CpuidFlag& flag : reg.flags)
            {
                wprintf(L"  [%lc] bit %2d  %-20ls %-11ls %ls\n", flag.supported ? L'x' : L' ', flag.bit, flag.name,
                    flag.cataloged ? hw::CpuidVendorLabel(flag.vendor) : L"", flag.description);
                if (!flag.cataloged)
                {
                    unknown++;
                    continue;
                }
                supported += flag.supported;
                total++;
            }
        }

        wprintf(L"\n%d de %d recursos catalogados suportados; %d bits ligados não catalogados\n", supported, total, unknown);
    }

    void PrintBoard()
    {
        hw::SmbiosData smbios = hw::QuerySmbios();

        Section(L"Placa-mãe / BIOS");
        if (!smbios.available)
        {
            Field(L"SMBIOS", L"indisponível");
            return;
        }

        Field(L"Versão SMBIOS", Number(smbios.majorVersion) + L"." + Number(smbios.minorVersion));
        Field(L"Sistema", smbios.system.manufacturer + L" " + smbios.system.product);
        Field(L"Placa-mãe", smbios.board.manufacturer + L" " + smbios.board.product);
        Field(L"Revisão da placa", smbios.board.version);
        Field(L"BIOS", smbios.bios.vendor + L" " + smbios.bios.version);
        Field(L"Data da BIOS", smbios.bios.releaseDate);
    }

    void PrintMemory()
    {
        hw::MemoryStatus memory = hw::QueryMemoryStatus();
        hw::SmbiosData smbios = hw::QuerySmbios();

        Section(L"Memória");
        Field(L"Instalada", hw::FormatBytes(memory.installedBytes));
        Field(L"Utilizável", hw::FormatBytes(memory.totalPhysicalBytes));
        Field(L"Disponível", hw::FormatBytes(memory.availablePhysicalBytes));
        Field(L"Em uso", Number(memory.loadPercent) + L"%");
        Field(L"Commit", hw::FormatBytes(memory.commitTotalBytes) + L" / " + hw::FormatBytes(memory.commitLimitBytes));
        Field(L"Cache do sistema", hw::FormatBytes(memory.systemCacheBytes));
        Field(L"Pool paginado", hw::FormatBytes(memory.kernelPagedBytes));
        Field(L"Pool não paginado", hw::FormatBytes(memory.kernelNonPagedBytes));
        Field(L"Tamanho da página", hw::FormatBytes(memory.pageSizeBytes));
        Field(L"Processos/Threads/Handles", Number(memory.processCount) + L" / " + Number(memory.threadCount) + L" / " + Number(memory.handleCount));
        Field(L"Slots", Number(smbios.memoryModules.size()) + L" ocupados de " + Number(smbios.memorySlots));
        Field(L"Capacidade máxima", smbios.maxMemoryBytes ? hw::FormatBytes(smbios.maxMemoryBytes) : L"");

        for (const hw::MemoryModule& module : smbios.memoryModules)
        {
            wprintf(L"  - %ls: %ls %ls %ls @ %u MT/s (máx. %u), %ls %ls, rank %d, %.2f V\n",
                module.deviceLocator.c_str(),
                hw::FormatBytes(module.sizeBytes).c_str(),
                module.type.c_str(),
                module.formFactor.c_str(),
                module.configuredSpeedMTs,
                module.speedMTs,
                module.manufacturer.c_str(),
                module.partNumber.c_str(),
                module.rank,
                module.configuredVoltageMv / 1000.0);
        }
    }

    void PrintGpu()
    {
        Section(L"GPU");

        for (const hw::GpuInfo& gpu : hw::QueryGpus())
        {
            wchar_t ids[64];
            swprintf_s(ids, L"%04X:%04X (subsys %08X, rev %02X)", gpu.vendorId, gpu.deviceId, gpu.subSysId, gpu.revision);

            Field(L"Nome", gpu.name);
            Field(L"Fabricante", gpu.vendor);
            Field(L"PCI IDs", ids);
            Field(L"Memória dedicada", hw::FormatBytes(gpu.dedicatedVideoMemory));
            Field(L"Memória compartilhada", hw::FormatBytes(gpu.sharedSystemMemory));
            Field(L"Driver", gpu.driverVersion);
            Field(L"Direct3D feature level", gpu.featureLevel);
            wprintf(L"\n");
        }

        for (const hw::DisplayInfo& display : hw::QueryDisplays())
        {
            wprintf(L"  Monitor: %ls em %ls - %ux%u @ %u Hz, %u bits%ls\n",
                display.monitorName.c_str(), display.adapterName.c_str(),
                display.width, display.height, display.refreshHz, display.bitsPerPixel,
                display.primary ? L" (principal)" : L"");
        }
    }

    void PrintStorage()
    {
        Section(L"Armazenamento");

        for (const hw::PhysicalDisk& disk : hw::QueryPhysicalDisks())
        {
            wprintf(L"  Disco %d: %ls, %ls, %ls %ls, firmware %ls%ls",
                disk.index, disk.model.c_str(), hw::FormatBytes(disk.sizeBytes).c_str(),
                disk.busType.c_str(), disk.mediaType.c_str(), disk.firmware.c_str(),
                disk.removable ? L", removível" : L"");

            if (disk.temperatureC >= 0)
                wprintf(L", %d °C", disk.temperatureC);
            wprintf(L"\n");
        }

        for (const hw::Volume& volume : hw::QueryVolumes())
        {
            std::wstring disks;
            for (int index : volume.diskIndices)
                disks += (disks.empty() ? L"" : L",") + std::to_wstring(index);

            wprintf(L"  %ls [%ls] %ls %ls - livre %ls de %ls (disco %ls)\n",
                volume.root.c_str(), volume.label.c_str(), volume.fileSystem.c_str(), volume.driveType.c_str(),
                hw::FormatBytes(volume.freeBytes).c_str(), hw::FormatBytes(volume.totalBytes).c_str(),
                disks.empty() ? L"-" : disks.c_str());
        }
    }

    void PrintNetwork()
    {
        Section(L"Rede");

        for (const hw::NetworkAdapter& adapter : hw::QueryNetworkAdapters())
        {
            wprintf(L"  %ls (%ls) - %ls, %ls, MAC %ls",
                adapter.name.c_str(), adapter.description.c_str(), adapter.type.c_str(),
                adapter.connected ? L"conectado" : L"desconectado", adapter.macAddress.c_str());

            if (adapter.connected && adapter.linkSpeedBitsPerSec)
                wprintf(L", %llu Mbps", static_cast<unsigned long long>(adapter.linkSpeedBitsPerSec / 1'000'000));

            for (const auto& ip : adapter.ipv4)
                wprintf(L", %ls", ip.c_str());
            wprintf(L"\n");
        }
    }

    void PrintSystem()
    {
        hw::OsInfo os = hw::QueryOsInfo();
        hw::PowerInfo power = hw::QueryPowerInfo();

        Section(L"Sistema");
        Field(L"Sistema operacional", os.productName + L" " + os.displayVersion);
        Field(L"Build", os.build);
        Field(L"Computador", os.computerName);
        Field(L"Usuário", os.userName);
        Field(L"Firmware", os.firmwareType);
        Field(L"Secure Boot", os.secureBoot);
        Field(L"Tempo ligado", hw::FormatDuration(os.uptimeMs));

        if (power.hasBattery)
            Field(L"Bateria", Number(power.batteryPercent) + L"%" + (power.charging ? L" (carregando)" : L"") + (power.onAcPower ? L", na tomada" : L""));
        else
            Field(L"Bateria", L"sem bateria");
    }

    void PrintCpuBars(const hw::CpuUsageSample& sample)
    {
        wprintf(L"  Total %5.1f%%  %ls\n", sample.totalPercent, Mhz(sample.currentMhz).c_str());

        for (size_t i = 0; i < sample.perProcessorPercent.size(); ++i)
        {
            double value = sample.perProcessorPercent[i];
            int filled = static_cast<int>(value / 5.0 + 0.5);
            wprintf(L"  CPU%-3zu %5.1f%% [%-20ls]\n", i, value, std::wstring(filled, L'#').c_str());
        }
    }

    void RunMonitor(int loadPercent, int gpuLoadPercent, int adapterIndex, int seconds, bool compensate)
    {
        hw::CpuLoadGenerator load;
        hw::GpuLoadGenerator gpuLoad;
        hw::CpuMonitor cpuMonitor;
        hw::GpuMonitor gpuMonitor;
        hw::DiskMonitor diskMonitor;

        if (loadPercent > 0)
        {
            load.SetCompensateBackground(compensate);
            load.SetTargetPercent(loadPercent);
            wprintf(L"Gerando %d%% de carga com %d threads...\n", loadPercent, load.ThreadCount());
        }

        if (gpuLoadPercent > 0)
        {
            std::vector<hw::GpuInfo> gpus = hw::QueryGpus();
            if (adapterIndex >= 0 && adapterIndex < static_cast<int>(gpus.size()))
                gpuLoad.SetAdapter(gpus[adapterIndex].luidLow, gpus[adapterIndex].luidHigh);

            gpuLoad.SetCompensateBackground(compensate);
            gpuLoad.SetTargetPercent(gpuLoadPercent);
            wprintf(L"Gerando %d%% de carga na GPU...\n", gpuLoadPercent);
        }

        double sum = 0;
        double gpuSum = 0;
        int samples = 0;
        int gpuSamples = 0;

        for (int second = 1; second <= seconds; ++second)
        {
            std::this_thread::sleep_for(std::chrono::seconds(1));

            hw::CpuUsageSample cpu = cpuMonitor.Sample();
            hw::MemoryStatus memory = hw::QueryMemoryStatus();

            wprintf(L"\n--- %d s ---\n", second);
            PrintCpuBars(cpu);

            wprintf(L"  RAM %u%% (%ls livre)\n", memory.loadPercent, hw::FormatBytes(memory.availablePhysicalBytes).c_str());

            for (const hw::GpuUsage& gpu : gpuMonitor.Sample())
            {
                wprintf(L"  GPU luid %08X: %5.1f%%, VRAM usada %ls\n",
                    gpu.luidLow, gpu.utilizationPercent, hw::FormatBytes(gpu.dedicatedUsedBytes).c_str());
            }

            for (const hw::DiskActivity& disk : diskMonitor.Sample())
            {
                wprintf(L"  Disco %d: ativo %5.1f%%, leitura %ls/s, escrita %ls/s\n",
                    disk.index, disk.activePercent,
                    hw::FormatBytes(static_cast<uint64_t>(disk.readBytesPerSec)).c_str(),
                    hw::FormatBytes(static_cast<uint64_t>(disk.writeBytesPerSec)).c_str());
            }

            if (loadPercent > 0)
            {
                wprintf(L"  Fatia de trabalho das threads: %.1f%%\n", load.AverageDutyPercent());
                wprintf(L"  Primos encontrados: %llu (maior: %llu)\n",
                    static_cast<unsigned long long>(load.PrimesFound()),
                    static_cast<unsigned long long>(load.LargestPrime()));

                // Os primeiros segundos incluem a criação das threads e o ajuste do controle.
                if (second > 2)
                {
                    sum += cpu.totalPercent;
                    ++samples;
                }
            }

            if (gpuLoadPercent > 0)
            {
                hw::GpuLoadStats stats = gpuLoad.Stats();
                if (!stats.error.empty())
                    wprintf(L"  Carga GPU: ERRO %ls\n", stats.error.c_str());
                else
                {
                    wprintf(L"  Carga GPU em \"%ls\": medido %5.1f%%, ciclo %5.1f%%, lote %.1f ms (%u linhas), %llu imagens, zoom 10^%.1f, espera por %ls\n",
                        stats.adapterName.c_str(), stats.measuredPercent, stats.dutyPercent, stats.batchMs, stats.rowsPerBatch,
                        static_cast<unsigned long long>(stats.frames), stats.zoomLog10, stats.usesFence ? L"fence" : L"consulta");

                    if (second > 3 && stats.measuredPercent >= 0)
                    {
                        gpuSum += stats.measuredPercent;
                        ++gpuSamples;
                    }
                }
            }
        }

        if (samples > 0)
            wprintf(L"\nAlvo %d%% -> média medida %.1f%%\n", loadPercent, sum / samples);
        if (gpuSamples > 0)
            wprintf(L"\nGPU: alvo %d%% -> média medida %.1f%%\n", gpuLoadPercent, gpuSum / gpuSamples);
    }
}

int wmain(int argc, wchar_t** argv)
{
    _setmode(_fileno(stdout), _O_U8TEXT);

    int loadPercent = -1;
    int gpuLoadPercent = 0;
    int adapterIndex = -1;
    int seconds = 10;
    bool compensate = true;

    for (int i = 1; i < argc; ++i)
    {
        std::wstring arg = argv[i];

        if (arg == L"--load" && i + 1 < argc)
            loadPercent = _wtoi(argv[++i]);
        else if (arg == L"--gpu-load" && i + 1 < argc)
            gpuLoadPercent = _wtoi(argv[++i]);
        else if (arg == L"--adapter" && i + 1 < argc)
            adapterIndex = _wtoi(argv[++i]);
        else if (arg == L"--seconds" && i + 1 < argc)
            seconds = _wtoi(argv[++i]);
        else if (arg == L"--raw")
            compensate = false;
        else if (arg == L"--monitor")
            loadPercent = 0;
        else if (arg == L"--cpuid")
        {
            PrintCpuid();
            return 0;
        }
        else
        {
            wprintf(L"Uso: HardwareInfoCli [--load 0-100] [--gpu-load 0-100 [--adapter N]] [--raw] [--monitor] [--seconds N] [--cpuid]\n");
            return 1;
        }
    }

    if (gpuLoadPercent > 0 && loadPercent < 0)
        loadPercent = 0;

    if (loadPercent >= 0)
    {
        RunMonitor(loadPercent, gpuLoadPercent, adapterIndex, seconds, compensate);
        return 0;
    }

    PrintSystem();
    PrintCpu();
    PrintBoard();
    PrintMemory();
    PrintGpu();
    PrintStorage();
    PrintNetwork();

    return 0;
}
