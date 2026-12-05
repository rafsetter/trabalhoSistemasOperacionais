#include "pch.h"
#include "GpuPage.xaml.h"
#if __has_include("GpuPage.g.cpp")
#include "GpuPage.g.cpp"
#endif

#include "Ui.h"
#include <hwcore/Format.h>
#include <winrt/Microsoft.UI.Content.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.System.h>

#include <cstring>

using namespace winrt;
using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using namespace winrt::Microsoft::UI::Xaml::Controls::Primitives;
using namespace winrt::Microsoft::UI::Xaml::Media::Imaging;
using namespace winrt::Microsoft::UI::Windowing;

namespace
{
    // 1234567 -> "1.234.567"
    std::wstring Grouped(uint64_t value)
    {
        std::wstring digits = std::to_wstring(value);
        for (int i = static_cast<int>(digits.size()) - 3; i > 0; i -= 3)
            digits.insert(static_cast<size_t>(i), 1, L'.');
        return digits;
    }

    std::wstring BigCount(uint64_t value)
    {
        if (value >= 1'000'000'000ull)
            return std::format(L"{:.2f} bilhões", value / 1e9);
        if (value >= 1'000'000ull)
            return std::format(L"{:.1f} milhões", value / 1e6);
        return Grouped(value);
    }

    // 10^45,3 -> "2,0 × 10^45" (o zoom passa do limite do double, por isso vem em log).
    std::wstring Zoom(double log10)
    {
        if (log10 < 6.0)
            return std::format(L"{:.0f}×", std::pow(10.0, log10));
        const double exponent = std::floor(log10);
        std::wstring mantissa = std::format(L"{:.1f}", std::pow(10.0, log10 - exponent));
        std::replace(mantissa.begin(), mantissa.end(), L'.', L',');
        return std::format(L"{} × 10^{:.0f}", mantissa, exponent);
    }
}

namespace winrt::HardwareInfo::implementation
{
    void GpuPage::Init(AppState& state)
    {
        m_state = &state;
        auto& load = state.gpuLoadGenerator;

        // Adaptadores para o gerador de carga. Começa pelo que tem mais VRAM
        // (num notebook híbrido, a placa dedicada).
        const auto gpus = hw::QueryGpus();
        int preferred = -1;
        uint64_t mostVram = 0;
        for (auto const& gpu : gpus)
        {
            if (gpu.software)
                continue;
            std::wstring label = ui::OrDash(gpu.name);
            if (gpu.dedicatedVideoMemory)
                label += L"  (" + hw::FormatBytes(gpu.dedicatedVideoMemory) + L")";
            AdapterCombo().Items().Append(box_value(hstring(label)));
            m_adapters.push_back({ gpu.luidLow, gpu.luidHigh });

            if (preferred < 0 || gpu.dedicatedVideoMemory > mostVram)
            {
                preferred = static_cast<int>(m_adapters.size()) - 1;
                mostVram = gpu.dedicatedVideoMemory;
            }
        }
        if (preferred < 0)
        {
            AdapterCombo().IsEnabled(false);
            GpuLoadSlider().IsEnabled(false);
            GpuStatusRow().Value(L"Nenhum adaptador de hardware encontrado");
        }
        else
        {
            AdapterCombo().SelectedIndex(preferred);
        }
        // Resoluções do monitor principal; começa pela que está em uso.
        hw::Resolution current;
        m_resolutions = hw::QueryResolutions(current);
        if (m_resolutions.empty())
            m_resolutions.push_back({ 1920, 1080 });
        int selected = 0;
        for (size_t i = 0; i < m_resolutions.size(); ++i)
        {
            auto const& r = m_resolutions[i];
            const bool isCurrent = r.width == current.width && r.height == current.height;
            ResolutionCombo().Items().Append(box_value(hstring(
                std::format(L"{} × {}{}", r.width, r.height, isCurrent ? L"  (atual)" : L""))));
            if (isCurrent)
                selected = static_cast<int>(i);
        }
        ResolutionCombo().SelectedIndex(selected);

        GpuLoadSlider().Value(load.TargetPercent());
        GpuCompensateSwitch().IsOn(load.CompensateBackground());

        m_preview = WriteableBitmap(1, 1);

        for (auto const& gpu : gpus)
        {
            Live live;
            live.luidLow = gpu.luidLow;
            live.luidHigh = gpu.luidHigh;
            live.dedicatedTotal = gpu.dedicatedVideoMemory;
            live.sharedTotal = gpu.sharedSystemMemory;

            StackPanel body;
            body.Spacing(16);

            // Uso ao vivo (o adaptador por software não tem contadores).
            if (!gpu.software)
            {
                auto usage = ui::Rows();
                live.utilization = ui::AddRow(usage, L"Utilização");
                if (gpu.dedicatedVideoMemory)
                    live.dedicated = ui::AddRow(usage, L"VRAM em uso");
                live.shared = ui::AddRow(usage, L"Memória compartilhada");
                live.engines = ui::AddRow(usage, L"Engines");
                body.Children().Append(usage);
            }

            auto info = ui::Rows();
            ui::AddRow(info, L"Fabricante", ui::OrDash(gpu.vendor));
            ui::AddRow(info, L"IDs PCI", std::format(L"VEN_{}  DEV_{}  SUBSYS_{}  REV_{}",
                ui::Hex(gpu.vendorId, 4), ui::Hex(gpu.deviceId, 4), ui::Hex(gpu.subSysId, 8), ui::Hex(gpu.revision, 2)));
            ui::AddRow(info, L"Memória dedicada (VRAM)", hw::FormatBytes(gpu.dedicatedVideoMemory));
            ui::AddRow(info, L"Memória do sistema dedicada", hw::FormatBytes(gpu.dedicatedSystemMemory));
            ui::AddRow(info, L"Memória compartilhada", hw::FormatBytes(gpu.sharedSystemMemory));
            ui::AddRow(info, L"Driver", ui::OrDash(gpu.driverVersion));
            ui::AddRow(info, L"Direct3D", gpu.featureLevel.empty() ? L"—" : L"Feature level " + gpu.featureLevel);
            if (gpu.software)
                ui::AddRow(info, L"Tipo", L"Renderizador por software");
            body.Children().Append(info);

            GpuCards().Children().Append(ui::Card(L"\uE7F4", ui::OrDash(gpu.name), body));
            m_gpus.push_back(live);
        }
        if (m_gpus.empty())
            NoGpuCard().Visibility(Visibility::Visible);

        for (auto const& d : hw::QueryDisplays())
        {
            auto info = ui::Rows();
            ui::AddRow(info, L"Resolução", std::format(L"{} × {}", d.width, d.height), 130);
            ui::AddRow(info, L"Atualização", d.refreshHz ? std::format(L"{} Hz", d.refreshHz) : L"—", 130);
            ui::AddRow(info, L"Cor", std::format(L"{} bits por pixel", d.bitsPerPixel), 130);
            ui::AddRow(info, L"Adaptador", ui::OrDash(d.adapterName), 130);
            std::wstring title = ui::OrDash(d.monitorName);
            if (d.primary)
                title += L"  (principal)";
            DisplayCards().Children().Append(ui::Card(L"\uE7FB", title, info));
            DisplaysHeader().Visibility(Visibility::Visible);
        }
    }

