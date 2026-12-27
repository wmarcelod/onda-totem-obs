// Prova, com telas montadas aqui, as provas do lugar em Visao: o chao dos andares 14 e 15, os pontos do minimapa fora do mapa e o nome do bicho.
// A tela tem 1200 x 720 px: a janela do jogo de 960 x 704 no canto e o minimapa a direita. Sai "ok", ou a linha do caso que falhou.
#include "visao.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <random>

static int falhas = 0;
#define CASO(c) do { if (!(c)) printf("falhou na linha %d: %s\n", __LINE__, #c), falhas++; } while (0)
static const int W = 1200, H = 720, MX = 1040, MY = 20;
static std::mt19937 sorte(3);

struct Tela {
    std::vector<uint8_t> b = std::vector<uint8_t>((size_t)W * H * 4, 70);
    Quadro q() const { return {b.data(), W, H, W * 4}; }
    void ponto(int x, int y, int az, int vd, int vm) { uint8_t *p = &b[((size_t)y * W + x) * 4]; p[0] = (uint8_t)az; p[1] = (uint8_t)vd; p[2] = (uint8_t)vm; }
    // o chao que quem esta na casa c ve
    void chao(const Chao &d, const Casa &c) {
        for (int y = 0; y < 704; y++) for (int x = 0; x < 960; x++) { auto k = d.cor(c[0] - 7 + x / 64, c[1] - 5 + y / 64, x % 64 / 32, y % 64 / 32, c[2]); ponto(x, y, k[0], k[1], k[2]); }
    }
    // outro chao: manchas de meia casa, ao acaso
    void outro_chao() { int v[22][30]; for (auto &l : v) for (int &k : l) k = 30 + sorte() % 90; for (int y = 0; y < 704; y++) for (int x = 0; x < 960; x++) { int k = v[y / 32][x / 32]; ponto(x, y, k, k * 9 / 10, k * 8 / 10); } }
    // o minimapa com a pessoa na casa c, zoom 2, com o ruido de um video: a diferenca para o mapa fica entre .05 e .4. mostra: se o ponto (i, j) dele ja foi explorado; onde o mapa nao tem nada, sai um cinza escuro
    void minimapa(const Mapa &m, const Casa &c, const std::function<bool(int, int)> &mostra) {
        for (int j = -1; j <= 109; j++) for (int i = -1; i <= 106; i++) { int k = i < 0 || j < 0 ? 30 : i == 106 || j == 109 ? 125 : 0; ponto(MX + i, MY + j, k, k, k); }
        for (int j = 0; j < 109; j++) for (int i = 0; i < 106; i++) if (mostra(i, j)) {
            const int x = c[0] + (int)std::floor((i - 52) / 2.), y = c[1] + (int)std::floor((j - 54) / 2.); const uint8_t *k = m.bgr(x, y, c[2], false);
            auto suja = [](int v) { return std::clamp(v + (int)(sorte() % 121) - 60, 27, 255); };
            if (m.cor(x, y, c[2])) ponto(MX + i, MY + j, suja(k[0]), suja(k[1]), suja(k[2])); else ponto(MX + i, MY + j, 40, 40, 40);
        }
    }
    // uma barra de vida verde e cheia com o nome em cima; x, y: o canto da barra
    void bicho(const Fonte &f, const char *nome, int x, int y) {
        for (int j = 0; j < 4; j++) for (int i = 0; i < 31; i++) if (j == 0 || j == 3 || i == 0 || i == 30) ponto(x + i, y + j, 0, 0, 0); else ponto(x + i, y + j, 0, 190, 0);
        int cx = x + 15 - (f.largura(nome) + 1) / 2 - 1;
        for (const char *p = nome; *p; cx += f.letras[(int)*p++].avanco) { auto &l = f.letras[(int)*p]; for (int passe = 0; passe < 2; passe++) for (int j = 0; j < 13; j++) for (int i = 0; i < l.larg; i++) {
            const size_t k = (size_t)j * l.larg + i; if (passe ? l.tinta[k] : l.borda[k]) ponto(cx + i, y - 13 + j, 0, passe ? 190 : 0, 0); } }
    }
};

// le a mesma tela de `de` a `ate` segundos, 20 vezes por segundo, e devolve a ultima leitura; certo: em alguma o lugar valeu
static Leitura ler(Visao &v, const Tela &t, double de, double ate, bool *certo = nullptr) {
    Leitura r; if (certo) *certo = false; for (double k = de; k < ate; k += .05) { r = v.ler(t.q(), k); if (certo && r.eu && r.certo) *certo = true; } return r;
}
static Visao nova() { Visao v; v.janela = Visao::Ret{0, 0, 960, 704}; return v; }

