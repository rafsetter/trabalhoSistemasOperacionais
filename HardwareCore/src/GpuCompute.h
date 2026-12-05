#pragma once

// Parte "burocrática" do Direct3D 11 usada pelo GpuLoadGenerator: escolher o adaptador,
// criar o device, os buffers e o shader, enfileirar dispatches e esperar a GPU terminar.
// Não faz parte da API pública.

#include <windows.h>
#include <d3d11_4.h>
#include <wrl/client.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace hw::detail
{
    // Tem que bater com [numthreads(16, 16, 1)] em shaders/Mandelbrot.hlsl.
    constexpr uint32_t kMandelbrotGroupSize = 16;

    // Tem que bater com MAX_ORBIT em shaders/Mandelbrot.hlsl.
    constexpr uint32_t kMaxOrbit = 32;

    // Mesmo layout do cbuffer Params em shaders/Mandelbrot.hlsl (os comentários estão lá).
    struct MandelbrotParams
    {
        float epsilonPerPixel[2] = {};
        float deltaPerPixel = 0.0f;
        float colorOffset = 0.0f;
        uint32_t maxIter = 0;
        uint32_t width = 0;
        uint32_t height = 0;
        uint32_t rowOffset = 0;
        uint32_t orbitStart = 0;
        uint32_t preperiod = 0;
        uint32_t orbitLength = 0;
        uint32_t pad = 0;
        float orbit[kMaxOrbit][4] = {};   // z(n) em [n][0] e [n][1]
    };
    static_assert(sizeof(MandelbrotParams) == 48 + 16 * kMaxOrbit, "cbuffer usa blocos de 16 bytes");

    std::wstring HResultText(HRESULT hr);

    // Um device D3D11 num adaptador específico, com o shader do Mandelbrot pronto para uso.
    class ComputeDevice
    {
    public:
        // luidLow/luidHigh = 0/0 escolhe o primeiro adaptador de hardware (o padrão do sistema).
        static std::unique_ptr<ComputeDevice> Create(uint32_t luidLow, int32_t luidHigh,
                                                     uint32_t width, uint32_t height, std::wstring& error);
        ~ComputeDevice();

        ComputeDevice(const ComputeDevice&) = delete;
        ComputeDevice& operator=(const ComputeDevice&) = delete;

        const std::wstring& AdapterName() const { return m_name; }
        LUID Luid() const { return m_luid; }
        uint32_t Width() const { return m_width; }
        uint32_t Height() const { return m_height; }

        // Com fence (D3D 11.4) a espera bloqueia a thread sem gastar CPU e dá para deixar
        // vários lotes na fila; sem fence, só uma consulta de evento verificada em loop.
        bool UsesFence() const { return m_fence != nullptr; }

        // Enfileira o cálculo de "groups" faixas de 16 linhas a partir da faixa "firstGroup"
        // (a última faixa pode ficar incompleta se a altura não for múltipla de 16).
        void Dispatch(MandelbrotParams params, uint32_t firstGroup, uint32_t groups);

        // Enfileira a cópia da imagem para um buffer que a CPU consegue ler.
        void QueueReadback();

        // Lê a imagem copiada pelo último QueueReadback (chamar só depois de esperar o lote).
        bool Read(std::vector<uint32_t>& pixels);

        // Marca o fim de um lote, manda a fila para a GPU e devolve um "ticket" para esperar.
        bool Signal(uint64_t& ticket);

        // Bloqueia até a GPU terminar o lote do ticket (no máximo 10 s).
        bool WaitFor(uint64_t ticket);

        // Motivo de a GPU ter sido "removida" (ex.: driver reiniciado pelo TDR); S_OK se não foi.
        HRESULT RemovedReason() const;

    private:
        ComputeDevice() = default;

        std::wstring m_name;
        LUID m_luid {};
        uint32_t m_width = 0;
        uint32_t m_height = 0;

        Microsoft::WRL::ComPtr<ID3D11Device> m_device;
        Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_context;
        Microsoft::WRL::ComPtr<ID3D11ComputeShader> m_shader;
        Microsoft::WRL::ComPtr<ID3D11Buffer> m_constants;
        Microsoft::WRL::ComPtr<ID3D11Buffer> m_output;
        Microsoft::WRL::ComPtr<ID3D11Buffer> m_staging;
        Microsoft::WRL::ComPtr<ID3D11UnorderedAccessView> m_outputView;

        Microsoft::WRL::ComPtr<ID3D11DeviceContext4> m_context4;
        Microsoft::WRL::ComPtr<ID3D11Fence> m_fence;
        HANDLE m_fenceEvent = nullptr;
        uint64_t m_fenceValue = 0;
        Microsoft::WRL::ComPtr<ID3D11Query> m_query;
    };
}