    void GpuPage::Tick(bool visible)
    {
        if (!visible)
            ExitFullScreen();
        SetVideoActive(visible);
        if (!visible)
            return;
        UpdateLoadInfo();

        const auto samples = m_monitor.Sample();
        for (auto& live : m_gpus)
        {
            auto it = std::find_if(samples.begin(), samples.end(), [&](hw::GpuUsage const& u)
            {
                return u.luidLow == live.luidLow && u.luidHigh == live.luidHigh;
            });
            if (it == samples.end() || !live.utilization)
                continue;

            live.utilization.Percent(it->utilizationPercent);
            live.utilization.Value(ui::Percent(it->utilizationPercent));
            if (live.dedicated)
            {
                live.dedicated.Percent(live.dedicatedTotal ? 100.0 * it->dedicatedUsedBytes / live.dedicatedTotal : 0.0);
                live.dedicated.Value(std::format(L"{} de {}", hw::FormatBytes(it->dedicatedUsedBytes), hw::FormatBytes(live.dedicatedTotal)));
            }
            live.shared.Percent(live.sharedTotal ? 100.0 * it->sharedUsedBytes / live.sharedTotal : 0.0);
            live.shared.Value(std::format(L"{} de {}", hw::FormatBytes(it->sharedUsedBytes), hw::FormatBytes(live.sharedTotal)));

            std::vector<std::wstring> engines;
            for (auto const& [name, pct] : it->engines)
            {
                if (!name.empty())
                    engines.push_back(std::format(L"{} {:.0f}%", name, pct));
            }
            live.engines.Value(engines.empty() ? L"—" : ui::Join(engines, L"   ·   "));
        }
    }

