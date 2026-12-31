// Testa troca.cpp sem o OBS. Sem argumentos, com um chao inventado e o efeito desenhado por cima a partir dos modelos:
//   cl /nologo /std:c++20 /O2 /EHsc /MT /utf-8 testar_troca.cpp troca.cpp onda.cpp visao.cpp gdi32.lib
// Sai com 0 se tudo estiver certo. Com argumentos, le um video e escreve uma linha por marca:
//   ffmpeg -i VIDEO -vf fps=20 -f rawvideo -pix_fmt bgra - | testar_troca LARGURA ALTURA 20 [INICIO [tudo]]
// INICIO: a hora do primeiro quadro (s). tudo: tambem as notas de todas as casas da tela, para medir o ruido
#include "onda.h"
#include "troca.h"
#include "troca_modelos.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <io.h>

static int falhas = 0;
static void confere(bool certo, const char *o_que) { if (!certo) { printf("ERRADO: %s\n", o_que); falhas++; } }

// Uma tela de 1000 x 760 com a janela do jogo em (x, y), `casa` px por casa. O chao e um desenho fixo no mapa, que anda com a pessoa do meio
struct Tela {
    static constexpr int W = 1000, H = 760; double x = 41, y = 33; int casa; std::vector<uint8_t> b; Troca troca; double t = 100, px = 100, py = 100; int certas = 0; bool ao_contrario = false;
    struct Efeito { double t; Casa c; }; std::vector<Efeito> efeitos; std::map<std::string, Casa> gente; std::map<std::string, double> visto;
    explicit Tela(int px_casa) : casa(px_casa), b((size_t)W * H * 4, 20) {}
    static unsigned mistura(int a, int c) { unsigned h = (unsigned)a * 374761393u + (unsigned)c * 668265263u; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }
    void desenha() {
        const int L = Troca::L, A = Troca::A, P = Troca::P; static std::vector<uint8_t> jogo; jogo.resize((size_t)L * A * 3); const int ox = (int)std::lround((px - 7) * P), oy = (int)std::lround((py - 5) * P);
        for (int j = 0; j < A; j++) for (int i = 0; i < L; i++) for (int k = 0; k < 3; k++) jogo[((size_t)j * L + i) * 3 + k] = (uint8_t)(40 + mistura((ox + i) / 2, (oy + j) / 2 + k * 9973) % 50 + mistura((ox + i) / 16, (oy + j) / 16) % 40);
        for (auto &e : efeitos) if (int f = (int)std::floor((t - e.t) / Troca::FASE); f >= 0 && f < Troca::FASES) for (const char *s = TROCA_FASES[ao_contrario ? (f * 7 + 5) % 10 : f]; *s; s += 3) {
            const int i = e.c[0] * P - ox + s[0] - '0' - P, j = e.c[1] * P - oy + s[1] - '0' - P; if (i < 0 || j < 0 || i >= L || j >= A) continue;
            for (int k = 0; k < 3; k++) { auto &v = jogo[((size_t)j * L + i) * 3 + k]; v = (uint8_t)((v + TROCA_CORES[s[2] - '0'][k]) / 2); }       // meio transparente, como a pt usa
        }
        std::fill(b.begin(), b.end(), (uint8_t)20);
        for (int j = 0; j < 11 * casa; j++) for (int i = 0; i < 15 * casa; i++) { const uint8_t *v = &jogo[((size_t)(j * P / casa) * L + i * P / casa) * 3]; uint8_t *o = &b[((size_t)(y + j) * W + (size_t)x + i) * 4]; o[0] = v[0]; o[1] = v[1]; o[2] = v[2]; }
    }
    // erro: quanto a janela dita a Troca esta fora do lugar, como a Visao as vezes acha
    void olha(double erro = 0) {
        desenha(); const Casa eu{(int)std::lround(px), (int)std::lround(py), 14}; std::vector<Troca::Alguem> g; for (auto &[n, c] : gente) g.push_back({n, c, visto.count(n) ? visto[n] : t});
        troca.ver({b.data(), W, H, W * 4}, t, {x + erro, y - erro, 15. * casa - 2 * erro, 11. * casa}, eu, eu[0] - px, eu[1] - py, g, 6); t += .05;
    }
    void anda(double s, double erro = 0) { for (const double fim = t + s; t < fim - .001;) { px = 100 + 3 * std::sin(t); py = 100 + 2 * std::sin(t * .7); olha(erro); } }      // o bastante para medir a janela
};

