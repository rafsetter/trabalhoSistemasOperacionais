#include "hwcore/GpuLoadGenerator.h"
#include "hwcore/GpuInfo.h"
#include "GpuCompute.h"
#include "Internal.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <complex>
#include <mutex>
#include <numbers>
#include <thread>

// Só a lógica do gerador (ciclo de trabalho/descanso, controle e animação).
// O Direct3D fica em GpuCompute.cpp e o shader em shaders/Mandelbrot.hlsl.

namespace hw
{
    namespace
    {
        using detail::ComputeDevice;
        using detail::MandelbrotParams;

        // Ciclo trabalho+descanso. Curto (60 por segundo, como um monitor) para cada ciclo
        // entregar pelo menos uma imagem e a animação não andar aos trancos.
        constexpr double kCycleSeconds = 1.0 / 60.0;
        constexpr double kAccountingWindowSeconds = 1.0;

        // Duração desejada de um lote. O TDR do Windows reinicia o driver se um
        // comando passar de 2 s, então lotes curtos também evitam travar a tela.
        constexpr double kBatchSeconds = 0.004;

        constexpr DWORD kControlPeriodMs = 500;
        constexpr double kControlGain = 0.3;

        // A imagem é calculada em faixas de 16 linhas (o tamanho do grupo do shader).
        constexpr uint32_t kBandRows = detail::kMandelbrotGroupSize;
        constexpr uint32_t kDefaultWidth = 1920;
        constexpr uint32_t kDefaultHeight = 1080;

        // Cópia para a tela: no máximo ~60 imagens por segundo (com folga para o relógio).
        constexpr double kPreviewIntervalSeconds = 1.0 / 75.0;

        // Zoom infinito por perturbação. Referências (as mesmas do shaders/Mandelbrot.hlsl):
        //   [W1] Wikipedia, "Plotting algorithms for the Mandelbrot set", seção
        //        "Perturbation theory and series approximation" (notação z, ε, δ, A usada aqui).
        //        https://en.wikipedia.org/wiki/Plotting_algorithms_for_the_Mandelbrot_set
        //   [W2] Wikipedia, "Misiurewicz point", seção "Other points" (c = M23,2).
        //        https://en.wikipedia.org/wiki/Misiurewicz_point
        //   [M1] K. I. Martin, "Superfractalthing Maths" (2013).
        //        https://web.archive.org/web/20160408070057/http://superfractalthing.co.nf/sft_maths.pdf
        //   [H1] C. Heiland-Allen, "Deep zoom theory and practice" (2021), seção "Rescaling"
        //        (mantissa + expoente separado, "floatexp").
        //        https://mathr.co.uk/blog/2021-05-14_deep_zoom_theory_and_practice.html
        //
        // Centro do zoom: o ponto de Misiurewicz c = -0,77568377... + 0,13646737...i, listado em
        // [W2] como M23,2, no "vale dos cavalos-marinhos". A órbita dele (0, c, c²+c, ...) cai num
        // ponto fixo depois de 24 passos e fica lá para sempre; por isso a vizinhança se repete
        // em qualquer escala (uma espiral dupla) e dá para dar zoom sem fim.
        // Os algarismos a mais foram obtidos refinando o valor de [W2] pelo método de Newton na
        // equação z(25) = z(24), com 60 algarismos (biblioteca mpmath do Python).
        constexpr double kCenterX = -0.77568376800905379747;
        constexpr double kCenterY = 0.13646736829469012473;
        constexpr uint32_t kPreperiod = 24;
        constexpr uint32_t kPeriod = 1;
        static_assert(kPreperiod + kPeriod <= detail::kMaxOrbit);

        constexpr double kStartHeight = 3.0;          // a imagem inicial cobre 3 unidades na vertical
        constexpr double kZoomPerSecond = 0.3;        // zoom = e^(0,3·t): dobra a cada ~2,3 s
        constexpr double kSeriesLimitLog2 = -34.0;    // usa a série enquanto |ε| < 2^-34 (escolha própria; ver BeginImage)
        constexpr double kPaletteIterations = 50.0;   // a paleta do shader se repete a cada 50 iterações
        constexpr uint32_t kExtraIterations = 500;    // folga para os detalhes depois que o pixel se afasta do centro
        double NowSeconds()
        {
            static const double frequency = []
            {
                LARGE_INTEGER f;
                QueryPerformanceFrequency(&f);
                return static_cast<double>(f.QuadPart);
            }();

            LARGE_INTEGER counter;
            QueryPerformanceCounter(&counter);
            return static_cast<double>(counter.QuadPart) / frequency;
        }

