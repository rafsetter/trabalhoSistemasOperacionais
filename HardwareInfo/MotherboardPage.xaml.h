#pragma once

#include "MotherboardPage.g.h"
#include "Pages.h"

namespace winrt::HardwareInfo::implementation
{
    struct MotherboardPage : MotherboardPageT<MotherboardPage>, ::HwPage
    {
        void Init(AppState& state) override;
    };
}

namespace winrt::HardwareInfo::factory_implementation
{
    struct MotherboardPage : MotherboardPageT<MotherboardPage, implementation::MotherboardPage> {};
}
