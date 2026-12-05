#pragma once

// Utilitários compartilhados entre os .cpp da biblioteca (não faz parte da API pública).

#include <windows.h>
#include <pdh.h>

#include <string>
#include <utility>
#include <vector>

namespace hw::detail
{
    // Buffer com as entradas de GetLogicalProcessorInformationEx para a relação pedida.
    std::vector<BYTE> QueryLogicalProcessorInfo(LOGICAL_PROCESSOR_RELATIONSHIP relationship);

    template <typename Fn>
    void ForEachProcessorEntry(const std::vector<BYTE>& buffer, Fn&& fn)
    {
        size_t offset = 0;
        while (offset < buffer.size())
        {
            const auto* entry = reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(buffer.data() + offset);
            if (entry->Size == 0)
                break;
            fn(*entry);
            offset += entry->Size;
        }
    }

    // Afinidade (grupo + máscara de 1 bit) de cada processador lógico ativo.
    std::vector<GROUP_AFFINITY> EnumerateLogicalProcessors();

    // Frequência base (MHz) e frequência atual reportada pelo gerenciador de energia.
    std::pair<ULONG, ULONG> QueryProcessorMhz();

    std::wstring ReadRegistryString(HKEY root, const wchar_t* subKey, const wchar_t* value);
    bool ReadRegistryDword(HKEY root, const wchar_t* subKey, const wchar_t* value, DWORD& result);

    // Lê todas as instâncias de um contador com curinga, ex.: "\GPU Engine(*)\Utilization Percentage".
    std::vector<std::pair<std::wstring, double>> ReadCounterArray(PDH_HCOUNTER counter);
}