        // Órbita de referência z(n) do centro [W1]: z(0) = 0, z(n+1) = z(n)² + c, em double.
        // As 24 primeiras posições e depois o ponto fixo (período 1: z(25) = z(24) e assim por diante).
        struct Reference
        {
            std::complex<double> orbit[kPreperiod + kPeriod];
            double growthLog2 = 0.0;   // log2 de quanto uma diferença cresce por iteração no ciclo

            Reference()
            {
                const std::complex<double> c(kCenterX, kCenterY);
                std::complex<double> z = 0.0;
                std::complex<double> multiplier = 1.0;
                for (uint32_t n = 0; n < kPreperiod + kPeriod; ++n)
                {
                    orbit[n] = z;
                    if (n >= kPreperiod)
                        multiplier *= 2.0 * z;   // multiplicador do ciclo λ = Π 2·z(n); |λ| > 1 = repulsor [W2]
                    z = z * z + c;
                }
                growthLog2 = std::log2(std::abs(multiplier)) / kPeriod;
            }

            static uint32_t Index(uint64_t n)
            {
                return n < kPreperiod ? static_cast<uint32_t>(n)
                                      : kPreperiod + static_cast<uint32_t>((n - kPreperiod) % kPeriod);
            }
        };

        const Reference& TheReference()
        {
            static const Reference reference;
            return reference;
        }

        // Série de [W1][M1], só o primeiro termo: ε(n) ≈ A(n)·δ, com A(1) = 1 e
        //     A(n+1) = 2·z(n)·A(n) + 1
        // A depende só da referência, então a CPU calcula uma vez para todos os pixels e o
        // shader começa direto na iteração N. A(n) passa de 10^308 (o limite do double) no
        // zoom profundo, então fica como mantissa·2^expoente ("floatexp" de [H1]).
        struct Series
        {
            uint64_t n = 0;
            std::complex<double> mantissa = 0.0;
            int64_t exponent = 0;

            double Log2() const
            {
                const double size = std::abs(mantissa);
                return size > 0.0 ? std::log2(size) + static_cast<double>(exponent) : -INFINITY;
            }

            Series Next() const
            {
                Series next;
                next.n = n + 1;
                const double one = exponent < 1100 ? std::ldexp(1.0, -static_cast<int>(exponent)) : 0.0;
                next.mantissa = 2.0 * TheReference().orbit[Reference::Index(n)] * mantissa + one;   // A(n+1) [W1]
                next.exponent = exponent;

                // Normaliza a mantissa para perto de 1 e passa o resto para o expoente.
                const double size = std::max(std::abs(next.mantissa.real()), std::abs(next.mantissa.imag()));
                if (size > 0.0)
                {
                    int shift = 0;
                    std::frexp(size, &shift);
                    next.mantissa *= std::ldexp(1.0, -shift);
                    next.exponent += shift;
                }
                return next;
            }
        };

        // Progresso da imagem atual e tamanho dos lotes (recomeça a cada device).
        struct ImageProgress
        {
            MandelbrotParams params;
            Series series;                    // avança junto com o zoom
            uint32_t bands = 0;               // faixas de 16 linhas na imagem
            uint32_t band = 0;                // próxima faixa da imagem atual
            uint32_t bandsPerBatch = 1;
            double secondsPerBand = 0.0;      // média móvel medida
        };
        // Lote enviado para a GPU e ainda não confirmado.
        struct Batch
        {
            uint64_t ticket = 0;
            double submitted = 0.0;
            uint32_t bands = 0;
            bool preview = false;             // termina com a cópia da imagem para a CPU
        };
    }

    struct GpuLoadGenerator::Impl
    {
        std::atomic<int> targetPercent { 0 };
        std::atomic<bool> compensate { true };
        std::atomic<bool> previewEnabled { false };
        std::atomic<double> offset { 0.0 };          // correção da thread de controle (pontos percentuais)

