#pragma once

#include "GpuPage.g.h"
#include "Pages.h"

#include <hwcore/GpuInfo.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>

namespace winrt::HardwareInfo::implementation
{
    struct GpuPage : GpuPageT<GpuPage>, ::HwPage
    {
        void Init(AppState& state) override;
        void Tick(bool visible) override;

        void OnAdapterChanged(IInspectable const&, Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const&);
        void OnGpuLoadChanged(IInspectable const&, Microsoft::UI::Xaml::Controls::Primitives::RangeBaseValueChangedEventArgs const&);
        void OnGpuPresetClick(IInspectable const& sender, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnGpuCompensateToggled(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnResolutionChanged(IInspectable const&, Microsoft::UI::Xaml::Controls::SelectionChangedEventArgs const&);
        void OnFullScreenClick(IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnPreviewDoubleTapped(IInspectable const&, Microsoft::UI::Xaml::Input::DoubleTappedRoutedEventArgs const&);

    private:
        void UpdateLoadInfo();
        void UpdatePreview();
        void SetVideoActive(bool active);
        void OnRendering(IInspectable const&, IInspectable const&);
        void EnterFullScreen();
        void ExitFullScreen();
        void FitFullScreen();
        Microsoft::UI::Windowing::AppWindow WindowOfPage() const;

        // Adaptadores na mesma ordem do AdapterCombo.
        struct AdapterChoice
        {
            uint32_t luidLow = 0;
            int32_t luidHigh = 0;
        };
        // Linhas que mudam a cada segundo, de um adaptador.
        struct Live
        {
            uint32_t luidLow = 0;
            int32_t luidHigh = 0;
            uint64_t dedicatedTotal = 0;
            uint64_t sharedTotal = 0;
            HardwareInfo::InfoRow utilization{ nullptr };
            HardwareInfo::InfoRow dedicated{ nullptr };
            HardwareInfo::InfoRow shared{ nullptr };
            HardwareInfo::InfoRow engines{ nullptr };
        };

        AppState* m_state = nullptr;
        hw::GpuMonitor m_monitor;
        std::vector<Live> m_gpus;
        std::vector<AdapterChoice> m_adapters;
        std::vector<hw::Resolution> m_resolutions;                       // mesma ordem do ResolutionCombo
        Microsoft::UI::Xaml::Media::Imaging::WriteableBitmap m_preview{ nullptr };
        uint64_t m_previewSequence = 0;
        std::vector<uint32_t> m_previewPixels;
        winrt::event_token m_renderingToken {};                          // CompositionTarget::Rendering, só com a página visível
        bool m_videoActive = false;
        uint32_t m_shownFrames = 0;                                      // quadros mostrados desde o último Tick
        std::chrono::steady_clock::time_point m_fpsStart = std::chrono::steady_clock::now();

        // Tela cheia: um Popup por cima da janela inteira, com a janela no modo FullScreen.
        Microsoft::UI::Xaml::Controls::Primitives::Popup m_fullScreen{ nullptr };
        Microsoft::UI::Xaml::Controls::Grid m_fullScreenRoot{ nullptr };
        Microsoft::UI::Xaml::Controls::Image m_fullScreenImage{ nullptr };
        Microsoft::UI::Xaml::Controls::TextBlock m_fullScreenCaption{ nullptr };
        Microsoft::UI::Xaml::Controls::Button m_fullScreenExit{ nullptr };
        winrt::event_token m_xamlRootChangedToken {};
    };
}

namespace winrt::HardwareInfo::factory_implementation
{
    struct GpuPage : GpuPageT<GpuPage, implementation::GpuPage> {};
}