    void GpuPage::OnAdapterChanged(IInspectable const&, SelectionChangedEventArgs const&)
    {
        const int index = AdapterCombo().SelectedIndex();
        if (!m_state || index < 0 || index >= static_cast<int>(m_adapters.size()))
            return;
        m_state->gpuLoadGenerator.SetAdapter(m_adapters[index].luidLow, m_adapters[index].luidHigh);
        UpdateLoadInfo();
    }

    void GpuPage::OnGpuLoadChanged(IInspectable const&, RangeBaseValueChangedEventArgs const& args)
    {
        const int percent = static_cast<int>(args.NewValue() + 0.5);
        GpuTargetText().Text(std::to_wstring(percent) + L"%");
        if (!m_state)
            return;
        m_state->gpuLoadGenerator.SetTargetPercent(percent);
        UpdateLoadInfo();
    }

    void GpuPage::OnGpuPresetClick(IInspectable const& sender, RoutedEventArgs const&)
    {
        GpuLoadSlider().Value(_wtoi(unbox_value<hstring>(sender.as<Button>().Tag()).c_str()));
    }

    void GpuPage::OnGpuCompensateToggled(IInspectable const&, RoutedEventArgs const&)
    {
        if (m_state)
            m_state->gpuLoadGenerator.SetCompensateBackground(GpuCompensateSwitch().IsOn());
    }

    void GpuPage::OnResolutionChanged(IInspectable const&, SelectionChangedEventArgs const&)
    {
        const int index = ResolutionCombo().SelectedIndex();
        if (!m_state || index < 0 || index >= static_cast<int>(m_resolutions.size()))
            return;
        m_state->gpuLoadGenerator.SetResolution(m_resolutions[index].width, m_resolutions[index].height);
    }

    void GpuPage::OnFullScreenClick(IInspectable const&, RoutedEventArgs const&)
    {
        EnterFullScreen();
    }

    void GpuPage::OnPreviewDoubleTapped(IInspectable const&, Input::DoubleTappedRoutedEventArgs const&)
    {
        EnterFullScreen();
    }

    AppWindow GpuPage::WindowOfPage() const
    {
        // A página não conhece a MainWindow; o XamlRoot sabe em qual janela ela está.
        if (!XamlRoot())
            return nullptr;
        return AppWindow::GetFromWindowId(XamlRoot().ContentIslandEnvironment().AppWindowId());
    }

