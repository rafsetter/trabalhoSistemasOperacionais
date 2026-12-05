#include "pch.h"
#include "MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include "CpuPage.xaml.h"
#include "GpuPage.xaml.h"
#include "MemoryPage.xaml.h"
#include "MotherboardPage.xaml.h"
#include "NetworkPage.xaml.h"
#include "StoragePage.xaml.h"
#include "SystemPage.xaml.h"
#include "Ui.h"

using namespace winrt;
using namespace winrt::Microsoft::UI::Windowing;
using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace winrt::HardwareInfo::implementation
{
    namespace
    {
        template <typename T>
        std::pair<UIElement, ::HwPage*> CreatePage()
        {
            auto page = make<T>();
            return { page, get_self<T>(page) };
        }

        // Mesma ordem dos itens do menu em MainWindow.xaml.
        using PageFactory = std::pair<UIElement, ::HwPage*> (*)();
        constexpr PageFactory kPageFactories[] = {
            &CreatePage<CpuPage>,
            &CreatePage<MotherboardPage>,
            &CreatePage<MemoryPage>,
            &CreatePage<GpuPage>,
            &CreatePage<StoragePage>,
            &CreatePage<NetworkPage>,
            &CreatePage<SystemPage>,
        };
    }

    void MainWindow::InitializeComponent()
    {
        MainWindowT::InitializeComponent();

        m_pages.resize(std::size(kPageFactories));
        TitleIcon().Source(Media::Imaging::BitmapImage(ui::AppFileUri(L"Assets\\HardwareInfo.ico")));
        ExtendsContentIntoTitleBar(true);
        SetTitleBar(AppTitleBar());
        ConfigureAppWindow();

        // "--page N" abre direto na página N (útil para testes e capturas de tela).
        uint32_t initial = 0;
        int argc = 0;
        if (wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc))
        {
            for (int i = 1; i + 1 < argc; ++i)
            {
                if (std::wstring_view(argv[i]) == L"--page")
                    initial = static_cast<uint32_t>(_wtoi(argv[i + 1]));
            }
            LocalFree(argv);
        }
        Nav().SelectedItem(Nav().MenuItems().GetAt((std::min)(static_cast<uint32_t>(initial), Nav().MenuItems().Size() - 1u)));

        m_timer = DispatcherQueue().CreateTimer();
        m_timer.Interval(std::chrono::seconds(1));
        m_timer.Tick([this](auto const&, auto const&) { OnTick(); });
        m_timer.Start();

        Closed([this](auto const&, WindowEventArgs const&)
        {
            m_timer.Stop();
            m_state->loadGenerator.Stop();
        });
    }

    void MainWindow::ConfigureAppWindow()
    {
        auto appWindow = AppWindow();
        appWindow.SetIcon(ui::AppFile(L"Assets\\HardwareInfo.ico"));
        appWindow.TitleBar().PreferredHeightOption(TitleBarHeightOption::Tall);

        // Tamanho inicial ~1280x860 (ajustado ao DPI e à tela), centralizada.
        const double scale = GetDpiForSystem() / 96.0;
        auto area = DisplayArea::GetFromWindowId(appWindow.Id(), DisplayAreaFallback::Primary).WorkArea();
        const int width = std::min(static_cast<int>(1280 * scale), area.Width * 9 / 10);
        const int height = std::min(static_cast<int>(860 * scale), area.Height * 9 / 10);
        appWindow.MoveAndResize({ area.X + (area.Width - width) / 2, area.Y + (area.Height - height) / 2, width, height });
    }

    void MainWindow::OnNavSelectionChanged(NavigationView const&, NavigationViewSelectionChangedEventArgs const& args)
    {
        uint32_t index = 0;
        if (Nav().MenuItems().IndexOf(args.SelectedItem(), index))
            Navigate(index);
    }

    void MainWindow::Navigate(size_t index)
    {
        if (index >= m_pages.size())
            return;
        auto& slot = m_pages[index];
        if (!slot.element)
        {
            std::tie(slot.element, slot.logic) = kPageFactories[index]();
            slot.logic->Init(*m_state);
        }
        m_current = index;
        PageHost().Content(slot.element);
        slot.logic->Tick(true);
    }

    void MainWindow::OnTick()
    {
        m_state->cpuUsage = m_state->cpuMonitor.Sample();
        for (size_t i = 0; i < m_pages.size(); ++i)
        {
            if (m_pages[i].logic)
                m_pages[i].logic->Tick(i == m_current);
        }
    }
}
