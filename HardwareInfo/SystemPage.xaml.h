#pragma once

#include "SystemPage.g.h"
#include "Pages.h"

namespace winrt::HardwareInfo::implementation
{
    struct SystemPage : SystemPageT<SystemPage>, ::HwPage
    {
        void Init(AppState& state) override;
        void Tick(bool visible) override;
    };
}

namespace winrt::HardwareInfo::factory_implementation
{
    struct SystemPage : SystemPageT<SystemPage, implementation::SystemPage> {};
}
