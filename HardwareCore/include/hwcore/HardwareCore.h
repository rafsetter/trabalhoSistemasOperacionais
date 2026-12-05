#pragma once

// Biblioteca de informações de hardware (sem dependência de interface gráfica).
// Tudo aqui roda em user mode, sem privilégios de administrador.

#include "hwcore/CpuInfo.h"
#include "hwcore/CpuidFlags.h"
#include "hwcore/CpuLoadGenerator.h"
#include "hwcore/CpuMonitor.h"
#include "hwcore/Format.h"
#include "hwcore/GpuInfo.h"
#include "hwcore/GpuLoadGenerator.h"
#include "hwcore/MemoryInfo.h"
#include "hwcore/NetworkInfo.h"
#include "hwcore/Smbios.h"
#include "hwcore/StorageInfo.h"
#include "hwcore/SystemInfo.h"
