#pragma once

#include "StoragePage.g.h"
#include "Pages.h"

#include <hwcore/StorageInfo.h>

namespace winrt::HardwareInfo::implementation
{
    struct StoragePage : StoragePageT<StoragePage>, ::HwPage
    {
        void Init(AppState& state) override;
        void Tick(bool visible) override;

    private:
        struct Live
        {
            int index = 0;
            HardwareInfo::InfoRow activity{ nullptr };
            HardwareInfo::InfoRow transfer{ nullptr };
        };

        hw::DiskMonitor m_monitor;
        std::vector<Live> m_disks;
    };
}

namespace winrt::HardwareInfo::factory_implementation
{
    struct StoragePage : StoragePageT<StoragePage, implementation::StoragePage> {};
}
