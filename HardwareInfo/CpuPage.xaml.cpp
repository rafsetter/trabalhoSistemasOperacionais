#include "pch.h"
#include "CpuPage.xaml.h"
#if __has_include("CpuPage.g.cpp")
#include "CpuPage.g.cpp"
#endif

#include "Ui.h"
#include <hwcore/Format.h>

using namespace winrt;
using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using namespace winrt::Microsoft::UI::Xaml::Controls::Primitives;
using namespace winrt::Microsoft::UI::Xaml::Media;

namespace
{
    constexpr size_t kHistorySeconds = 60;
    constexpr double kCoreTrackHeight = 90; // mesma altura do CoreBarTemplate

    // 1234567 -> "1.234.567"
    std::wstring Grouped(uint64_t value)
    {
        std::wstring digits = std::to_wstring(value);
        for (int i = static_cast<int>(digits.size()) - 3; i > 0; i -= 3)
            digits.insert(static_cast<size_t>(i), 1, L'.');
        return digits;
    }
}

namespace winrt::HardwareInfo::implementation
{
    void CpuPage::Init(AppState& state)
    {
        m_state = &state;
        auto const& cpu = state.cpu;

        // Logo do fabricante (arquivos em Assets\ ao lado do .exe).
        if (cpu.vendorName == L"Intel")
            VendorLogo().Source(Imaging::BitmapImage(ui::AppFileUri(L"Assets\\intel.png")));
        else if (cpu.vendorName == L"AMD")
            VendorLogo().Source(Imaging::BitmapImage(ui::AppFileUri(L"Assets\\amd.png")));

        BrandText().Text(ui::OrDash(cpu.brand));
        SummaryText().Text(std::format(L"{}  ·  {}  ·  {} núcleos / {} threads",
            cpu.vendorName.empty() ? cpu.vendor : cpu.vendorName, cpu.architecture, cpu.physicalCores, cpu.logicalProcessors));

        LoadDescription().Text(std::format(
            L"Cria {} threads (uma por processador lógico) que procuram números primos alternando "
            L"trabalho e descanso. O ciclo é ajustado continuamente para que o uso da CPU fique "
            L"próximo da porcentagem escolhida.", cpu.logicalProcessors));
        LoadSlider().Value(state.loadGenerator.TargetPercent());
        CompensateSwitch().IsOn(state.loadGenerator.CompensateBackground());

        BuildCores();
        BuildDetails();

        for (auto const& cache : cpu.caches)
        {
            std::wstring value = hw::DescribeCache(cache);
            if (cache.lineSize)
                value += std::format(L"  ·  linha {} B", cache.lineSize);
            ui::AddRow(CacheRows(), std::format(L"L{} {}", cache.level, hw::CacheTypeName(cache.type)), value, 150);
        }
        if (cpu.caches.empty())
            ui::AddRow(CacheRows(), L"Caches", L"Não disponível", 150);

        for (auto const& name : cpu.instructionSets)
        {
            auto chip = ui::Chip(name);
            if (auto flag = hw::FindCpuidChip(cpu, name))
                ToolTipService::SetToolTip(chip, box_value(std::format(L"{}: {}", flag->name, flag->description)));
            InstructionChips().Children().Append(chip);
        }

        for (auto const& reg : cpu.cpuid)
            for (auto const& flag : reg.flags)
            {
                if (!flag.cataloged)
                {
                    ++m_cpuidUnknown;
                    continue;
                }
                ++m_cpuidTotal;
                m_cpuidSupported += flag.supported ? 1 : 0;
            }
        std::wstring summary = std::format(
            L"Esta CPU tem {} dos {} recursos catalogados no CPUID ({} registradores).",
            m_cpuidSupported, m_cpuidTotal, cpu.cpuid.size());
        if (m_cpuidUnknown)
            summary += std::format(L" Mais {} bits ligados que não estão no catálogo.", m_cpuidUnknown);
        CpuidSummary().Text(summary);
    }

    winrt::fire_and_forget CpuPage::OnCpuidDictionaryClick(IInspectable const&, RoutedEventArgs const&)
    {
        auto strong = get_strong();
        if (m_cpuidGroups.empty())
            BuildCpuidDictionary();
        CpuidDialog().XamlRoot(XamlRoot());
        co_await CpuidDialog().ShowAsync();
    }

