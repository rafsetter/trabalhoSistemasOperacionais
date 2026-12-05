#pragma once

#include "CpuPage.g.h"
#include "Pages.h"

namespace winrt::HardwareInfo::implementation
{
    struct CpuPage : CpuPageT<CpuPage>, ::HwPage
    {
        void Init(AppState& state) override;
        void Tick(bool visible) override;

        void OnLoadChanged(IInspectable const&, Microsoft::UI::Xaml::Controls::Primitives::RangeBaseValueChangedEventArgs const&);
        void OnPresetClick(IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnCompensateToggled(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnChartSizeChanged(IInspectable const&, Microsoft::UI::Xaml::SizeChangedEventArgs const&);
        winrt::fire_and_forget OnCpuidDictionaryClick(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnCpuidSearchChanged(IInspectable const&, Microsoft::UI::Xaml::Controls::TextChangedEventArgs const&);
        void OnCpuidVendorChanged(IInspectable const&, Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const&);

    private:
        // Linha do dicionário CPUID + texto usado na busca (nome, descrição e registrador).
        struct CpuidRow
        {
            Microsoft::UI::Xaml::UIElement element{ nullptr };
            std::wstring searchText;
            hw::CpuidVendor vendor = hw::CpuidVendor::Both;
            bool cataloged = true;
        };
        struct CpuidGroup
        {
            Microsoft::UI::Xaml::UIElement header{ nullptr };
            std::vector<CpuidRow> rows;
        };

        void BuildCores();
        void BuildDetails();
        void BuildCpuidDictionary();
        void FilterCpuidDictionary();
        void DrawHistory();

        AppState* m_state = nullptr;
        HardwareInfo::InfoRow m_currentClock{ nullptr };
        std::vector<Microsoft::UI::Xaml::Controls::Border> m_coreBars;
        std::vector<Microsoft::UI::Xaml::Controls::TextBlock> m_coreLabels;
        std::deque<double> m_history;
        std::deque<int> m_targetHistory;
        std::vector<CpuidGroup> m_cpuidGroups;
        int m_cpuidTotal = 0;
        int m_cpuidSupported = 0;
        int m_cpuidUnknown = 0;
    };
}

namespace winrt::HardwareInfo::factory_implementation
{
    struct CpuPage : CpuPageT<CpuPage, implementation::CpuPage> {};
}