        std::atomic<uint32_t> wantedLuidLow { 0 };
        std::atomic<int32_t> wantedLuidHigh { 0 };
        std::atomic<uint32_t> wantedWidth { kDefaultWidth };
        std::atomic<uint32_t> wantedHeight { kDefaultHeight };
        std::atomic<uint64_t> configGeneration { 1 };  // muda a cada SetAdapter/SetResolution

        // Escritos pela thread de trabalho.
        std::atomic<bool> running { false };
        std::atomic<uint64_t> deviceSerial { 0 };    // muda a cada device criado
        std::atomic<uint32_t> luidLow { 0 };
        std::atomic<int32_t> luidHigh { 0 };
        std::atomic<double> dutyPercent { 0.0 };
        std::atomic<double> batchMs { 0.0 };
        std::atomic<uint32_t> rowsPerBatch { 0 };
        std::atomic<uint64_t> frames { 0 };
        std::atomic<uint64_t> pixels { 0 };
        std::atomic<double> zoomLog10 { 0.0 };
        std::atomic<uint64_t> seriesIterations { 0 };
        std::atomic<uint32_t> maxIterations { 0 };
        std::atomic<double> measuredPercent { -1.0 }; // escrito pela thread de controle

        mutable std::mutex infoMutex;                // protege os campos abaixo
        std::wstring adapterName;
        std::wstring error;
        bool usesFence = false;
        std::vector<uint32_t> preview;
        uint32_t previewWidth = 0;
        uint32_t previewHeight = 0;
        uint64_t previewSequence = 0;

        HANDLE stopEvent = nullptr;
        std::thread worker;
        std::thread controller;
        mutable std::mutex threadMutex;

        double zoomStart = NowSeconds();
        std::vector<uint32_t> readback;              // usado só pela thread de trabalho

        void Worker();
        void Controller();
        bool Submit(ComputeDevice& gpu, ImageProgress& image, bool wantPreview, Batch& batch);
        void Finish(ComputeDevice& gpu, ImageProgress& image, const Batch& batch, double elapsed);
        bool RunWorkPhase(ComputeDevice& gpu, ImageProgress& image, double busyUntil, double& lastPreview);
        void BeginImage(ImageProgress& image, uint32_t width, uint32_t height);
        void IdleFor(HANDLE timer, double seconds) const;
        double DutyFor(int target) const;
        void SetInfo(const std::wstring& name, const std::wstring& message, bool fence);
    };

    double GpuLoadGenerator::Impl::DutyFor(int target) const
    {
        if (target <= 0)
            return 0.0;
        if (target >= 100)
            return 100.0;
        if (!compensate.load(std::memory_order_relaxed))
            return target;

        return std::clamp(target + offset.load(std::memory_order_relaxed), 0.0, 100.0);
    }

    void GpuLoadGenerator::Impl::SetInfo(const std::wstring& name, const std::wstring& message, bool fence)
    {
        std::lock_guard lock(infoMutex);
        adapterName = name;
        error = message;
        usesFence = fence;
    }

    void GpuLoadGenerator::Impl::IdleFor(HANDLE timer, double seconds) const
    {
        if (timer)
        {
            LARGE_INTEGER dueTime;
            dueTime.QuadPart = -static_cast<LONGLONG>(seconds * 10'000'000.0);

            if (SetWaitableTimer(timer, &dueTime, 0, nullptr, nullptr, FALSE))
            {
                HANDLE handles[] = { timer, stopEvent };
                WaitForMultipleObjects(2, handles, FALSE, INFINITE);
                return;
            }
        }

        WaitForSingleObject(stopEvent, static_cast<DWORD>(seconds * 1000.0));
    }

