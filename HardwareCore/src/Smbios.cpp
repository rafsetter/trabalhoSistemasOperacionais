#include "hwcore/Smbios.h"
#include "hwcore/Format.h"
#include "Internal.h"

#include <cstring>
#include <string>

namespace hw
{
    namespace
    {
        // Cabeçalho que o Windows coloca antes da tabela SMBIOS em GetSystemFirmwareTable('RSMB').
        struct RawSmbiosData
        {
            BYTE Used20CallingMethod;
            BYTE MajorVersion;
            BYTE MinorVersion;
            BYTE DmiRevision;
            DWORD Length;
            BYTE Data[1];
        };

        // Uma estrutura SMBIOS: área formatada (campos fixos) + lista de strings.
        class Structure
        {
        public:
            Structure(const BYTE* data, std::vector<std::string> strings)
                : m_data(data), m_strings(std::move(strings))
            {
            }

            BYTE Type() const { return m_data[0]; }
            BYTE Length() const { return m_data[1]; }

            BYTE Byte(size_t offset) const
            {
                return offset < Length() ? m_data[offset] : 0;
            }

            WORD Word(size_t offset) const
            {
                WORD value = 0;
                if (offset + sizeof(value) <= Length())
                    memcpy(&value, m_data + offset, sizeof(value));
                return value;
            }

            DWORD DWord(size_t offset) const
            {
                DWORD value = 0;
                if (offset + sizeof(value) <= Length())
                    memcpy(&value, m_data + offset, sizeof(value));
                return value;
            }

            uint64_t QWord(size_t offset) const
            {
                uint64_t value = 0;
                if (offset + sizeof(value) <= Length())
                    memcpy(&value, m_data + offset, sizeof(value));
                return value;
            }

            // Campos de texto guardam um índice (base 1) na lista de strings.
            std::wstring String(size_t offset) const
            {
                BYTE index = Byte(offset);
                if (index == 0 || index > m_strings.size())
                    return {};
                return Trim(FromAnsi(m_strings[index - 1]));
            }

        private:
            const BYTE* m_data;
            std::vector<std::string> m_strings;
        };

        const wchar_t* MemoryTypeName(BYTE type)
        {
            switch (type)
            {
                case 0x0F: return L"SDRAM";
                case 0x12: return L"DDR";
                case 0x13: return L"DDR2";
                case 0x14: return L"DDR2 FB-DIMM";
                case 0x18: return L"DDR3";
                case 0x1A: return L"DDR4";
                case 0x1B: return L"LPDDR";
                case 0x1C: return L"LPDDR2";
                case 0x1D: return L"LPDDR3";
                case 0x1E: return L"LPDDR4";
                case 0x20: return L"HBM";
                case 0x21: return L"HBM2";
                case 0x22: return L"DDR5";
                case 0x23: return L"LPDDR5";
                case 0x24: return L"HBM3";
                default:   return L"Desconhecido";
            }
        }

        const wchar_t* FormFactorName(BYTE formFactor)
        {
            switch (formFactor)
            {
                case 0x03: return L"SIMM";
                case 0x08: return L"DIP";
                case 0x09: return L"DIMM";
                case 0x0B: return L"Soldada na placa";
                case 0x0C: return L"RIMM";
                case 0x0D: return L"SODIMM";
                case 0x0F: return L"FB-DIMM";
                case 0x10: return L"Die";
                default:   return L"Outro";
            }
        }

