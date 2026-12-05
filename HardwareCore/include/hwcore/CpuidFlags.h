#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace hw
{
    // A instrução CPUID recebe um "leaf" (função) em EAX, às vezes um subleaf em ECX,
    // e devolve 4 registradores (EAX, EBX, ECX, EDX). Em vários leafs cada bit
    // desses registradores indica se o processador tem um recurso.

    // Quais fabricantes documentam/implementam o bit.
    enum class CpuidVendor { Both, Intel, Amd };

    // Um bit de recurso de um registrador.
    struct CpuidFlag
    {
        int bit = 0;
        const wchar_t* name = L"";          // nome usado nos manuais Intel/AMD ("SSE4_2", "VMX")
        const wchar_t* description = L"";
        const wchar_t* chip = nullptr;      // rótulo no card "Conjuntos de instruções" (nullptr = não aparece)
        CpuidVendor vendor = CpuidVendor::Both;
        bool cataloged = true;              // false = bit ligado que não está no catálogo
        bool supported = false;
    };

    // Um registrador de um leaf/subleaf com todos os bits catalogados.
    struct CpuidRegister
    {
        uint32_t leaf = 0;
        uint32_t subleaf = 0;
        bool hasSubleaf = false;
        const wchar_t* registerName = L"";  // "EAX", "EBX", "ECX" ou "EDX"
        const wchar_t* title = L"";         // "Recursos básicos"
        bool available = false;             // false se a CPU não implementa esse leaf
        uint32_t value = 0;                 // valor bruto devolvido no registrador
        std::vector<CpuidFlag> flags;
    };

    // Executa CPUID em todos os leafs do catálogo e marca quais bits estão ligados.
    std::vector<CpuidRegister> QueryCpuidRegisters();

    // "Intel e AMD", "Intel", "AMD"
    const wchar_t* CpuidVendorLabel(CpuidVendor vendor);

    // "CPUID 07h.0 · EBX", "CPUID 80000001h · ECX"
    std::wstring CpuidRegisterLabel(const CpuidRegister& reg);
}
