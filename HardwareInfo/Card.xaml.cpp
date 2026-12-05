#include "pch.h"
#include "Card.xaml.h"
#if __has_include("Card.g.cpp")
#include "Card.g.cpp"
#endif

using namespace winrt::Microsoft::UI::Xaml;

namespace winrt::HardwareInfo::implementation
{
    void Card::Glyph(hstring const& value)
    {
        m_glyph = value;
        GlyphIcon().Glyph(value);
    }

    void Card::Title(hstring const& value)
    {
        m_title = value;
        TitleText().Text(value);
        Header().Visibility(value.empty() ? Visibility::Collapsed : Visibility::Visible);
    }

    void Card::Body(IInspectable const& value)
    {
        m_body = value;
        BodyPresenter().Content(value);
    }
}
