#pragma once

#include "CardColumns.g.h"

namespace winrt::HardwareInfo::implementation
{
    struct CardColumns : CardColumnsT<CardColumns>
    {
        Windows::Foundation::Size MeasureOverride(Windows::Foundation::Size const& available);
        Windows::Foundation::Size ArrangeOverride(Windows::Foundation::Size const& final);

    private:
        Windows::Foundation::Size Layout(Windows::Foundation::Size const& size, bool arrange);
    };
}

namespace winrt::HardwareInfo::factory_implementation
{
    struct CardColumns : CardColumnsT<CardColumns, implementation::CardColumns> {};
}
