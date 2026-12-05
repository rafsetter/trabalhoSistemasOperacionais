# HardwareInfo

Um "CPU-Z caseiro" para Windows, feito como trabalho da disciplina de Sistemas Operacionais.
Mostra as informações do hardware da máquina e tem geradores de carga para CPU e GPU.

![Página do processador](docs/cpu.png)

## O que ele faz

| Página | O que mostra |
|---|---|
| **CPU** | Nome, fabricante, família/modelo/stepping, núcleos e threads, caches, clock, hypervisor, instruções suportadas (com um dicionário de todos os bits do CPUID) e uso por processador lógico |
| **Placa-mãe** | Fabricante e modelo da placa, BIOS/UEFI, dados do sistema e do soquete do processador, versão da tabela SMBIOS |
| **Memória** | Total, em uso, disponível, memória virtual e os pentes instalados (fabricante, tamanho, velocidade) |
| **GPU** | Adaptadores de vídeo, memória dedicada e compartilhada, uso por engine e monitores conectados |
| **Armazenamento** | Discos físicos (modelo, barramento, SSD/HDD), volumes e taxas de leitura/escrita |
| **Rede** | Adaptadores, endereços IP, MAC, gateway, DNS e velocidade |
| **Sistema** | Versão do Windows, nome do computador, firmware, Secure Boot, tempo ligado e bateria |

### Gerador de carga da CPU

Um slider de 0% a 100%. O app cria uma thread por processador lógico, cada uma presa ao seu núcleo,
que alterna entre procurar números primos e dormir. O ciclo trabalho/descanso é ajustado o tempo
todo para que o uso da CPU fique perto da porcentagem escolhida. Com "Compensar outros processos"
ligado, o uso que outros programas já causam é descontado.

### Gerador de carga da GPU

Também um slider de 0% a 100%. A GPU calcula um zoom infinito no conjunto de Mandelbrot num
compute shader do Direct3D 11 (`HardwareCore/src/shaders/Mandelbrot.hlsl`), e a imagem aparece ao
vivo na tela. Dá para escolher a placa de vídeo, a resolução e abrir em tela cheia.
As fórmulas usadas estão citadas nos comentários do código.

## Como ele faz

Tudo roda em **modo usuário**, sem driver, usando só APIs do Windows:

| Dado | Fonte |
|---|---|
| CPU | Instrução `CPUID` (header `Cpuid.h`, baseado na [OSDev Wiki](https://wiki.osdev.org/CPUID)), `GetLogicalProcessorInformationEx`, `CallNtPowerInformation` |
| Uso e clock da CPU | `NtQuerySystemInformation` e contadores de desempenho (PDH) |
| Placa-mãe, BIOS e pentes de memória | Tabelas SMBIOS lidas com `GetSystemFirmwareTable` |
| Memória | `GlobalMemoryStatusEx`, `GetPerformanceInfo` |
| GPU | DXGI (`CreateDXGIFactory1`, `EnumAdapters1`), Direct3D 11, contadores PDH `GPU Engine` e `GPU Adapter Memory` |
| Monitores | `EnumDisplayDevicesW`, `EnumDisplaySettingsW` |
| Discos | `DeviceIoControl` (`IOCTL_STORAGE_QUERY_PROPERTY`, `IOCTL_DISK_GET_DRIVE_GEOMETRY_EX`, ...), `GetDiskFreeSpaceExW`, contadores PDH `PhysicalDisk` |
| Rede | `GetAdaptersAddresses` |
| Sistema | Registro (`HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion` e `HKLM\SYSTEM\CurrentControlSet\Control\SecureBoot\State`), `GetFirmwareType`, `GetSystemPowerStatus` |

## Estrutura

| Pasta | Conteúdo |
|---|---|
| `HardwareCore` | Biblioteca C++20 (namespace `hw`) com toda a leitura de hardware e os geradores de carga. Não depende da interface. |
| `HardwareInfo` | Interface gráfica em WinUI 3 (C++/WinRT + XAML) |
| `HardwareInfoCli` | Programa de console para testar a biblioteca sem interface |

## Como compilar

**Requisitos**

- Windows 10 (1809 ou mais novo) ou Windows 11, x64
- Visual Studio 2026 (ou as Build Tools) com as cargas de trabalho
  **Desenvolvimento para desktop com C++** e **Desenvolvimento de aplicativos do Windows** (ferramentas C++ do WinUI)
- Internet na primeira compilação, para baixar os pacotes NuGet do Windows App SDK

**Compilar**

```bat
build.bat           :: Release
build.bat debug     :: Debug
```

Ou abra `HardwareInfo.slnx` no Visual Studio e compile em x64.

Os executáveis ficam em `bin\release\` (ou `bin\debug\`):

- `HardwareInfo.exe`: a interface gráfica
- `HardwareInfoCli.exe`: o programa de console

O app é *self-contained*: não precisa instalar o Windows App Runtime, mas a pasta `bin\release\`
inteira deve ir junto com o `.exe`.

## Linha de comando

```bat
HardwareInfoCli                        :: mostra todas as informações
HardwareInfoCli --load 50              :: 50% de carga em cada núcleo por 10 s
HardwareInfoCli --load 50 --seconds 30
HardwareInfoCli --load 50 --raw        :: sem compensar outros processos
HardwareInfoCli --gpu-load 50          :: 50% de carga na GPU
HardwareInfoCli --gpu-load 50 --adapter 1
HardwareInfoCli --monitor              :: uso de CPU/GPU/disco/memória por 10 s
HardwareInfoCli --cpuid                :: todos os bits do CPUID e quais esta CPU tem
```

## Licença

[MIT](LICENSE)