        // Campo "Processor Upgrade" (tabela 7.5.5 da especificação SMBIOS).
        std::wstring SocketTypeName(BYTE upgrade)
        {
            static const wchar_t* names[] =
            {
                nullptr, L"Outro", L"Desconhecido", L"Daughter Board", L"ZIF Socket", L"Replaceable Piggy Back",
                L"Nenhum", L"LIF Socket", L"Slot 1", L"Slot 2", L"370-pin socket", L"Slot A", L"Slot M",
                L"Socket 423", L"Socket A (462)", L"Socket 478", L"Socket 754", L"Socket 940", L"Socket 939",
                L"Socket mPGA604", L"Socket LGA771", L"Socket LGA775", L"Socket S1", L"Socket AM2",
                L"Socket F (1207)", L"Socket LGA1366", L"Socket G34", L"Socket AM3", L"Socket C32",
                L"Socket LGA1156", L"Socket LGA1567", L"Socket PGA988A", L"Socket BGA1288", L"Socket rPGA988B",
                L"Socket BGA1023", L"Socket BGA1224", L"Socket LGA1155", L"Socket LGA1356", L"Socket LGA2011",
                L"Socket FS1", L"Socket FS2", L"Socket FM1", L"Socket FM2", L"Socket LGA2011-3",
                L"Socket LGA1356-3", L"Socket LGA1150", L"Socket BGA1168", L"Socket BGA1234", L"Socket BGA1364",
                L"Socket AM4", L"Socket LGA1151", L"Socket BGA1356", L"Socket BGA1440", L"Socket BGA1515",
                L"Socket LGA3647-1", L"Socket SP3", L"Socket SP3r2", L"Socket LGA2066", L"Socket BGA1392",
                L"Socket BGA1510", L"Socket BGA1528", L"Socket LGA4189", L"Socket LGA1200", L"Socket LGA4677",
                L"Socket LGA1700", L"Socket BGA1744", L"Socket BGA1781", L"Socket BGA1211", L"Socket BGA2422",
                L"Socket LGA1211", L"Socket LGA2422", L"Socket LGA5773", L"Socket BGA5773", L"Socket AM5",
                L"Socket SP5", L"Socket SP6", L"Socket BGA883", L"Socket BGA1190", L"Socket BGA4129",
                L"Socket LGA4710", L"Socket LGA7529",
            };

            if (upgrade < std::size(names) && names[upgrade])
                return names[upgrade];

            return L"Desconhecido";
        }

        // Alguns fabricantes gravam só o código JEDEC (ex.: "80CE000080CE") no lugar do nome.
        std::wstring DecodeMemoryManufacturer(const std::wstring& text)
        {
            struct JedecVendor { const wchar_t* code; const wchar_t* name; };
            static const JedecVendor vendors[] =
            {
                { L"80CE", L"Samsung" }, { L"80AD", L"SK Hynix" }, { L"802C", L"Micron" },
                { L"859B", L"Crucial" }, { L"0198", L"Kingston" }, { L"04CD", L"G.Skill" },
                { L"029E", L"Corsair" }, { L"04F1", L"TeamGroup" }, { L"8551", L"Qimonda" },
                { L"0194", L"Patriot" }, { L"014F", L"Transcend" }, { L"059B", L"Crucial" },
                { L"0B03", L"Kingmax" }, { L"80C1", L"Infineon" },
            };

            for (const auto& vendor : vendors)
            {
                if (_wcsnicmp(text.c_str(), vendor.code, 4) == 0)
                    return vendor.name;
            }

            return text;
        }

        void ParseProcessor(const Structure& s, SmbiosData& data)
        {
            // Bit 6 do status = socket ocupado.
            if ((s.Byte(0x18) & 0x40) == 0)
                return;

            SmbiosProcessor cpu;
            cpu.socketDesignation = s.String(0x04);
            cpu.manufacturer = s.String(0x07);
            cpu.version = s.String(0x10);
            cpu.externalClockMhz = s.Word(0x12);
            cpu.maxSpeedMhz = s.Word(0x14);
            cpu.currentSpeedMhz = s.Word(0x16);
            cpu.socketType = SocketTypeName(s.Byte(0x19));

            BYTE voltage = s.Byte(0x11);
            if (voltage & 0x80)
                cpu.voltage = (voltage & 0x7F) / 10.0;
            else if (voltage & 0x01)
                cpu.voltage = 5.0;
            else if (voltage & 0x02)
                cpu.voltage = 3.3;
            else if (voltage & 0x04)
                cpu.voltage = 2.9;

            cpu.coreCount = s.Byte(0x23);
            cpu.threadCount = s.Byte(0x25);
            if (cpu.coreCount == 0xFF)
                cpu.coreCount = s.Word(0x2A);
            if (cpu.threadCount == 0xFF)
                cpu.threadCount = s.Word(0x2E);

            data.processors.push_back(cpu);
        }