static void sinteticos() {
    for (int casa : {32, 40, 43}) for (double erro : {0., 2.}) {
        Tela a(casa); a.gente = {{"Fulano", {101, 99, 14}}, {"Beltrano", {103, 102, 14}}}; a.anda(7, erro);
        confere(a.troca.sobra() == 0 && a.troca.exata && std::abs(a.troca.exata->x - a.x) < .6 && std::abs(a.troca.exata->w - 15 * casa) < .8 && std::abs(a.troca.exata->y - a.y) < .6, "a janela medida bate com a de verdade");
        confere(a.troca.marcas.empty(), "sem efeito, nenhuma marca");
        const double nasce = a.t + .33; a.efeitos = {{nasce, {103, 102, 14}}}; a.anda(.75, erro);
        confere(a.troca.marcas.size() == 1 && a.troca.marcas.count("Beltrano") && std::abs(a.troca.marcas["Beltrano"].t - nasce) < .06, "a marca e de quem esta na casa, na hora certa, menos de .45 s depois, com a tela andando");
        a.anda(2, erro); confere(a.troca.marcas.size() == 1 && std::abs(a.troca.marcas["Beltrano"].t - nasce) < .06, "uma marca so por efeito");
        a.efeitos = {{a.t + .2, {101, 99, 14}}, {a.t + .3, {103, 102, 14}}}; a.anda(1, erro); confere(a.troca.marcas.count("Fulano") && a.troca.marcas["Beltrano"].t > nasce + 1, "duas quase juntas, em duas pessoas");
    }
    { // os mesmos desenhos fora de ordem: outra magia, com as mesmas cores e linhas
        Tela a(40); a.gente = {{"Fulano", {101, 99, 14}}}; a.ao_contrario = true; a.anda(6); for (int k = 0; k < 8; k++) a.efeitos.push_back({a.t + k * .7, {101, 99, 14}}); a.anda(7);
        confere(a.troca.marcas.empty(), "fora de ordem nao e a troca");
    }
    { // o nome coberto: a marca e de quem sumiu ha pouco e podia estar ali; sem ninguem assim, de ninguem
        Tela a(40); a.gente = {{"Fulano", {97, 97, 14}}, {"Beltrano", {103, 102, 14}}}; a.anda(6); a.visto["Beltrano"] = a.t - .05; a.efeitos = {{a.t + 1, {104, 101, 14}}}; a.anda(2);
        confere(a.troca.marcas.size() == 1 && a.troca.marcas.count("Beltrano"), "de quem sumiu da vista");
        a.anda(8); a.troca.marcas.clear(); a.efeitos = {{a.t + .5, {104, 101, 14}}}; a.anda(1.5); confere(a.troca.marcas.empty(), "longe de todos, de ninguem");
    }
    { // a janela mudou de lugar no meio
        Tela a(40); a.gente = {{"Fulano", {101, 99, 14}}}; a.anda(6); a.x = 90; a.y = 60; a.anda(.05); confere(a.troca.sobra() > 0, "a janela nova e medida de novo"); a.anda(6);
        confere(a.troca.sobra() == 0 && std::abs(a.troca.exata->x - 90) < .6, "e fica certa"); a.efeitos = {{a.t + .2, {101, 99, 14}}}; a.anda(1); confere(a.troca.marcas.size() == 1, "e a marca e vista nela");
    }
}

int main(int argc, char **argv) {
    if (argc < 4) { sinteticos(); printf(falhas ? "%d erros\n" : "tudo certo\n", falhas); return falhas != 0; }
    const int w = atoi(argv[1]), h = atoi(argv[2]); const double fps = atof(argv[3]), t0 = argc > 4 ? atof(argv[4]) : 0; const bool tudo = argc > 5;
    _setmode(0, _O_BINARY); std::vector<uint8_t> b((size_t)w * h * 4); Visao v; Painel painel; Troca troca; long n = 0, lidos = 0; double gasto = 0, pior = 0;
    for (; fread(b.data(), 1, b.size(), stdin) == b.size(); n++) {
        const double t = t0 + n / fps; const Quadro q{b.data(), w, h, w * 4}; const Leitura r = v.ler(q, t); painel.somar(r, v.mapa); if (!r.eu || !r.minimapa || !v.janela) continue;
        std::vector<Troca::Alguem> gente; for (auto &m : painel.gente) gente.push_back({m.eu && m.nome.empty() ? "eu" : m.nome, m.casa, m.visto});
        const auto a = std::chrono::steady_clock::now(); troca.ver(q, t, *v.janela, *r.eu, v.fx, v.fy, gente, r.bichos);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count(); gasto += ms; pior = std::max(pior, ms); lidos++;
        for (size_t i = 0, k; (k = troca.relato.find('\n', i)) != std::string::npos; i = k + 1) printf("%.3f %s\n", t, troca.relato.substr(i, k - i).c_str());
        troca.relato.clear();
        if (tudo) for (int y = -5; y <= 5; y++) for (int x = -7; x <= 7; x++) { const Casa c{(*r.eu)[0] + x, (*r.eu)[1] + y, (*r.eu)[2]}; if (const auto k = troca.nota(c, t - .5); k.v > .2) printf("%.3f casa %d %d nota %.2f antes %.2f depois %.2f desenhos %d\n", t, c[0], c[1], k.v, k.antes, k.depois, k.fases); }
        fflush(stdout);
    }
    fprintf(stderr, "%ld quadros, %ld lidos, %.2f ms por quadro, pior %.1f\n", n, lidos, gasto / std::max(1l, lidos), pior);
}
