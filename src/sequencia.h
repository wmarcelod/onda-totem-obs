// As imagens da tela inteira em volta de cada onda, para ver depois o que aconteceu com quem tomou o dano: de 2 s antes a 1 s depois.
// So na hora de fechar a onda se sabe se alguem tomou, entao toda onda perto do totem e guardada na memoria, reduzida e sem comprimir, e quase
// sempre jogada fora. Quem chama: a thread de video do OBS (`ver`, com a imagem ainda na memoria da placa) e a de leitura (o resto). As
// duas usam a mesma tranca, mas a de video nunca espera por ela: sem vez, fica sem essa imagem. Sem o OBS: testar_sequencia.cpp.
#pragma once
#include <windows.h>
#include <emmintrin.h>
#include <atomic>
#include <mutex>
#include <optional>
#include "diario.h"

// O pedaco `r` de uma imagem BGRA (passo: bytes por linha) reduzido k vezes: cada ponto de `para`, em BGR, e a media de k x k.
// `para` tem de ter um byte a mais que o resultado: cada ponto e escrito com 4 bytes.
inline void reduzir(const uint8_t *de, uint32_t passo, const RECT &r, int k, uint8_t *para) {
    const int l = (r.right - r.left) / k, a = (r.bottom - r.top) / k, n = l * k; const __m128i zero = _mm_setzero_si128();
    const __m128i meio = _mm_set1_epi16((short)(k * k / 2)), parte = _mm_set1_epi16((short)(65536 / (k * k) + (k == 3)));      // a soma x parte / 65536 e a soma / k²
    thread_local std::vector<uint16_t> soma; soma.resize((size_t)n * 4 + 8);
    for (int y = 0; y < a; y++) {
        const uint8_t *linha = de + ((size_t)r.top + (size_t)y * k) * passo + (size_t)r.left * 4;
        if (k == 1) { for (int x = 0; x < l; x++, para += 3) memcpy(para, linha + x * 4, 3); continue; }
        if (k == 2) {                                // o caso comum (1920 de largura): a media de duas linhas e, dela, a dos pontos vizinhos
            int x = 0; const uint8_t *outra = linha + passo;
            for (; x + 4 <= l; x += 4, para += 12) {
                auto dupla = [&](int i) { return _mm_castsi128_ps(_mm_avg_epu8(_mm_loadu_si128((const __m128i *)(linha + (size_t)x * 8 + i)), _mm_loadu_si128((const __m128i *)(outra + (size_t)x * 8 + i)))); };
                const __m128 v = dupla(0), w = dupla(16); __m128i t = _mm_avg_epu8(_mm_castps_si128(_mm_shuffle_ps(v, w, 0x88)), _mm_castps_si128(_mm_shuffle_ps(v, w, 0xdd)));
                for (int i = 0; i < 4; i++, t = _mm_srli_si128(t, 4)) { const int ponto = _mm_cvtsi128_si32(t); memcpy(para + i * 3, &ponto, 4); }
            }
            for (; x < l; x++, para += 3) for (int c = 0; c < 3; c++) para[c] = (uint8_t)((linha[x * 8 + c] + linha[x * 8 + 4 + c] + outra[x * 8 + c] + outra[x * 8 + 4 + c] + 2) / 4);
            continue;
        }
        // as k linhas somadas em 16 bits, 4 pontos por vez; depois, k pontos vizinhos
        for (int b = 0; b < k; b++, linha += passo) {
            int i = 0;
            for (; i + 4 <= n; i += 4) {
                const __m128i p = _mm_loadu_si128((const __m128i *)(linha + i * 4)), baixo = _mm_unpacklo_epi8(p, zero), alto = _mm_unpackhi_epi8(p, zero);
                __m128i *s = (__m128i *)&soma[(size_t)i * 4];
                _mm_storeu_si128(s, b ? _mm_add_epi16(_mm_loadu_si128(s), baixo) : baixo); _mm_storeu_si128(s + 1, b ? _mm_add_epi16(_mm_loadu_si128(s + 1), alto) : alto);
            }
            for (; i < n; i++) for (int c = 0; c < 4; c++) soma[(size_t)i * 4 + c] = (uint16_t)((b ? soma[(size_t)i * 4 + c] : 0) + linha[i * 4 + c]);
        }
        const uint16_t *s = soma.data();
        for (int x = 0; x < l; x++, para += 3) {
            __m128i t = meio; for (int c = 0; c < k; c++, s += 4) t = _mm_add_epi16(t, _mm_loadl_epi64((const __m128i *)s));
            const int ponto = _mm_cvtsi128_si32(_mm_packus_epi16(_mm_mulhi_epu16(t, parte), zero)); memcpy(para, &ponto, 4);
        }
    }
}

