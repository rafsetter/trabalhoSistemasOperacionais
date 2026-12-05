#pragma once

#include <winrt/HardwareInfo.h>

// Pequenas funções usadas pelas páginas para montar as partes dinâmicas
// (uma lista por GPU, por disco...). O visual em si fica nos arquivos .xaml.
namespace ui
{
    namespace xaml = winrt::Microsoft::UI::Xaml;
    namespace controls = winrt::Microsoft::UI::Xaml::Controls;

    // Caminho absoluto de um arquivo ao lado do .exe (ex.: L"Assets\\intel.png").
    std::wstring AppFile(std::wstring_view relative);
    winrt::Windows::Foundation::Uri AppFileUri(std::wstring_view relative);

    // Recurso definido em App.xaml ou no tema (estilos, pincéis...).
    winrt::Windows::Foundation::IInspectable Resource(wchar_t const* key);

    controls::TextBlock Text(std::wstring_view text, wchar_t const* style = L"BodyTextBlockStyle");

    // StackPanel de InfoRows e a função que adiciona uma linha nele.
    controls::StackPanel Rows();
    winrt::HardwareInfo::InfoRow AddRow(controls::Panel const& rows, std::wstring_view label,
                                        std::wstring_view value = L"—", double labelWidth = 170);

    winrt::HardwareInfo::Card Card(wchar_t const* glyph, std::wstring_view title, xaml::UIElement const& body);
    controls::Border Chip(std::wstring_view text);

    // Formatação
    std::wstring Percent(double value, int decimals = 0);
    std::wstring Mhz(double mhz);
    std::wstring Hex(uint32_t value, int digits);
    std::wstring OrDash(std::wstring_view text);
    std::wstring Join(std::vector<std::wstring> const& items, std::wstring_view separator);
}
