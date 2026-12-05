#include "pch.h"
#include "Ui.h"

using namespace winrt;
using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace ui
{
    std::wstring AppFile(std::wstring_view relative)
    {
        wchar_t path[MAX_PATH]{};
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        std::wstring dir = path;
        dir.resize(dir.find_last_of(L'\\') + 1);
        return dir + std::wstring(relative);
    }

    Windows::Foundation::Uri AppFileUri(std::wstring_view relative)
    {
        return Windows::Foundation::Uri(AppFile(relative));
    }

    Windows::Foundation::IInspectable Resource(wchar_t const* key)
    {
        // TryLookup também procura nos dicionários mesclados e de tema (XamlControlsResources).
        return Application::Current().Resources().TryLookup(box_value(key));
    }

    TextBlock Text(std::wstring_view text, wchar_t const* style)
    {
        TextBlock block;
        if (auto s = Resource(style))
            block.Style(s.as<Style>());
        block.Text(text);
        block.TextWrapping(TextWrapping::Wrap);
        return block;
    }

    StackPanel Rows()
    {
        StackPanel rows;
        rows.Style(Resource(L"RowsStyle").as<Style>());
        return rows;
    }

    winrt::HardwareInfo::InfoRow AddRow(Panel const& rows, std::wstring_view label, std::wstring_view value, double labelWidth)
    {
        winrt::HardwareInfo::InfoRow row;
        row.LabelWidth(labelWidth);
        row.Label(label);
        row.Value(value);
        rows.Children().Append(row);
        return row;
    }

    winrt::HardwareInfo::Card Card(wchar_t const* glyph, std::wstring_view title, UIElement const& body)
    {
        winrt::HardwareInfo::Card card;
        card.Glyph(glyph);
        card.Title(title);
        card.Body(body);
        return card;
    }

    Border Chip(std::wstring_view text)
    {
        Border chip;
        chip.Style(Resource(L"ChipStyle").as<Style>());
        auto caption = Text(text, L"CaptionTextBlockStyle");
        caption.HorizontalAlignment(HorizontalAlignment::Center);
        chip.Child(caption);
        return chip;
    }

    std::wstring Percent(double value, int decimals)
    {
        return std::format(L"{:.{}f}%", value, decimals);
    }

    std::wstring Mhz(double mhz)
    {
        if (mhz <= 0)
            return L"—";
        return std::format(L"{:.0f} MHz", mhz);
    }

    std::wstring Hex(uint32_t value, int digits)
    {
        return std::format(L"{:0{}X}", value, digits);
    }

    std::wstring OrDash(std::wstring_view text)
    {
        return text.empty() ? std::wstring(L"—") : std::wstring(text);
    }

    std::wstring Join(std::vector<std::wstring> const& items, std::wstring_view separator)
    {
        std::wstring result;
        for (auto const& item : items)
        {
            if (!result.empty())
                result += separator;
            result += item;
        }
        return result;
    }
}
