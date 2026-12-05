#pragma once

#include "MainWindow.g.h"
#include "Pages.h"

namespace winrt::HardwareInfo::implementation
{
    struct MainWindow : MainWindowT<MainWindow>
    {
        void InitializeComponent();
        void OnNavSelectionChanged(Microsoft::UI::Xaml::Controls::NavigationView const&,
                                   Microsoft::UI::Xaml::Controls::NavigationViewSelectionChangedEventArgs const&);

    private:
        struct PageSlot
        {
            Microsoft::UI::Xaml::UIElement element{ nullptr };
            ::HwPage* logic = nullptr; // aponta para dentro de "element"
        };

        void ConfigureAppWindow();
        void Navigate(size_t index);
        void OnTick();

        std::unique_ptr<AppState> m_state = std::make_unique<AppState>();
        std::vector<PageSlot> m_pages;
        size_t m_current = 0;
        Microsoft::UI::Dispatching::DispatcherQueueTimer m_timer{ nullptr };
    };
}

namespace winrt::HardwareInfo::factory_implementation
{
    struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow> {};
}
