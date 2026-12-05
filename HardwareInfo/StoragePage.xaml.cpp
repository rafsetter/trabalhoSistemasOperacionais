#include "pch.h"
#include "StoragePage.xaml.h"
#if __has_include("StoragePage.g.cpp")
#include "StoragePage.g.cpp"
#endif

#include "Ui.h"
#include <hwcore/Format.h>

using namespace winrt;
using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{
    // Linha de um volume: "Windows (C:\)", barra de uso e "x livres de y · NTFS".
    void AddVolumeRow(Panel const& rows, hw::Volume const& v)
    {
        auto row = ui::AddRow(rows, v.label.empty() ? v.root : std::format(L"{} ({})", v.label, v.root),
            std::format(L"{} livres de {}  ·  {}", hw::FormatBytes(v.freeBytes), hw::FormatBytes(v.totalBytes), ui::OrDash(v.fileSystem)));
        row.ValueWidth(260);
        const uint64_t used = v.totalBytes - v.freeBytes;
        row.Percent(v.totalBytes ? 100.0 * used / v.totalBytes : 0.0);
    }
}

namespace winrt::HardwareInfo::implementation
{
    void StoragePage::Init(AppState&)
    {
        const auto volumes = hw::QueryVolumes();
        std::vector<bool> shown(volumes.size(), false);

        for (auto const& disk : hw::QueryPhysicalDisks())
        {
            Live live;
            live.index = disk.index;

            auto rows = ui::Rows();
            ui::AddRow(rows, L"Barramento", ui::OrDash(disk.busType));
            ui::AddRow(rows, L"Tipo", ui::OrDash(disk.mediaType));
            ui::AddRow(rows, L"Capacidade", hw::FormatBytes(disk.sizeBytes));
            ui::AddRow(rows, L"Firmware", ui::OrDash(disk.firmware));
            ui::AddRow(rows, L"Removível", disk.removable ? L"Sim" : L"Não");
            if (disk.temperatureC >= 0)
                ui::AddRow(rows, L"Temperatura", std::format(L"{} °C", disk.temperatureC));
            live.activity = ui::AddRow(rows, L"Atividade");
            live.transfer = ui::AddRow(rows, L"Leitura / escrita");

            StackPanel body;
            body.Spacing(16);
            body.Children().Append(rows);

            auto volumeRows = ui::Rows();
            for (size_t i = 0; i < volumes.size(); ++i)
            {
                auto const& indices = volumes[i].diskIndices;
                if (std::find(indices.begin(), indices.end(), disk.index) == indices.end())
                    continue;
                AddVolumeRow(volumeRows, volumes[i]);
                shown[i] = true;
            }
            if (volumeRows.Children().Size() > 0)
            {
                body.Children().Append(ui::Text(L"VOLUMES", L"CaptionSecondaryStyle"));
                body.Children().Append(volumeRows);
            }

            const wchar_t* glyph = disk.removable ? L"\uE88E" : L"\uEDA2";
            DiskCards().Children().Append(ui::Card(glyph, std::format(L"Disco {}  ·  {}", disk.index, ui::OrDash(disk.model)), body));
            m_disks.push_back(live);
        }

        for (size_t i = 0; i < volumes.size(); ++i)
        {
            if (!shown[i])
            {
                AddVolumeRow(OtherVolumes(), volumes[i]);
                OtherVolumesCard().Visibility(Visibility::Visible);
            }
        }
    }

    void StoragePage::Tick(bool visible)
    {
        if (!visible)
            return;
        for (auto const& sample : m_monitor.Sample())
        {
            for (auto& live : m_disks)
            {
                if (live.index != sample.index)
                    continue;
                live.activity.Percent(sample.activePercent);
                live.activity.Value(ui::Percent(sample.activePercent));
                live.transfer.Value(std::format(L"{}/s  ·  {}/s",
                    hw::FormatBytes(static_cast<uint64_t>(sample.readBytesPerSec)),
                    hw::FormatBytes(static_cast<uint64_t>(sample.writeBytesPerSec))));
            }
        }
    }
}
