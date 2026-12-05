#include "pch.h"
#include "InfoRow.xaml.h"
#if __has_include("InfoRow.g.cpp")
#include "InfoRow.g.cpp"
#endif

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace winrt::HardwareInfo::implementation
{
    void InfoRow::Label(hstring const& value)
    {
        m_label = value;
        LabelText().Text(value);
        ApplyLayout();
    }

    void InfoRow::LabelWidth(double value)
    {
        m_labelWidth = value;
        ApplyLayout();
    }

    void InfoRow::ValueWidth(double value)
    {
        m_valueWidth = value;
        ApplyLayout();
    }

    void InfoRow::Percent(double value)
    {
        Bar().Value(std::clamp(value, 0.0, 100.0));
        if (!m_hasBar)
        {
            m_hasBar = true;
            ApplyLayout();
        }
    }

    void InfoRow::ApplyLayout()
    {
        // Sem rótulo, o valor ocupa a linha toda.
        const bool hasLabel = !m_label.empty();
        LabelText().Visibility(hasLabel ? Visibility::Visible : Visibility::Collapsed);
        LabelColumn().Width(GridLengthHelper::FromPixels(hasLabel ? m_labelWidth : 0));
        RowGrid().ColumnSpacing(hasLabel ? 16 : 0);

        // Com barra: [barra][texto de largura fixa]. Sem barra: só o texto.
        Bar().Visibility(m_hasBar ? Visibility::Visible : Visibility::Collapsed);
        ValueColumn().Width(m_hasBar ? GridLengthHelper::FromPixels(m_valueWidth) : GridLengthHelper::Auto());
        Grid::SetColumn(ValueText(), m_hasBar ? 1 : 0);
        Grid::SetColumnSpan(ValueText(), m_hasBar ? 1 : 2);
    }
}
