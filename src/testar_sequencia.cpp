// Testa sequencia.h sem o OBS:
//   cl /nologo /std:c++20 /O2 /EHsc /MT testar_sequencia.cpp
// O que se confere: a reducao e a media certa em qualquer tamanho e sem escrever fora do lugar; de uma onda saem as 17 imagens nas horas
// certas, mesmo com a hora da onda mudando um pouco; sem onda, ou com a de outra hora, nao sai nada. Diz quanto cada imagem custa.
#define NOMINMAX
#include "sequencia.h"
#include <chrono>
#include <cstdio>

static int falhas = 0;
static void confere(bool certo, const char *o_que) { if (!certo) { printf("ERRADO: %s\n", o_que); falhas++; } }

int main() {
    // 1. a reducao contra a conta feita ponto a ponto
    const int w = 1931, h = 247; const uint32_t passo = w * 4 + 52; std::vector<uint8_t> img((size_t)passo * h); unsigned s = 7;
    for (auto &b : img) b = (uint8_t)((s = s * 1103515245 + 12345) >> 16);
    for (int k = 1; k <= 6; k++) for (RECT r : {RECT{0, 0, w, h}, RECT{13, 5, 700, 200}}) {
        const int l = (r.right - r.left) / k, a = (r.bottom - r.top) / k; std::vector<uint8_t> para((size_t)l * a * 3 + 9, 77); reduzir(img.data(), passo, r, k, para.data()); int pior = 0;
        for (int y = 0; y < a; y++) for (int x = 0; x < l; x++) for (int c = 0; c < 3; c++) {
            int t = 0; for (int b = 0; b < k; b++) for (int i = 0; i < k; i++) t += img[(size_t)(r.top + y * k + b) * passo + (size_t)(r.left + x * k + i) * 4 + c];
            pior = std::max(pior, std::abs((int)para[((size_t)y * l + x) * 3 + c] - (int)std::lround((double)t / (k * k))));
        }
        confere(pior <= 1 && para[(size_t)l * a * 3 + 1] == 77, "a reducao");
    }
    // 2. uma onda em t = 100, lida a cada 50 ms, com a hora dela acertada no meio
    Sequencia q; std::vector<uint8_t> tela(1920 * 1080 * 4, 9); const RECT tudo{0, 0, 1920, 1080}; int tiradas = 0; double t = 96;
    auto roda = [&](double ate, std::optional<double> onda) { for (; t < ate; t += .05) { q.acompanhar(t, onda, tudo); tiradas += q.ver(tela.data(), 1920 * 4, 1920, 1080, t); } };
    roda(97.5, 100.); confere(!tiradas, "nada antes da hora");
    roda(99, 100.); roda(100, 100.04); roda(101.2, 106.); auto f = q.entregar(100.04);
    confere(tiradas == Sequencia::QUANTAS && (int)f.size() == tiradas, "as 17 imagens da onda");
    confere(f.size() && f[0].l == 960 && f[0].a == 540 && f[0].bgr.size() == 960 * 540 * 3 && f[0].bgr[12345] == 9, "o tamanho de cada uma");
    for (size_t i = 0; i < f.size(); i++) confere(std::abs(f[i].t - 100.04 - Sequencia::HORAS[i]) < .1, "a hora de cada uma");
    // 3. ninguem quis a onda seguinte, e a de depois sai inteira
    tiradas = 0; roda(107.6, 106.); confere(tiradas == Sequencia::QUANTAS && q.entregar(100).empty(), "a de outra hora nao sai");
    tiradas = 0; roda(113.2, 112.); confere((int)q.entregar(112).size() == Sequencia::QUANTAS, "a seguinte sai inteira");
    // 4. sem onda para guardar, ou com a captura menor que o pedaco, nada
    tiradas = 0; roda(120, std::nullopt); confere(!tiradas, "sem onda, nada");
    q.acompanhar(t, t + 2, tudo); confere(!q.ver(tela.data(), 1280 * 4, 1280, 720, t + .1), "a captura mudou de tamanho");
    // 5. o custo
    std::vector<uint8_t> para(1280 * 720 * 3 + 1);
    for (auto [l, a] : {std::pair{1920, 1080}, {2560, 1440}, {3440, 1440}}) {
        std::vector<uint8_t> grande((size_t)l * a * 4, 5); const int k = (l + Sequencia::LARGO - 1) / Sequencia::LARGO; auto c = std::chrono::steady_clock::now();
        for (int i = 0; i < 40; i++) reduzir(grande.data(), l * 4, {0, 0, l, a}, k, para.data());
        printf("%d x %d: %.2f ms por imagem\n", l, a, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - c).count() / 40);
    }
    printf(falhas ? "%d falhas\n" : "sequencia: 17 imagens em volta da onda, nas horas certas OK\n", falhas);
    return falhas;
}
