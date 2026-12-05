#include "GpuCompute.h"

#include <dxgi1_2.h>

#include <cstring>
#include <cwchar>
#include <iterator>

// Bytecode do shaders/Mandelbrot.hlsl, gerado pelo fxc.exe durante o build (g_MandelbrotCS).
#include "MandelbrotCS.h"

#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3d11.lib")

using Microsoft::WRL::ComPtr;

namespace hw::detail
{
    std::wstring HResultText(HRESULT hr)
    {
        wchar_t text[16];
        swprintf_s(text, L"0x%08X", static_cast<unsigned>(hr));
        return text;
    }

    namespace
    {
        ComPtr<IDXGIAdapter1> FindAdapter(uint32_t luidLow, int32_t luidHigh, std::wstring& name, LUID& luid)
        {
            ComPtr<IDXGIFactory1> factory;
            if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))
                return nullptr;

            ComPtr<IDXGIAdapter1> candidate;
            for (UINT i = 0; factory->EnumAdapters1(i, &candidate) != DXGI_ERROR_NOT_FOUND; ++i)
            {
                DXGI_ADAPTER_DESC1 desc {};
                if (FAILED(candidate->GetDesc1(&desc)) || (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE))
                    continue;

                const bool any = luidLow == 0 && luidHigh == 0;
                if (any || (desc.AdapterLuid.LowPart == luidLow && desc.AdapterLuid.HighPart == luidHigh))
                {
                    name = desc.Description;
                    luid = desc.AdapterLuid;
                    return candidate;
                }
            }
            return nullptr;
        }
    }

    std::unique_ptr<ComputeDevice> ComputeDevice::Create(uint32_t luidLow, int32_t luidHigh,
                                                         uint32_t width, uint32_t height, std::wstring& error)
    {
        std::unique_ptr<ComputeDevice> gpu(new ComputeDevice());
        gpu->m_width = width;
        gpu->m_height = height;

        ComPtr<IDXGIAdapter1> adapter = FindAdapter(luidLow, luidHigh, gpu->m_name, gpu->m_luid);
        if (!adapter)
        {
            error = L"Adaptador não encontrado";
            return nullptr;
        }

        // Compute shader 5.0 exige feature level 11_0.
        const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0 };
        HRESULT hr = D3D11CreateDevice(adapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0,
            levels, static_cast<UINT>(std::size(levels)), D3D11_SDK_VERSION, &gpu->m_device, nullptr, &gpu->m_context);
        if (FAILED(hr))
        {
            error = L"Não foi possível criar o device Direct3D 11 (precisa de feature level 11_0): " + HResultText(hr);
            return nullptr;
        }

        hr = gpu->m_device->CreateComputeShader(g_MandelbrotCS, sizeof(g_MandelbrotCS), nullptr, &gpu->m_shader);

        D3D11_BUFFER_DESC constantsDesc {};
        constantsDesc.ByteWidth = sizeof(MandelbrotParams);
        constantsDesc.Usage = D3D11_USAGE_DEFAULT;
        constantsDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        if (SUCCEEDED(hr))
            hr = gpu->m_device->CreateBuffer(&constantsDesc, nullptr, &gpu->m_constants);

        // A imagem fica num buffer estruturado (um uint por pixel) que o shader escreve.
        D3D11_BUFFER_DESC outputDesc {};
        outputDesc.ByteWidth = width * height * sizeof(uint32_t);
        outputDesc.Usage = D3D11_USAGE_DEFAULT;
        outputDesc.BindFlags = D3D11_BIND_UNORDERED_ACCESS;
        outputDesc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        outputDesc.StructureByteStride = sizeof(uint32_t);
        if (SUCCEEDED(hr))
            hr = gpu->m_device->CreateBuffer(&outputDesc, nullptr, &gpu->m_output);

        // Cópia "staging": a única que a CPU pode mapear para leitura.
        D3D11_BUFFER_DESC stagingDesc = outputDesc;
        stagingDesc.Usage = D3D11_USAGE_STAGING;
        stagingDesc.BindFlags = 0;
        stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        if (SUCCEEDED(hr))
            hr = gpu->m_device->CreateBuffer(&stagingDesc, nullptr, &gpu->m_staging);

        D3D11_UNORDERED_ACCESS_VIEW_DESC viewDesc {};
        viewDesc.Format = DXGI_FORMAT_UNKNOWN;
        viewDesc.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
        viewDesc.Buffer.NumElements = width * height;
        if (SUCCEEDED(hr))
            hr = gpu->m_device->CreateUnorderedAccessView(gpu->m_output.Get(), &viewDesc, &gpu->m_outputView);

        if (FAILED(hr))
        {
            error = L"Falha ao criar os recursos da GPU: " + HResultText(hr);
            return nullptr;
        }

        ComPtr<ID3D11Device5> device5;
        if (SUCCEEDED(gpu->m_device.As(&device5)) && SUCCEEDED(gpu->m_context.As(&gpu->m_context4))
            && SUCCEEDED(device5->CreateFence(0, D3D11_FENCE_FLAG_NONE, IID_PPV_ARGS(&gpu->m_fence))))
        {
            gpu->m_fenceEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        }

        if (!gpu->m_fenceEvent)
        {
            gpu->m_fence.Reset();
            D3D11_QUERY_DESC queryDesc { D3D11_QUERY_EVENT, 0 };
            if (FAILED(gpu->m_device->CreateQuery(&queryDesc, &gpu->m_query)))
            {
                error = L"Falha ao criar a consulta de sincronização";
                return nullptr;
            }
        }

        // O estado do pipeline de compute fica gravado no contexto: basta configurar uma vez.
        ID3D11Buffer* constants = gpu->m_constants.Get();
        ID3D11UnorderedAccessView* view = gpu->m_outputView.Get();
        gpu->m_context->CSSetShader(gpu->m_shader.Get(), nullptr, 0);
        gpu->m_context->CSSetConstantBuffers(0, 1, &constants);
        gpu->m_context->CSSetUnorderedAccessViews(0, 1, &view, nullptr);
        return gpu;
    }

    ComputeDevice::~ComputeDevice()
    {
        if (m_fenceEvent)
            CloseHandle(m_fenceEvent);
    }

    void ComputeDevice::Dispatch(MandelbrotParams params, uint32_t firstGroup, uint32_t groups)
    {
        params.width = m_width;
        params.height = m_height;
        params.rowOffset = firstGroup * kMandelbrotGroupSize;
        m_context->UpdateSubresource(m_constants.Get(), 0, nullptr, &params, 0, 0);
        m_context->Dispatch((m_width + kMandelbrotGroupSize - 1) / kMandelbrotGroupSize, groups, 1);
    }

    void ComputeDevice::QueueReadback()
    {
        m_context->CopyResource(m_staging.Get(), m_output.Get());
    }

    bool ComputeDevice::Read(std::vector<uint32_t>& pixels)
    {
        D3D11_MAPPED_SUBRESOURCE mapped {};
        if (FAILED(m_context->Map(m_staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)))
            return false;

        pixels.resize(static_cast<size_t>(m_width) * m_height);
        std::memcpy(pixels.data(), mapped.pData, pixels.size() * sizeof(uint32_t));
        m_context->Unmap(m_staging.Get(), 0);
        return true;
    }

    bool ComputeDevice::Signal(uint64_t& ticket)
    {
        if (m_fence)
        {
            ticket = ++m_fenceValue;
            if (FAILED(m_context4->Signal(m_fence.Get(), ticket)))
                return false;
        }
        else
        {
            ticket = 0;
            m_context->End(m_query.Get());
        }

        m_context->Flush();
        return true;
    }

    bool ComputeDevice::WaitFor(uint64_t ticket)
    {
        if (m_fence)
        {
            if (m_fence->GetCompletedValue() >= ticket)
                return true;
            if (FAILED(m_fence->SetEventOnCompletion(ticket, m_fenceEvent)))
                return false;
            return WaitForSingleObject(m_fenceEvent, 10'000) == WAIT_OBJECT_0;
        }

        const ULONGLONG deadline = GetTickCount64() + 10'000;
        for (;;)
        {
            HRESULT hr = m_context->GetData(m_query.Get(), nullptr, 0, 0);
            if (hr == S_OK)
                return true;
            if (FAILED(hr) || GetTickCount64() > deadline)
                return false;
            SwitchToThread();
        }
    }

    HRESULT ComputeDevice::RemovedReason() const
    {
        return m_device->GetDeviceRemovedReason();
    }
}