    void GpuLoadGenerator::Impl::BeginImage(ImageProgress& image, uint32_t width, uint32_t height)
    {
        // O zoom depende do relógio, não de quantas imagens já foram feitas: assim a animação
        // tem a mesma velocidade em qualquer GPU. Tudo em log2, porque a escala de um pixel
        // passa de 10^-308 (o menor double) depois de ~40 minutos.
        const double lnZoom = kZoomPerSecond * (NowSeconds() - zoomStart);
        const double scaleLog2 = std::log2(kStartHeight / height) - lnZoom / std::numbers::ln2;

        // δ do pixel = s·u, com s = 2^scaleLog2 (tamanho de um pixel) e u em pixels.
        // [W1] diz que a série vale enquanto δ é "muito pequeno"; o limite usado aqui (o pixel
        // mais distante do centro com |A(N)·δ| < 2^-34) é uma escolha própria, testada contra
        // a conta exata em Python (mpmath).
        const double limit = kSeriesLimitLog2 - scaleLog2 - std::log2(0.5 * std::hypot(width, height));
        if (image.series.Log2() > limit)
            image.series = Series {};   // a imagem ficou maior: recomeça a série
        for (int steps = 0; steps < 1'000'000; ++steps)
        {
            Series next = image.series.Next();
            if (next.Log2() > limit)
                break;
            image.series = next;
        }

        // ε(N) = A(N)·δ = (A(N)·s)·u. O expoente somado fica perto de -45, então cabe num float.
        const Series& series = image.series;
        const std::complex<double> epsilonPerPixel = series.mantissa * std::exp2(static_cast<double>(series.exponent) + scaleLog2);

        MandelbrotParams& p = image.params;
        p.epsilonPerPixel[0] = static_cast<float>(epsilonPerPixel.real());
        p.epsilonPerPixel[1] = static_cast<float>(epsilonPerPixel.imag());
        p.deltaPerPixel = static_cast<float>(std::exp2(scaleLog2));   // vira 0 no zoom profundo: δ é desprezível perto de ε
        p.colorOffset = static_cast<float>(std::fmod(static_cast<double>(series.n), kPaletteIterations));
        p.orbitStart = Reference::Index(series.n);

        // Iterações até a diferença de 1 pixel crescer até ~1 e escapar, mais uma folga (estimativa própria).
        const double smallestLog2 = std::max(series.Log2() + scaleLog2, scaleLog2);
        p.maxIter = kExtraIterations + static_cast<uint32_t>(std::max(0.0, -smallestLog2 / TheReference().growthLog2));

        zoomLog10.store(lnZoom / std::numbers::ln10, std::memory_order_relaxed);
        seriesIterations.store(series.n, std::memory_order_relaxed);
        maxIterations.store(p.maxIter, std::memory_order_relaxed);
    }

    bool GpuLoadGenerator::Impl::Submit(ComputeDevice& gpu, ImageProgress& image, bool wantPreview, Batch& batch)
    {
        batch.submitted = NowSeconds();
        uint32_t remaining = image.bandsPerBatch;

        while (remaining > 0)
        {
            if (image.band == 0)
                BeginImage(image, gpu.Width(), gpu.Height());

            // Um dispatch = várias faixas seguidas da mesma imagem.
            const uint32_t count = std::min(remaining, image.bands - image.band);
            gpu.Dispatch(image.params, image.band, count);

            image.band += count;
            remaining -= count;
            batch.bands += count;

            if (image.band == image.bands)
            {
                image.band = 0;
                frames.fetch_add(1, std::memory_order_relaxed);

                // A cópia entra na fila logo após a última faixa, antes de começar a próxima imagem.
                if (wantPreview)
                {
                    gpu.QueueReadback();
                    batch.preview = true;
                    break;
                }
            }
        }

        return gpu.Signal(batch.ticket);
    }

    void GpuLoadGenerator::Impl::Finish(ComputeDevice& gpu, ImageProgress& image, const Batch& batch, double elapsed)
    {
        pixels.fetch_add(static_cast<uint64_t>(batch.bands) * kBandRows * gpu.Width(), std::memory_order_relaxed);

        // Ajusta o tamanho do próximo lote para durar ~kBatchSeconds.
        const double perBand = elapsed / batch.bands;
        image.secondsPerBand = image.secondsPerBand > 0.0 ? 0.7 * image.secondsPerBand + 0.3 * perBand : perBand;
        image.bandsPerBatch = std::clamp(static_cast<uint32_t>(std::lround(kBatchSeconds / image.secondsPerBand)), 1u, image.bands * 32);   // GPUs rápidas fazem várias imagens por lote

        const double previous = batchMs.load(std::memory_order_relaxed);
        batchMs.store(previous > 0.0 ? 0.8 * previous + 0.2 * elapsed * 1000.0 : elapsed * 1000.0, std::memory_order_relaxed);
        rowsPerBatch.store(image.bandsPerBatch * kBandRows, std::memory_order_relaxed);

        // Lê fora do mutex (até 33 MB em 4K) e só troca os vetores lá dentro.
        if (batch.preview && gpu.Read(readback))
        {
            std::lock_guard lock(infoMutex);
            preview.swap(readback);
            previewWidth = gpu.Width();
            previewHeight = gpu.Height();
            ++previewSequence;
        }
    }

