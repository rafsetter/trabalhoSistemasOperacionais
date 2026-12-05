// Compute shader do gerador de carga da GPU: calcula o fractal de Mandelbrot.
//
// Compilado durante o build pelo fxc.exe (item FxCompile no HardwareCore.vcxproj) para
// shader model 5.0; o bytecode vira um array em bin\obj\<config>\MandelbrotCS.h, que o
// GpuCompute.cpp inclui. Cada thread da GPU calcula um pixel; cada grupo, um bloco 16x16.
//
// Referências (a notação das variáveis segue [W1]):
//   [W1] Wikipedia, "Plotting algorithms for the Mandelbrot set", seções
//        "Perturbation theory and series approximation" e "Continuous (smooth) coloring".
//        https://en.wikipedia.org/wiki/Plotting_algorithms_for_the_Mandelbrot_set
//   [M1] K. I. Martin, "Superfractalthing Maths" (2013), origem da perturbação e da série.
//        https://web.archive.org/web/20160408070057/http://superfractalthing.co.nf/sft_maths.pdf
//   [H2] C. Heiland-Allen, "Deep zoom theory and practice (again)" (2022), seção "Rebasing"
//        (técnica proposta por Zhuoran no fractalforums.org).
//        https://mathr.co.uk/blog/2022-02-21_deep_zoom_theory_and_practice_again.html
//   [IQ] I. Quilez, "Palettes" (paleta com cossenos). https://iquilezles.org/articles/palettes/
//
// Resumo [W1]: o centro c da imagem tem a órbita de referência z(n) (z(n+1) = z(n)² + c),
// calculada na CPU em double e enviada no array "orbit". Um pixel c + δ tem a órbita
// z'(n) = z(n) + ε(n), e a diferença obedece
//     ε(n+1) = 2·z(n)·ε(n) + ε(n)² + δ
// Como ε e δ são pequenos, isso funciona em float mesmo quando δ é 10^-300.
// As N primeiras iterações vêm da série ε(n) ≈ A(n)·δ, calculada pela CPU [W1][M1].

#define MAX_ORBIT 32       // tem que bater com detail::kMaxOrbit
#define BAILOUT_SQ 65536.0 // raio de escape N = 2^8, como no pseudocódigo de [W1] (|z|² > 2^16)

// Mesmo layout de detail::MandelbrotParams em GpuCompute.h (blocos de 16 bytes).
cbuffer Params : register(b0)
{
    float2 epsilonPerPixel; // A(N)·s: ε(N) = A(N)·δ = epsilonPerPixel·u (multiplicação complexa)
    float  deltaPerPixel;   // s, tamanho de um pixel: δ = s·u (vira 0 no zoom profundo; ver [W1])
    float  colorOffset;     // N mod período da paleta, para as cores não pularem
    uint   maxIter;         // iterações por pixel a partir de N
    uint   width;
    uint   height;
    uint   rowOffset;       // primeira linha deste dispatch
    uint   orbitStart;      // posição de z(N) no array orbit
    uint   preperiod;       // a órbita repete a partir daqui...
    uint   orbitLength;     // ...até aqui (preperiod + período)
    uint   pad;
    float4 orbit[MAX_ORBIT]; // z(n) da referência em .xy
};

// Um pixel BGRA de 32 bits por elemento.
RWStructuredBuffer<uint> output : register(u0);

float2 Mul(float2 a, float2 b)
{
    return float2(a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x);
}

// Tem que bater com detail::kMandelbrotGroupSize.
[numthreads(16, 16, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    uint x = id.x;
    uint y = id.y + rowOffset;
    if (x >= width || y >= height)
        return;

    // u = posição do pixel em relação ao centro da imagem, em pixels.
    float2 u = float2(x, y) + 0.5 - float2(width, height) * 0.5;
    float2 delta = u * deltaPerPixel;               // δ [W1]
    float2 epsilon = Mul(epsilonPerPixel, u);       // ε(N) = A(N)·δ [W1, "power series"]
    uint n = orbitStart;                            // índice de z(n) no array orbit

    float2 zPixel = 0;                              // z'(n) [W1]
    uint i = 0;
    [loop]
    for (; i < maxIter; ++i)
    {
        float2 zRef = orbit[n].xy;                  // z(n) [W1]
        zPixel = zRef + epsilon;                    // z'(n) = z(n) + ε(n) [W1]
        if (dot(zPixel, zPixel) > BAILOUT_SQ)       // escapou [W1, "escape time"]
            break;

        // Rebasing [H2]: se o pixel ficou mais perto do ponto crítico 0 do que da referência
        // (|z'(n)| < |ε(n)|), recomeça a referência do início, z(0) = 0, com ε = z'(n).
        if (dot(zPixel, zPixel) < dot(epsilon, epsilon))
        {
            epsilon = zPixel;
            n = 0;
            zRef = 0;
        }

        epsilon = 2.0 * Mul(zRef, epsilon) + Mul(epsilon, epsilon) + delta;   // ε(n+1) [W1]

        // Próximo z(n): depois do pré-período, a órbita do centro repete (ver GpuLoadGenerator.cpp).
        n = (n + 1 < orbitLength) ? n + 1 : preperiod;
    }

    uint color = 0xFF000000;   // não escapou: preto
    if (i < maxIter)
    {
        // "Normalized iteration count" [W1, "Continuous (smooth) coloring"]:
        //     ν = n + 1 − log2(log2 |z'(n)|),  com log2 |z| = log2(|z|²) / 2
        float nu = colorOffset + (float)i + 1.0 - log2(log2(dot(zPixel, zPixel)) * 0.5);

        // Paleta de cossenos [IQ]: cor(t) = a + b·cos(2π(c·t + d)), a = b = 0,5, c = 1.
        float3 rgb = 0.5 + 0.5 * cos(6.2831853 * (nu * 0.02 + float3(0.0, 0.15, 0.30)));
        uint3 c8 = (uint3)(saturate(rgb) * 255.0);
        color |= (c8.r << 16) | (c8.g << 8) | c8.b;
    }
    output[y * width + x] = color;   // BGRA na memória
}