#pragma once

#include <cstdint>

namespace hw
{
    // Estado atual da memória (muda o tempo todo, consulte periodicamente).
    struct MemoryStatus
    {
        uint32_t loadPercent = 0;
        uint64_t installedBytes = 0;      // RAM física instalada (inclui o que o firmware reserva)
        uint64_t totalPhysicalBytes = 0;  // RAM utilizável pelo Windows
        uint64_t availablePhysicalBytes = 0;

        uint64_t commitTotalBytes = 0;    // memória "comprometida" (RAM + arquivo de paginação)
        uint64_t commitLimitBytes = 0;
        uint64_t systemCacheBytes = 0;
        uint64_t kernelPagedBytes = 0;
        uint64_t kernelNonPagedBytes = 0;
        uint32_t pageSizeBytes = 0;

        uint32_t processCount = 0;
        uint32_t threadCount = 0;
        uint32_t handleCount = 0;
    };

    MemoryStatus QueryMemoryStatus();
}
