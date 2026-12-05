#include "hwcore/MemoryInfo.h"
#include "Internal.h"

#include <psapi.h>

namespace hw
{
    MemoryStatus QueryMemoryStatus()
    {
        MemoryStatus status;

        MEMORYSTATUSEX memory { sizeof(memory) };
        if (GlobalMemoryStatusEx(&memory))
        {
            status.loadPercent = memory.dwMemoryLoad;
            status.totalPhysicalBytes = memory.ullTotalPhys;
            status.availablePhysicalBytes = memory.ullAvailPhys;
        }

        ULONGLONG installedKb = 0;
        if (GetPhysicallyInstalledSystemMemory(&installedKb))
            status.installedBytes = installedKb * 1024;

        // Valores em páginas -> multiplica pelo tamanho da página.
        PERFORMANCE_INFORMATION performance { sizeof(performance) };
        if (GetPerformanceInfo(&performance, sizeof(performance)))
        {
            uint64_t page = performance.PageSize;

            status.pageSizeBytes = static_cast<uint32_t>(page);
            status.commitTotalBytes = performance.CommitTotal * page;
            status.commitLimitBytes = performance.CommitLimit * page;
            status.systemCacheBytes = performance.SystemCache * page;
            status.kernelPagedBytes = performance.KernelPaged * page;
            status.kernelNonPagedBytes = performance.KernelNonpaged * page;
            status.processCount = performance.ProcessCount;
            status.threadCount = performance.ThreadCount;
            status.handleCount = performance.HandleCount;
        }

        return status;
    }
}