    void GpuPage::EnterFullScreen()
    {
        if (m_fullScreen && m_fullScreen.IsOpen())
            return;

        if (!m_fullScreen)
        {
            // Montado em código: um Popup fora da árvore do XAML se posiciona em relação à
            // janela, não à página, e fica por cima de tudo (inclusive do menu lateral).
            m_fullScreenImage = Image();
            m_fullScreenImage.Stretch(Media::Stretch::Uniform);
            m_fullScreenImage.DoubleTapped([this](auto&&, auto&&) { ExitFullScreen(); });

            m_fullScreenExit = Button();
            StackPanel exitContent;
            exitContent.Orientation(Orientation::Horizontal);
            exitContent.Spacing(8);
            FontIcon exitIcon;
            exitIcon.Glyph(L"\uE73F");
            exitIcon.FontSize(14);
            exitContent.Children().Append(exitIcon);
            TextBlock exitText;
            exitText.Text(L"Sair da tela cheia (Esc)");
            exitContent.Children().Append(exitText);
            m_fullScreenExit.Content(exitContent);
            m_fullScreenExit.HorizontalAlignment(HorizontalAlignment::Right);
            m_fullScreenExit.VerticalAlignment(VerticalAlignment::Top);
            m_fullScreenExit.Margin(ThicknessHelper::FromUniformLength(16));
            m_fullScreenExit.Click([this](auto&&, auto&&) { ExitFullScreen(); });

            m_fullScreenCaption = TextBlock();
            m_fullScreenCaption.Foreground(Media::SolidColorBrush(Microsoft::UI::Colors::White()));
            Border captionBox;
            captionBox.Child(m_fullScreenCaption);
            captionBox.Background(Media::SolidColorBrush(Microsoft::UI::ColorHelper::FromArgb(160, 0, 0, 0)));
            captionBox.CornerRadius(CornerRadiusHelper::FromUniformRadius(6));
            captionBox.Padding(ThicknessHelper::FromLengths(12, 6, 12, 6));
            captionBox.Margin(ThicknessHelper::FromUniformLength(16));
            captionBox.HorizontalAlignment(HorizontalAlignment::Left);
            captionBox.VerticalAlignment(VerticalAlignment::Bottom);
            captionBox.IsHitTestVisible(false);

            m_fullScreenRoot = Grid();
            m_fullScreenRoot.Background(Media::SolidColorBrush(Microsoft::UI::Colors::Black()));
            m_fullScreenRoot.RequestedTheme(ElementTheme::Dark);
            m_fullScreenRoot.Children().Append(m_fullScreenImage);
            m_fullScreenRoot.Children().Append(captionBox);
            m_fullScreenRoot.Children().Append(m_fullScreenExit);
            m_fullScreenRoot.KeyDown([this](auto&&, Input::KeyRoutedEventArgs const& args)
            {
                if (args.Key() == Windows::System::VirtualKey::Escape)
                {
                    args.Handled(true);
                    ExitFullScreen();
                }
            });

            m_fullScreen = Popup();
            m_fullScreen.Child(m_fullScreenRoot);
        }

        m_fullScreen.XamlRoot(XamlRoot());
        m_fullScreenImage.Source(m_preview);
        FitFullScreen();
        m_xamlRootChangedToken = XamlRoot().Changed([this](auto&&, auto&&) { FitFullScreen(); });
        m_fullScreen.IsOpen(true);

        if (auto window = WindowOfPage())
            window.SetPresenter(AppWindowPresenterKind::FullScreen);

        // Com o foco num controle do Popup, o Esc chega no KeyDown dele.
        m_fullScreenExit.Focus(FocusState::Programmatic);
        UpdateLoadInfo();
    }

    void GpuPage::ExitFullScreen()
    {
        if (!m_fullScreen || !m_fullScreen.IsOpen())
            return;
        m_fullScreen.IsOpen(false);
        if (XamlRoot())
            XamlRoot().Changed(m_xamlRootChangedToken);
        if (auto window = WindowOfPage())
            window.SetPresenter(AppWindowPresenterKind::Overlapped);
    }

    void GpuPage::FitFullScreen()
    {
        if (!m_fullScreenRoot || !XamlRoot())
            return;
        const auto size = XamlRoot().Size();
        m_fullScreenRoot.Width(size.Width);
        m_fullScreenRoot.Height(size.Height);
    }