    bool GpuLoadGenerator::Impl::RunWorkPhase(ComputeDevice& gpu, ImageProgress& image, double busyUntil, double& lastPreview)
    {
        // Com fence dá para deixar 2 lotes na fila: enquanto esperamos um, a GPU já tem o
        // próximo e não fica parada entre eles (sem isso, 100% vira ~93%).
        const size_t depth = gpu.UsesFence() ? 2 : 1;
        Batch queue[2];
        size_t queued = 0;
        double lastCompletion = NowSeconds();

        for (;;)
        {
            const double now = NowSeconds();
            const double expected = image.secondsPerBand * image.bandsPerBatch;
            const bool stopping = WaitForSingleObject(stopEvent, 0) != WAIT_TIMEOUT;

            while (!stopping && queued < depth && now + queued * expected < busyUntil)
            {
                // Só uma cópia na fila por vez: o buffer de leitura é um só.
                const bool previewPending = queued > 0 && queue[0].preview;
                const bool wantPreview = previewEnabled.load(std::memory_order_relaxed)
                    && !previewPending && now - lastPreview >= kPreviewIntervalSeconds;

                Batch& batch = queue[queued] = Batch {};
                if (!Submit(gpu, image, wantPreview, batch))
                    return false;
                if (batch.preview)
                    lastPreview = now;
                ++queued;
            }

            if (queued == 0)
                return true;

            if (!gpu.WaitFor(queue[0].ticket))
                return false;

            // Tempo de GPU do lote: desde que ela pôde começar (enviado e o anterior pronto) até terminar.
            const double done = NowSeconds();
            Finish(gpu, image, queue[0], done - std::max(queue[0].submitted, lastCompletion));
            lastCompletion = done;

            queue[0] = queue[1];
            --queued;
        }
    }

    void GpuLoadGenerator::Impl::Worker()
    {
        HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        if (!timer)
            timer = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);

        std::unique_ptr<ComputeDevice> gpu;
        ImageProgress image;
        uint64_t deviceGeneration = 0;
        uint64_t failedGeneration = 0;     // não tenta de novo até trocar o adaptador ou parar
        double lastPreview = 0.0;

        int currentTarget = -1;
        double busyTotal = 0.0;
        double idleTotal = 0.0;

        auto release = [&]
        {
            gpu.reset();
            running.store(false);
            dutyPercent.store(0.0, std::memory_order_relaxed);
        };

