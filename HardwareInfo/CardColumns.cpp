#include "pch.h"
#include "CardColumns.h"
#if __has_include("CardColumns.g.cpp")
#include "CardColumns.g.cpp"
#endif

using winrt::Windows::Foundation::Size;

namespace winrt::HardwareInfo::implementation
{
    namespace
    {
        constexpr float kSpacing = 16;
        constexpr float kTwoColumnsFrom = 860; // largura mínima para usar duas colunas
    }

    Size CardColumns::MeasureOverride(Size const& available)
    {
        return Layout(available, false);
    }

    Size CardColumns::ArrangeOverride(Size const& final)
    {
        return Layout(final, true);
    }

    // Os filhos vão em pares lado a lado; cada linha tem a altura do maior do par.
    // Um último filho sozinho ocupa a largura toda.
    Size CardColumns::Layout(Size const& size, bool arrange)
    {
        const auto children = Children();
        const uint32_t count = children.Size();
        const bool finite = std::isfinite(size.Width);
        const bool wide = finite && size.Width >= kTwoColumnsFrom;
        const float column = wide ? (size.Width - kSpacing) / 2 : size.Width;

        float y = 0;
        float maxWidth = 0;
        for (uint32_t i = 0; i < count;)
        {
            const bool pair = wide && i + 1 < count;
            auto first = children.GetAt(i);
            auto second = pair ? children.GetAt(i + 1) : nullptr;
            const float firstWidth = pair ? column : size.Width;

            if (!arrange)
            {
                first.Measure({ firstWidth, INFINITY });
                if (second)
                    second.Measure({ column, INFINITY });
            }
            float height = first.DesiredSize().Height;
            maxWidth = std::max(maxWidth, first.DesiredSize().Width);
            if (second)
            {
                height = std::max(height, second.DesiredSize().Height);
                maxWidth = std::max(maxWidth, second.DesiredSize().Width * 2 + kSpacing);
            }
            if (arrange)
            {
                first.Arrange({ 0, y, firstWidth, height });
                if (second)
                    second.Arrange({ column + kSpacing, y, column, height });
            }
            y += height + kSpacing;
            i += pair ? 2 : 1;
        }
        if (count > 0)
            y -= kSpacing;
        return { finite ? size.Width : maxWidth, y };
    }
}