    void CpuPage::BuildCpuidDictionary()
    {
        auto const& cpu = m_state->cpu;
        CpuidHypervisorNote().Visibility(cpu.hypervisorPresent ? Visibility::Visible : Visibility::Collapsed);

        auto groupTemplate = Resources().Lookup(box_value(L"CpuidGroupTemplate")).as<DataTemplate>();
        auto flagTemplate = Resources().Lookup(box_value(L"CpuidFlagTemplate")).as<DataTemplate>();
        auto highlight = ui::Resource(L"SubtleFillColorSecondaryBrush").try_as<Brush>();

        for (auto const& reg : cpu.cpuid)
        {
            const std::wstring label = hw::CpuidRegisterLabel(reg);

            // StackPanel { Grid { TextBlock(rótulo), TextBlock(valor) }, TextBlock(título) }
            auto header = groupTemplate.LoadContent().as<StackPanel>();
            auto top = header.Children().GetAt(0).as<Grid>();
            top.Children().GetAt(0).as<TextBlock>().Text(label);
            top.Children().GetAt(1).as<TextBlock>().Text(reg.available
                ? std::format(L"{} = 0x{:08X}", reg.registerName, reg.value)
                : std::wstring(L"leaf não implementado nesta CPU"));
            header.Children().GetAt(1).as<TextBlock>().Text(reg.title);
            CpuidList().Children().Append(header);

            CpuidGroup group{ header, {} };
            for (auto const& flag : reg.flags)
            {
                // Grid { bit, nome, descrição, Border { fabricante }, ícone de check }
                auto row = flagTemplate.LoadContent().as<Grid>();
                row.Children().GetAt(0).as<TextBlock>().Text(std::format(L"bit {}", flag.bit));
                row.Children().GetAt(1).as<TextBlock>().Text(flag.name);
                row.Children().GetAt(2).as<TextBlock>().Text(flag.description);
                const wchar_t* vendor = flag.cataloged ? hw::CpuidVendorLabel(flag.vendor) : L"não catalogado";
                row.Children().GetAt(3).as<Border>().Child().as<TextBlock>().Text(vendor);
                if (flag.supported)
                {
                    row.Children().GetAt(4).Visibility(Visibility::Visible);
                    if (highlight)
                        row.Background(highlight);
                }
                else
                {
                    row.Opacity(0.4);
                }
                CpuidList().Children().Append(row);
                group.rows.push_back({ row, std::format(L"{} {} {} {} {}", flag.name, flag.description, vendor, label, reg.title),
                                       flag.vendor, flag.cataloged });
            }
            m_cpuidGroups.push_back(std::move(group));
        }
        FilterCpuidDictionary();
    }

    void CpuPage::OnCpuidSearchChanged(IInspectable const&, TextChangedEventArgs const&)
    {
        FilterCpuidDictionary();
    }

    void CpuPage::OnCpuidVendorChanged(IInspectable const&, SelectionChangedEventArgs const&)
    {
        FilterCpuidDictionary();
    }

    void CpuPage::FilterCpuidDictionary()
    {
        // Também é chamado pelo ComboBox durante o InitializeComponent, antes de montar a lista.
        if (m_cpuidGroups.empty())
            return;

        const std::wstring query{ CpuidSearch().Text() };
        const int vendorFilter = CpuidVendorFilter().SelectedIndex();   // 0 todos, 1 comuns, 2 Intel, 3 AMD, 4 não catalogados
        auto vendorMatches = [&](CpuidRow const& row)
        {
            switch (vendorFilter)
            {
                case 1: return row.cataloged && row.vendor == hw::CpuidVendor::Both;
                case 2: return row.cataloged && row.vendor == hw::CpuidVendor::Intel;
                case 3: return row.cataloged && row.vendor == hw::CpuidVendor::Amd;
                case 4: return !row.cataloged;
                default: return true;
            }
        };
        const bool filtering = !query.empty() || vendorFilter > 0;

        // Busca sem diferenciar maiúsculas nem acentos ("virtualizacao" acha "virtualização").
        auto matches = [&](std::wstring const& text)
        {
            if (query.empty())
                return true;
            return FindNLSStringEx(LOCALE_NAME_USER_DEFAULT,
                FIND_FROMSTART | LINGUISTIC_IGNORECASE | LINGUISTIC_IGNOREDIACRITIC,
                text.c_str(), static_cast<int>(text.size()),
                query.c_str(), static_cast<int>(query.size()),
                nullptr, nullptr, nullptr, 0) >= 0;
        };

        int found = 0;
        for (auto const& group : m_cpuidGroups)
        {
            bool any = false;
            for (auto const& row : group.rows)
            {
                const bool visible = vendorMatches(row) && matches(row.searchText);
                row.element.Visibility(visible ? Visibility::Visible : Visibility::Collapsed);
                any |= visible;
                found += visible ? 1 : 0;
            }
            // Sem filtro, mostra também os registradores sem bits (ex.: leaf não implementado).
            group.header.Visibility(any || !filtering ? Visibility::Visible : Visibility::Collapsed);
        }

        std::wstring count = std::format(L"{} de {} suportados", m_cpuidSupported, m_cpuidTotal);
        if (filtering)
            count += std::format(L"  ·  {} encontrados", found);
        CpuidCount().Text(count);
    }