        while (WaitForSingleObject(stopEvent, 0) == WAIT_TIMEOUT)
        {
            int target = targetPercent.load(std::memory_order_relaxed);

            if (target != currentTarget)
            {
                currentTarget = target;
                busyTotal = idleTotal = 0.0;
            }

            if (target <= 0)
            {
                // Parado: libera o device para que uma GPU dedicada (Optimus) possa desligar.
                if (gpu)
                    release();
                failedGeneration = 0;
                WaitForSingleObject(stopEvent, 50);
                continue;
            }

            const uint64_t generation = configGeneration.load();
            if (!gpu || generation != deviceGeneration)
            {
                if (generation == failedGeneration)
                {
                    WaitForSingleObject(stopEvent, 100);
                    continue;
                }

                release();
                deviceGeneration = generation;

                std::wstring message;
                gpu = ComputeDevice::Create(wantedLuidLow.load(), wantedLuidHigh.load(), wantedWidth.load(), wantedHeight.load(), message);
                SetInfo(gpu ? gpu->AdapterName() : std::wstring(), message, gpu && gpu->UsesFence());

                if (!gpu)
                {
                    failedGeneration = generation;
                    continue;
                }

                luidLow.store(gpu->Luid().LowPart);
                luidHigh.store(gpu->Luid().HighPart);
                image = ImageProgress {};
                image.bands = (gpu->Height() + kBandRows - 1) / kBandRows;
                image.params.preperiod = kPreperiod;
                image.params.orbitLength = kPreperiod + kPeriod;
                for (uint32_t n = 0; n < kPreperiod + kPeriod; ++n)
                {
                    image.params.orbit[n][0] = static_cast<float>(TheReference().orbit[n].real());
                    image.params.orbit[n][1] = static_cast<float>(TheReference().orbit[n].imag());
                }
                offset.store(0.0);
                lastPreview = 0.0;
                busyTotal = idleTotal = 0.0;
                deviceSerial.fetch_add(1);
                running.store(true);
            }

            const double duty = DutyFor(target);
            dutyPercent.store(duty, std::memory_order_relaxed);

            if (duty < 0.5)
            {
                busyTotal = idleTotal = 0.0;
                IdleFor(timer, kCycleSeconds);
                continue;
            }

            // ---- Fase de trabalho: lotes até completar a fatia do ciclo ----
            const double start = NowSeconds();
            const bool ok = RunWorkPhase(*gpu, image, start + kCycleSeconds * duty / 100.0, lastPreview);
            const double now = NowSeconds();

            if (!ok)
            {
                HRESULT reason = gpu->RemovedReason();
                std::wstring message = FAILED(reason)
                    ? L"A GPU foi reiniciada pelo Windows (device removed " + detail::HResultText(reason) + L"). Pare e inicie de novo."
                    : L"Tempo esgotado esperando a GPU. Pare e inicie de novo.";

                SetInfo(gpu->AdapterName(), message, false);
                release();
                failedGeneration = deviceGeneration;
                continue;
            }

            busyTotal += now - start;

            if (duty >= 100.0)
                continue;

            // ---- Fase de descanso (mesma contabilidade do gerador de CPU) ----
            double idleWanted = busyTotal * (100.0 - duty) / duty - idleTotal;
            if (idleWanted > 0.0)
            {
                double idleStart = NowSeconds();
                IdleFor(timer, idleWanted);
                idleTotal += NowSeconds() - idleStart;
            }

            if (busyTotal + idleTotal > kAccountingWindowSeconds)
                busyTotal = idleTotal = 0.0;
        }

