#pragma once

#include "MemoryPage.g.h"
#include "Pages.h"

namespace winrt::HardwareInfo::implementation
{
    struct MemoryPage : MemoryPageT<MemoryPage>, ::HwPage
    {
        void Init(AppState& state) override;
        void Tick(bool visible) override;
    };
}

namespace winrt::HardwareInfo::factory_implementation
{
    struct MemoryPage : MemoryPageT<MemoryPage, implementation::MemoryPage> {};
}