        void ParseMemoryArray(const Structure& s, SmbiosData& data)
        {
            // Uso 0x03 = memória do sistema (ignora cache, vídeo, flash...).
            if (s.Byte(0x05) != 0x03)
                return;

            data.memorySlots += s.Word(0x0D);

            DWORD maxKb = s.DWord(0x07);
            if (maxKb == 0x80000000)
                data.maxMemoryBytes += s.QWord(0x0F);
            else
                data.maxMemoryBytes += static_cast<uint64_t>(maxKb) * 1024;
        }

        void ParseMemoryDevice(const Structure& s, SmbiosData& data)
        {
            WORD size = s.Word(0x0C);
            if (size == 0 || size == 0xFFFF)
                return; // slot vazio ou tamanho desconhecido

            MemoryModule module;

            if (size == 0x7FFF)
                module.sizeBytes = static_cast<uint64_t>(s.DWord(0x1C) & 0x7FFFFFFF) * 1024 * 1024;
            else if (size & 0x8000)
                module.sizeBytes = static_cast<uint64_t>(size & 0x7FFF) * 1024;
            else
                module.sizeBytes = static_cast<uint64_t>(size) * 1024 * 1024;

            module.formFactor = FormFactorName(s.Byte(0x0E));
            module.deviceLocator = s.String(0x10);
            module.bankLocator = s.String(0x11);
            module.type = MemoryTypeName(s.Byte(0x12));
            module.manufacturer = DecodeMemoryManufacturer(s.String(0x17));
            module.partNumber = s.String(0x1A);
            module.rank = s.Byte(0x1B) & 0x0F;

            module.speedMTs = s.Word(0x15);
            if (module.speedMTs == 0xFFFF)
                module.speedMTs = s.DWord(0x54);

            module.configuredSpeedMTs = s.Word(0x20);
            if (module.configuredSpeedMTs == 0xFFFF)
                module.configuredSpeedMTs = s.DWord(0x58);

            module.configuredVoltageMv = s.Word(0x26);

            data.memoryModules.push_back(module);
        }
    }

    SmbiosData QuerySmbios()
    {
        SmbiosData data;

        constexpr DWORD kRsmb = 'RSMB';

        UINT size = GetSystemFirmwareTable(kRsmb, 0, nullptr, 0);
        if (size == 0)
            return data;

        std::vector<BYTE> buffer(size);
        if (GetSystemFirmwareTable(kRsmb, 0, buffer.data(), size) != size)
            return data;

        const auto* raw = reinterpret_cast<const RawSmbiosData*>(buffer.data());
        data.available = true;
        data.majorVersion = raw->MajorVersion;
        data.minorVersion = raw->MinorVersion;

        const BYTE* bufferEnd = buffer.data() + buffer.size();
        const BYTE* end = raw->Data + raw->Length;
        if (end > bufferEnd)
            end = bufferEnd;

        const BYTE* p = raw->Data;

        while (p + 4 <= end)
        {
            BYTE type = p[0];
            BYTE length = p[1];

            if (length < 4 || p + length > end)
                break;

            // Strings ficam logo após a área formatada, terminadas por "\0\0".
            std::vector<std::string> strings;
            const BYTE* s = p + length;

            while (s < end && *s != 0)
            {
                const char* text = reinterpret_cast<const char*>(s);
                size_t textLength = strnlen(text, static_cast<size_t>(end - s));
                strings.emplace_back(text, textLength);
                s += textLength + 1;
            }

            const BYTE* next = strings.empty() ? s + 2 : s + 1;

            Structure structure(p, std::move(strings));

            switch (type)
            {
                case 0:
                    data.bios.vendor = structure.String(0x04);
                    data.bios.version = structure.String(0x05);
                    data.bios.releaseDate = structure.String(0x08);
                    break;

                case 1:
                    data.system.manufacturer = structure.String(0x04);
                    data.system.product = structure.String(0x05);
                    data.system.family = structure.String(0x1A);
                    break;

                case 2:
                    data.board.manufacturer = structure.String(0x04);
                    data.board.product = structure.String(0x05);
                    data.board.version = structure.String(0x06);
                    break;

                case 4:
                    ParseProcessor(structure, data);
                    break;

                case 16:
                    ParseMemoryArray(structure, data);
                    break;

                case 17:
                    ParseMemoryDevice(structure, data);
                    break;

                default:
                    break;
            }

            if (type == 127) // fim da tabela
                break;

            p = next;
        }

        return data;
    }
}
