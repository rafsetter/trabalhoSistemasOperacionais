#pragma once

#include "InfoRow.g.h"

namespace winrt::HardwareInfo::implementation
{
    struct InfoRow : InfoRowT<InfoRow>
    {
        hstring Label() const { return m_label; }
        void Label(hstring const& value);
        hstring Value() { return ValueText().Text(); }
        void Value(hstring const& value) { ValueText().Text(value); }
        double LabelWidth() const { return m_labelWidth; }
        void LabelWidth(double value);
        double ValueWidth() const { return m_valueWidth; }
        void ValueWidth(double value);
        double Percent() { return Bar().Value(); }
        void Percent(double value);
        Microsoft::UI::Xaml::Media::Brush ValueForeground() { return ValueText().Foreground(); }
        void ValueForeground(Microsoft::UI::Xaml::Media::Brush const& value) { ValueText().Foreground(value); }

    private:
        void ApplyLayout();

        hstring m_label;
        double m_labelWidth = 170;
        double m_valueWidth = 200;
        bool m_hasBar = false;
    };
}

namespace winrt::HardwareInfo::factory_implementation
{
    struct InfoRow : InfoRowT<InfoRow, implementation::InfoRow> {};
}