    void GpuPage::UpdateLoadInfo()
    {
        if (!m_state)
            return;
        auto& load = m_state->gpuLoadGenerator;
        const auto s = load.Stats();
        const int target = load.TargetPercent();

        GpuTargetRow().Percent(target);
        GpuTargetRow().Value(std::format(L"{}%", target));

        if (s.measuredPercent >= 0)
        {
            GpuRealRow().Percent(s.measuredPercent);
            GpuRealRow().Value(ui::Percent(s.measuredPercent));
        }
        else
        {
            GpuRealRow().Percent(0);
            GpuRealRow().Value(L"—");
        }

        if (s.running)
        {
            GpuDutyRow().Value(std::format(L"{:.0f}% do tempo enviando trabalho", s.dutyPercent));
            GpuBatchRow().Value(std::format(L"{:.1f} ms  ({} linhas por lote)", s.batchMs, s.rowsPerBatch));
            GpuZoomRow().Value(std::format(L"{}  ·  {} iterações adiantadas pela CPU + até {} por pixel na GPU",
                Zoom(s.zoomLog10), Grouped(s.seriesIterations), Grouped(s.maxIterations)));
            GpuSyncRow().Value(s.usesFence ? L"ID3D11Fence (evento do kernel, sem girar a CPU)"
                                           : L"D3D11_QUERY_EVENT (consulta periódica)");
        }
        else
        {
            GpuDutyRow().Value(L"—");
            GpuBatchRow().Value(L"—");
            GpuZoomRow().Value(L"—");
            GpuSyncRow().Value(L"—");
        }
        GpuFramesRow().Value(Grouped(s.frames));
        GpuPixelsRow().Value(BigCount(s.pixels));

        if (!s.error.empty())
            GpuStatusRow().Value(L"Erro: " + s.error);
        else if (s.running)
            GpuStatusRow().Value(L"Rodando em " + ui::OrDash(s.adapterName));
        else if (!m_adapters.empty())
            GpuStatusRow().Value(L"Parado");

        const auto now = std::chrono::steady_clock::now();
        const double seconds = std::chrono::duration<double>(now - m_fpsStart).count();
        if (m_previewSequence && seconds > 0.0)
        {
            PreviewCaption().Text(m_shownFrames
                ? std::format(L"Ao vivo: {:.0f} quadros/s vindos da GPU ({}×{})", m_shownFrames / seconds, m_preview.PixelWidth(), m_preview.PixelHeight())
                : std::wstring(L"Pausado (última imagem calculada)"));
        }
        if (m_fullScreen && m_fullScreen.IsOpen())
        {
            m_fullScreenCaption.Text(std::format(L"Alvo {}%  ·  uso real {}  ·  {:.0f} quadros/s  ·  {}×{}  ·  zoom {}",
                target, s.measuredPercent >= 0 ? ui::Percent(s.measuredPercent) : std::wstring(L"—"),
                seconds > 0.0 ? m_shownFrames / seconds : 0.0, m_preview.PixelWidth(), m_preview.PixelHeight(),
                s.running ? Zoom(s.zoomLog10) : std::wstring(L"—")));
        }
        m_shownFrames = 0;
        m_fpsStart = now;
    }

    void GpuPage::SetVideoActive(bool active)
    {
        if (!m_state || m_videoActive == active)
            return;
        m_videoActive = active;
        m_state->gpuLoadGenerator.SetPreviewEnabled(active);

        // Rendering dispara uma vez por quadro desenhado pelo XAML (a taxa do monitor).
        if (active)
            m_renderingToken = Media::CompositionTarget::Rendering({ this, &GpuPage::OnRendering });
        else
            Media::CompositionTarget::Rendering(m_renderingToken);
    }

    void GpuPage::OnRendering(IInspectable const&, IInspectable const&)
    {
        UpdatePreview();
    }

    void GpuPage::UpdatePreview()
    {
        if (!m_state)
            return;

        // Só copia quando a GPU entregou uma imagem nova.
        uint64_t sequence = m_previewSequence;
        uint32_t width = 0, height = 0;
        if (!m_state->gpuLoadGenerator.TakePreview(sequence, m_previewPixels, width, height) || !width || !height)
            return;

        const bool first = m_preview.PixelWidth() != static_cast<int>(width) || m_preview.PixelHeight() != static_cast<int>(height);
        if (first)
        {
            m_preview = WriteableBitmap(width, height);
            PreviewImage().Source(m_preview);
            if (m_fullScreenImage)
                m_fullScreenImage.Source(m_preview);
        }
        auto buffer = m_preview.PixelBuffer();
        std::memcpy(buffer.data(), m_previewPixels.data(),
            std::min<size_t>(buffer.Length(), m_previewPixels.size() * sizeof(uint32_t)));
        m_preview.Invalidate();
        m_previewSequence = sequence;
        ++m_shownFrames;
    }
}