    void CpuPage::BuildCores()
    {
        auto tmpl = Resources().Lookup(box_value(L"CoreBarTemplate")).as<DataTemplate>();
        for (int i = 0; i < m_state->cpu.logicalProcessors; ++i)
        {
            // StackPanel { Border(trilho) { Border(barra) }, TextBlock(%), TextBlock(nome) }
            auto item = tmpl.LoadContent().as<StackPanel>();
            auto track = item.Children().GetAt(0).as<Border>();
            item.Children().GetAt(2).as<TextBlock>().Text(std::format(L"CPU {}", i));
            m_coreBars.push_back(track.Child().as<Border>());
            m_coreLabels.push_back(item.Children().GetAt(1).as<TextBlock>());
            CoreGrid().Children().Append(item);
        }
    }

    void CpuPage::BuildDetails()
    {
        auto const& cpu = m_state->cpu;
        auto const& processors = m_state->smbios.processors;
        const hw::SmbiosProcessor* smbios = processors.empty() ? nullptr : &processors.front();
        auto rows = DetailRows();
        auto add = [&](std::wstring_view label, std::wstring_view value) { return ui::AddRow(rows, label, value, 150); };

        add(L"Fabricante", cpu.vendorName.empty() ? ui::OrDash(cpu.vendor) : std::format(L"{} (\"{}\")", cpu.vendorName, cpu.vendor));
        if (smbios)
        {
            std::wstring socket = smbios->socketType;
            if (!smbios->socketDesignation.empty() && smbios->socketDesignation != socket)
                socket += socket.empty() ? smbios->socketDesignation : L" (" + smbios->socketDesignation + L")";
            add(L"Soquete", ui::OrDash(socket));
        }
        add(L"Arquitetura", ui::OrDash(cpu.architecture));
        add(L"Família / Modelo", std::format(L"{:X}h / {:X}h  ·  Stepping {}", cpu.family, cpu.model, cpu.stepping));
        add(L"Núcleos / Threads", std::format(L"{} / {}", cpu.physicalCores, cpu.logicalProcessors));
        if (cpu.efficiencyCores > 0)
            add(L"Híbrida", std::format(L"{} P-cores + {} E-cores", cpu.performanceCores, cpu.efficiencyCores));
        add(L"Pacotes / NUMA", std::format(L"{} / {}", cpu.packages, cpu.numaNodes));
        add(L"Clock base", ui::Mhz(cpu.baseMhz));
        m_currentClock = add(L"Clock atual", L"—");
        if (smbios)
        {
            add(L"Clock máximo", ui::Mhz(smbios->maxSpeedMhz));
            add(L"Barramento", ui::Mhz(smbios->externalClockMhz));
            if (smbios->voltage > 0)
                add(L"Voltagem", std::format(L"{:.2f} V", smbios->voltage));
        }
        add(L"Virtualização", cpu.virtualizationSupported ? L"Suportada" : L"Não suportada");
        if (!cpu.hypervisorPresent)
            add(L"Hypervisor", L"Não detectado");
        else if (!cpu.hypervisorName.empty())
            add(L"Hypervisor", std::format(L"Ativo: {} (\"{}\")", cpu.hypervisorName, cpu.hypervisorVendor));
        else
            add(L"Hypervisor", std::format(L"Ativo: \"{}\"", cpu.hypervisorVendor));
    }