        release();
        if (timer)
            CloseHandle(timer);
    }

    void GpuLoadGenerator::Impl::Controller()
    {
        GpuMonitor monitor;
        int lastTarget = -1;
        uint64_t lastSerial = 0;

        while (WaitForSingleObject(stopEvent, kControlPeriodMs) == WAIT_TIMEOUT)
        {
            std::vector<GpuUsage> samples = monitor.Sample();
            const int target = targetPercent.load(std::memory_order_relaxed);
            const bool ready = running.load();
            const uint64_t serial = deviceSerial.load();

            double measured = -1.0;
            if (ready)
            {
                const uint32_t low = luidLow.load();
                const int32_t high = luidHigh.load();
                for (const GpuUsage& usage : samples)
                {
                    if (usage.luidLow == low && usage.luidHigh == high)
                        measured = usage.utilizationPercent;
                }
            }
            measuredPercent.store(measured, std::memory_order_relaxed);

            // A amostra logo após trocar o alvo ou o adaptador mistura o antes e o depois: descarta.
            const bool changed = target != lastTarget || serial != lastSerial;
            lastTarget = target;
            lastSerial = serial;

            if (changed || !ready || measured < 0.0 || target <= 0 || target >= 100 || !compensate.load(std::memory_order_relaxed))
                continue;

            const double difference = target - measured;
            const double value = offset.load(std::memory_order_relaxed) + kControlGain * difference;
            offset.store(std::clamp(value, -static_cast<double>(target), 100.0 - target), std::memory_order_relaxed);
        }
    }

    GpuLoadGenerator::GpuLoadGenerator()
        : m_impl(std::make_unique<Impl>())
    {
        m_impl->stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    }

    GpuLoadGenerator::~GpuLoadGenerator()
    {
        Stop();
        CloseHandle(m_impl->stopEvent);
    }

    void GpuLoadGenerator::SetAdapter(uint32_t luidLow, int32_t luidHigh)
    {
        if (m_impl->wantedLuidLow.load() == luidLow && m_impl->wantedLuidHigh.load() == luidHigh)
            return;

        m_impl->wantedLuidLow.store(luidLow);
        m_impl->wantedLuidHigh.store(luidHigh);
        m_impl->configGeneration.fetch_add(1);
    }

    void GpuLoadGenerator::SetResolution(uint32_t width, uint32_t height)
    {
        width = std::clamp(width, 64u, 7680u);
        height = std::clamp(height, 64u, 4320u);
        if (m_impl->wantedWidth.load() == width && m_impl->wantedHeight.load() == height)
            return;

        // O device é recriado com os buffers no tamanho novo, como na troca de adaptador.
        m_impl->wantedWidth.store(width);
        m_impl->wantedHeight.store(height);
        m_impl->configGeneration.fetch_add(1);
    }

    void GpuLoadGenerator::SetTargetPercent(int percent)
    {
        percent = std::clamp(percent, 0, 100);
        m_impl->targetPercent.store(percent, std::memory_order_relaxed);

        std::lock_guard lock(m_impl->threadMutex);
        if (percent > 0 && !m_impl->worker.joinable())
        {
            ResetEvent(m_impl->stopEvent);
            m_impl->worker = std::thread(&Impl::Worker, m_impl.get());
            m_impl->controller = std::thread(&Impl::Controller, m_impl.get());
        }
    }

    int GpuLoadGenerator::TargetPercent() const
    {
        return m_impl->targetPercent.load(std::memory_order_relaxed);
    }

    void GpuLoadGenerator::SetCompensateBackground(bool enabled)
    {
        m_impl->compensate.store(enabled, std::memory_order_relaxed);
    }

    bool GpuLoadGenerator::CompensateBackground() const
    {
        return m_impl->compensate.load(std::memory_order_relaxed);
    }

    void GpuLoadGenerator::SetPreviewEnabled(bool enabled)
    {
        m_impl->previewEnabled.store(enabled, std::memory_order_relaxed);
    }

    GpuLoadStats GpuLoadGenerator::Stats() const
    {
        GpuLoadStats stats;
        {
            std::lock_guard lock(m_impl->infoMutex);
            stats.adapterName = m_impl->adapterName;
            stats.error = m_impl->error;
            stats.usesFence = m_impl->usesFence;
        }

        stats.running = m_impl->running.load();
        stats.dutyPercent = m_impl->dutyPercent.load(std::memory_order_relaxed);
        stats.measuredPercent = m_impl->measuredPercent.load(std::memory_order_relaxed);
        stats.batchMs = m_impl->batchMs.load(std::memory_order_relaxed);
        stats.rowsPerBatch = m_impl->rowsPerBatch.load(std::memory_order_relaxed);
        stats.frames = m_impl->frames.load(std::memory_order_relaxed);
        stats.pixels = m_impl->pixels.load(std::memory_order_relaxed);
        stats.zoomLog10 = m_impl->zoomLog10.load(std::memory_order_relaxed);
        stats.seriesIterations = m_impl->seriesIterations.load(std::memory_order_relaxed);
        stats.maxIterations = m_impl->maxIterations.load(std::memory_order_relaxed);
        return stats;
    }

    bool GpuLoadGenerator::TakePreview(uint64_t& sequence, std::vector<uint32_t>& pixels, uint32_t& width, uint32_t& height)
    {
        std::lock_guard lock(m_impl->infoMutex);
        if (m_impl->previewSequence == sequence || m_impl->preview.empty())
            return false;

        // Troca em vez de copiar: em 4K são 33 MB, ~60 vezes por segundo. O vetor antigo de
        // "pixels" volta para o gerador e é reaproveitado na próxima leitura.
        sequence = m_impl->previewSequence;
        pixels.swap(m_impl->preview);
        m_impl->preview.clear();
        width = m_impl->previewWidth;
        height = m_impl->previewHeight;
        return true;
    }

    void GpuLoadGenerator::Stop()
    {
        std::lock_guard lock(m_impl->threadMutex);

        m_impl->targetPercent.store(0, std::memory_order_relaxed);
        SetEvent(m_impl->stopEvent);

        if (m_impl->worker.joinable())
            m_impl->worker.join();
        if (m_impl->controller.joinable())
            m_impl->controller.join();

        m_impl->measuredPercent.store(-1.0);
    }
}
