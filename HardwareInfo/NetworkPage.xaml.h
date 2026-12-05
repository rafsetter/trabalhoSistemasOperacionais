#pragma once

#include "NetworkPage.g.h"
#include "Pages.h"

namespace winrt::HardwareInfo::implementation
{
    struct NetworkPage : NetworkPageT<NetworkPage>, ::HwPage
    {
        void Init(AppState& state) override;
    };
}

namespace winrt::HardwareInfo::factory_implementation
{
    struct NetworkPage : NetworkPageT<NetworkPage, implementation::NetworkPage> {};
}