class Sequencia {
public:
    static constexpr double HORAS[] = {-2, -1.75, -1.5, -1.25, -1, -.8, -.6, -.45, -.3, -.15, 0, .15, .3, .45, .6, .8, 1};      // segundos a partir da onda
    static constexpr int QUANTAS = (int)std::size(HORAS), LARGO = 1280;       // imagens por onda; uma captura mais larga que LARGO e reduzida 2, 3... vezes

    // Leitura, a cada quadro: `proxima` e a hora da proxima onda, ou nada quando nao e para guardar; `parte`, o pedaco da captura que interessa.
    void acompanhar(double t, std::optional<double> proxima, const RECT &parte) {
        if (onda > 0) {
            if (proxima && std::abs(*proxima - onda) < 1) onda = *proxima;       // ate perto da onda a hora dela ainda se acerta
            else if (t > onda + HORAS[QUANTAS - 1] + .5) entregar(0);            // ninguem quis esta
            return;
        }
        if (!proxima || *proxima <= t || *proxima - t > .3 - HORAS[0]) return;
        const int k = std::max(1, (int)((parte.right - parte.left + LARGO - 1) / LARGO)), l = (parte.right - parte.left) / k, a = (parte.bottom - parte.top) / k; if (l < 100 || a < 100 || k > 6) return;
        const size_t cabe = (size_t)l * a * 3 + 1; std::vector<std::vector<uint8_t>> novas; { std::lock_guard g(tranca); novas.swap(livres); }
        novas.resize(QUANTAS); for (auto &v : novas) if (v.size() != cabe) std::vector<uint8_t>(cabe).swap(v);       // a memoria e pedida aqui, e nao na thread de video
        std::lock_guard g(tranca); livres.swap(novas); fotos.clear(); r = parte; reduz = k; larga = l; alta = a; i = 0; onda = *proxima;
    }
    // Leitura, com a onda fechada: as imagens dela, se sao dessa hora. A memoria do que ninguem levou serve para a proxima.
    std::vector<Registro::Foto> entregar(double hora) {
        std::lock_guard g(tranca); std::vector<Registro::Foto> f; if (hora > 0 && std::abs(onda - hora) < 1) f.swap(fotos);
        for (auto &x : f) x.bgr.pop_back();
        for (auto &x : fotos) livres.push_back(std::move(x.bgr)); fotos.clear(); onda = 0; return f;
    }
    // Video: a captura inteira, w x h pontos, copiada em `t`. Diz se guardou uma imagem.
    bool ver(const uint8_t *de, uint32_t passo, uint32_t w, uint32_t h, double t) {
        const double o = onda; if (o <= 0 || t < o + HORAS[0]) return false;
        std::unique_lock g(tranca, std::try_to_lock); if (!g || onda <= 0 || i >= QUANTAS || t < onda + HORAS[i]) return false;
        while (i < QUANTAS && t >= onda + HORAS[i]) i++;                           // as que passaram da hora ficam sem imagem
        if (livres.empty() || r.right > (LONG)w || r.bottom > (LONG)h) return false;
        fotos.push_back({t, larga, alta, std::move(livres.back())}); livres.pop_back(); reduzir(de, passo, r, reduz, fotos.back().bgr.data()); return true;
    }
private:
    std::mutex tranca; std::atomic<double> onda{0};  // a onda acompanhada, no relogio dos quadros; 0: nenhuma
    std::vector<std::vector<uint8_t>> livres; std::vector<Registro::Foto> fotos; RECT r{}; int reduz = 1, larga = 0, alta = 0, i = 0;        // i: a proxima de HORAS
};