    void CpuPage::Tick(bool visible)
    {
        auto const& usage = m_state->cpuUsage;
        auto& load = m_state->loadGenerator;
        m_history.push_back(usage.totalPercent);
        m_targetHistory.push_back(load.TargetPercent());
        while (m_history.size() > kHistorySeconds)
            m_history.pop_front();
        while (m_targetHistory.size() > kHistorySeconds)
            m_targetHistory.pop_front();

        if (!visible)
            return;

        HeroUsage().Text(ui::Percent(usage.totalPercent));
        HeroClock().Text(usage.currentMhz > 0 ? std::format(L"{:.2f} GHz", usage.currentMhz / 1000.0) : L"—");
        m_currentClock.Value(ui::Mhz(usage.currentMhz));

        RealRow().Value(ui::Percent(usage.totalPercent, 1));
        DutyRow().Value(ui::Percent(load.AverageDutyPercent(), 1));
        ThreadsRow().Value(load.TargetPercent() > 0 ? std::to_wstring(load.ThreadCount()) : L"0 (parado)");
        PrimesRow().Value(Grouped(load.PrimesFound()));
        LargestRow().Value(load.LargestPrime() ? Grouped(load.LargestPrime()) : L"—");

        for (size_t i = 0; i < m_coreBars.size(); ++i)
        {
            const double pct = i < usage.perProcessorPercent.size() ? std::clamp(usage.perProcessorPercent[i], 0.0, 100.0) : 0.0;
            m_coreBars[i].Height(kCoreTrackHeight * pct / 100.0);
            m_coreLabels[i].Text(ui::Percent(pct));
        }

        DrawHistory();
    }

    void CpuPage::OnLoadChanged(IInspectable const&, RangeBaseValueChangedEventArgs const& e)
    {
        const int percent = static_cast<int>(std::lround(e.NewValue()));
        if (m_state)
            m_state->loadGenerator.SetTargetPercent(percent);
        TargetText().Text(std::format(L"{}%", percent));
        TargetRow().Value(std::format(L"{}%", percent));
    }

    void CpuPage::OnPresetClick(IInspectable const& sender, RoutedEventArgs const&)
    {
        LoadSlider().Value(_wtoi(unbox_value<hstring>(sender.as<Button>().Tag()).c_str()));
    }

    void CpuPage::OnCompensateToggled(IInspectable const&, RoutedEventArgs const&)
    {
        if (m_state)
            m_state->loadGenerator.SetCompensateBackground(CompensateSwitch().IsOn());
    }

    void CpuPage::OnChartSizeChanged(IInspectable const&, SizeChangedEventArgs const&)
    {
        DrawHistory();
    }

    void CpuPage::DrawHistory()
    {
        const double w = Chart().ActualWidth();
        const double h = Chart().ActualHeight();
        if (w <= 0 || h <= 0)
            return;

        // Os pontos mais recentes ficam à direita.
        const double step = w / static_cast<double>(kHistorySeconds - 1);
        const double start = w - step * static_cast<double>(m_history.empty() ? 0 : m_history.size() - 1);
        PointCollection line;
        PointCollection area;
        for (size_t i = 0; i < m_history.size(); ++i)
        {
            const float x = static_cast<float>(start + step * static_cast<double>(i));
            const float y = static_cast<float>(h * (1.0 - std::clamp(m_history[i], 0.0, 100.0) / 100.0));
            line.Append({ x, y });
            area.Append({ x, y });
        }
        if (m_history.size() >= 2)
        {
            area.Append({ static_cast<float>(w), static_cast<float>(h) });
            area.Append({ static_cast<float>(start), static_cast<float>(h) });
        }
        UsageLine().Points(line);
        UsageArea().Points(area);

        const int target = m_targetHistory.empty() ? 0 : m_targetHistory.back();
        const double y = h * (1.0 - target / 100.0);
        TargetLine().Visibility(target > 0 ? Visibility::Visible : Visibility::Collapsed);
        TargetLine().X2(w);
        TargetLine().Y1(y);
        TargetLine().Y2(y);
    }
}
