#pragma once

#include <hwcore/CpuInfo.h>
#include <hwcore/CpuLoadGenerator.h>
#include <hwcore/CpuMonitor.h>
#include <hwcore/GpuLoadGenerator.h>
#include <hwcore/Smbios.h>

// Dados compartilhados entre as páginas. Fica na MainWindow e vive enquanto a janela existir.
struct AppState
{
    hw::CpuInfo cpu = hw::QueryCpuInfo();
    hw::SmbiosData smbios = hw::QuerySmbios();
    hw::CpuMonitor cpuMonitor;
    hw::CpuUsageSample cpuUsage;        // amostra mais recente (atualizada a cada segundo)
    hw::CpuLoadGenerator loadGenerator; // o "slider de carga" da página da CPU
    hw::GpuLoadGenerator gpuLoadGenerator; // o mesmo, na página da placa de vídeo
};

// Interface C++ que toda página implementa (além da classe XAML).
// As páginas são criadas na primeira vez que são abertas.
struct HwPage
{
    virtual ~HwPage() = default;
    // Chamado logo depois de criar a página, com os controles do .xaml já prontos.
    virtual void Init(AppState& /*state*/) {}
    // Chamado uma vez por segundo. "visible" diz se a página está na tela agora.
    virtual void Tick(bool /*visible*/) {}
};