int main() {
    Visao base = nova(); const Fonte &f = base.fonte; const auto tudo = [](int, int) { return true; };
    // o chao confirma sozinho, no andar 15 e na parte do 14 fora da rota, em menos de 1 s
    for (Casa c : {Casa{34056, 31700, 15}, Casa{34069, 31679, 14}, Casa{34040, 31690, 15}}) {
        Tela t; t.chao(base.chao, c); Visao v = nova(); auto r = ler(v, t, 0, 1); CASO(r.eu && *r.eu == c); CASO(r.certo);
    }
    // sala de outro lugar: um pedaco do minimapa igual a um pedaco daqui, e a outra metade caindo onde o mapa nao tem nada
    {
        const Casa sala{34022, 31683, 15}; Tela t; t.outro_chao(); int dentro = 0, fora = 0;
        auto parte = [&](int i, int j) { if (i < 20 || i > 86 || j < 20 || j > 86) return false; return true; };
        t.minimapa(base.mapa, sala, parte); for (int j = 20; j < 87; j++) for (int i = 20; i < 87; i++) (base.mapa.cor(sala[0] + (int)std::floor((i - 52) / 2.), sala[1] + (int)std::floor((j - 54) / 2.), 15) ? dentro : fora)++;
        CASO(fora > .2 * (dentro + fora)); CASO(base.fora(t.q(), MX, MY, 2, sala) > .2); const double d = base.comparar(t.q(), MX, MY, 2, Visao::COR, sala, 1); CASO(d > .05 && d < .4);
        Visao v = nova(); int com = 0; for (double k = 0; k < 20; k += .05) com += v.ler(t.q(), k).eu.has_value(); CASO(!com);        // nem por um quadro
    }
    // o minimapa daqui sobre outro chao: nada vale, e o lugar e esquecido em menos de 1 s
    {
        const Casa c{34069, 31679, 14}; Tela t; t.outro_chao(); t.minimapa(base.mapa, c, [&](int i, int j) { return base.mapa.cor(c[0] + (int)std::floor((i - 52) / 2.), c[1] + (int)std::floor((j - 54) / 2.), 14) > 0; });
        Visao v = nova(); bool certo; int com = 0, vale = 0; Leitura r; for (double k = 0; k < 12; k += .05) { r = v.ler(t.q(), k); com += r.eu.has_value(), vale += r.eu && r.certo; }
        CASO(!vale); CASO(com > 0 && com < 12 * 20 * .4); const double d = base.comparar(t.q(), MX, MY, 2, Visao::COR, c, 1); CASO(d > .05 && d < .4);
        // com um bicho daqui na tela o chao e que esta coberto: o lugar vale e nao cai
        Tela u = t; u.bicho(f, "Oozing Carcass", 300, 300); Visao w = nova(); r = ler(w, u, 0, 5); CASO(r.eu && *r.eu == c); CASO(r.certo);
        int cai = 0; for (double k = 5; k < 20; k += .05) { r = w.ler(u.q(), k); cai += !(r.eu && r.certo); } CASO(!cai);
        // o bicho de outro lugar nao confirma nada
        Tela s = t; s.bicho(f, "Zealous Guardian", 300, 300); Visao x = nova(); ler(x, s, 0, 12, &certo); CASO(!certo);
        CASO(base.bicho_daqui(u.q(), {{300, 300, 100, 'V', false, 62}}, 6) > .6); CASO(base.bicho_daqui(s.q(), {{300, 300, 100, 'V', false, 62}}, 6) < .5);
    }
    // da hunt para a sala, por teleporte: o lugar deixa de valer em menos de 2 s
    {
        const Casa c{34069, 31679, 14}; Tela t, s; t.chao(base.chao, c); s.outro_chao(); s.minimapa(base.mapa, {34022, 31683, 15}, [](int i, int j) { return i > 20 && i < 86 && j > 20 && j < 86; });
        Visao v = nova(); auto r = ler(v, t, 0, 3); CASO(r.eu && r.certo); ler(v, s, 3, 4.9); int vale = 0; for (double k = 5; k < 30; k += .05) { r = v.ler(s.q(), k); vale += r.eu && r.certo; } CASO(!vale);
        r = ler(v, t, 30, 31); CASO(r.eu && *r.eu == c && r.certo);        // e volta a valer em menos de 1 s
    }
    if (!falhas) puts("ok");
    return falhas;
}
