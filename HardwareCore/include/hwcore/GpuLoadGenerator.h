#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace hw
{
    struct GpuLoadStats
    {
        std::wstring adapterName;     // adaptador onde a carga está rodando
        std::wstring error;           // vazio se está tudo certo
        bool running = false;         // device criado e alvo > 0
        bool usesFence = false;       // espera com ID3D11Fence (senão, consulta D3D11_QUERY_EVENT)
        double dutyPercent = 0.0;     // fração do ciclo em que a GPU está recebendo trabalho
        double measuredPercent = -1;  // uso do adaptador segundo os contadores "GPU Engine" (-1 = sem dado)
        double batchMs = 0.0;         // duração média de um lote (dispatch + espera)
        uint32_t rowsPerBatch = 0;    // linhas da imagem calculadas por lote (ajustado sozinho)
        uint64_t frames = 0;          // imagens completas calculadas
        uint64_t pixels = 0;          // pixels calculados no total
        double zoomLog10 = 0.0;       // zoom = 10^zoomLog10 (passa do limite do double, por isso o log)
        uint64_t seriesIterations = 0; // iterações iniciais feitas uma vez só, na CPU, para todos os pixels
        uint32_t maxIterations = 0;   // limite de iterações por pixel na GPU, depois das da CPU
    };

    // Gera carga artificial de GPU calculando o fractal de Mandelbrot num compute shader
    // (Direct3D 11, shader model 5.0) e dando zoom contínuo e sem fim nele (ver o comentário do shader).
    //
    // Mesma ideia do CpuLoadGenerator: em cada ciclo de ~16,7 ms (60 por segundo) a GPU recebe lotes de
    // trabalho durante uma fração do tempo e fica ociosa no resto. Cada lote calcula
    // algumas linhas da imagem e o tamanho do lote se ajusta para durar ~4 ms, longe
    // do limite de 2 s do TDR (o Windows reinicia o driver se a GPU travar por mais que isso).
    //
    // Arquivos: shaders/Mandelbrot.hlsl (o shader), GpuCompute.cpp (Direct3D) e
    // GpuLoadGenerator.cpp (esta lógica de ciclo e controle).
    //
    // Com a compensação ligada, uma thread de controle lê o uso real do adaptador a cada
    // 500 ms e corrige a fração para que o uso TOTAL (nosso + outros programas) fique no alvo.
    class GpuLoadGenerator
    {
    public:
        GpuLoadGenerator();
        ~GpuLoadGenerator();

        GpuLoadGenerator(const GpuLoadGenerator&) = delete;
        GpuLoadGenerator& operator=(const GpuLoadGenerator&) = delete;

        // Adaptador pelo LUID (GpuInfo::luidLow/luidHigh). 0/0 = adaptador padrão do sistema.
        void SetAdapter(uint32_t luidLow, int32_t luidHigh);

        // 0..100. As threads são criadas na primeira vez que o alvo passa de 0.
        void SetTargetPercent(int percent);
        int TargetPercent() const;

        void SetCompensateBackground(bool enabled);
        bool CompensateBackground() const;

        // Liga a cópia das imagens para a CPU (~60 por segundo), usada pela prévia em vídeo.
        // Desligado por padrão para não gastar banda à toa quando ninguém está olhando.
        void SetPreviewEnabled(bool enabled);

        GpuLoadStats Stats() const;

        // Tamanho da imagem calculada (padrão 1920 x 1080). Trocar recria o device, como SetAdapter.
        void SetResolution(uint32_t width, uint32_t height);

        // Pega a última imagem calculada (pixels BGRA de 32 bits, alfa 255), trocando o conteúdo
        // de "pixels" com o buffer interno. Devolve false se não há imagem mais nova que
        // "sequence"; se houver, atualiza "sequence".
        bool TakePreview(uint64_t& sequence, std::vector<uint32_t>& pixels, uint32_t& width, uint32_t& height);

        void Stop();

    private:
        struct Impl;
        std::unique_ptr<Impl> m_impl;
    };
}
