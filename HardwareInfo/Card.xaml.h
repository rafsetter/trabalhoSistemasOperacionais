#pragma once

#include "Card.g.h"

namespace winrt::HardwareInfo::implementation
{
    struct Card : CardT<Card>
    {
        hstring Glyph() const { return m_glyph; }
        void Glyph(hstring const& value);
        hstring Title() const { return m_title; }
        void Title(hstring const& value);
        IInspectable Body() const { return m_body; }
        void Body(IInspectable const& value);

    private:
        hstring m_glyph;
        hstring m_title;
        IInspectable m_body;
    };
}

namespace winrt::HardwareInfo::factory_implementation
{
    struct Card : CardT<Card, implementation::Card> {};
}
