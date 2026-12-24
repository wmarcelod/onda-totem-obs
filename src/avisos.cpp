#include "avisos.h"
#include "avisos_modelos.h"
#include <algorithm>
#include <cmath>

static const double ACHEI = .7;                      // o icone e o botao dao .82 a .98; o resto da tela, ate .50
static const double VAZIO = .6;                      // o espaco vazio da .88 a 1; com item, ate .11
static const double FIRME = 3;                       // segundos sem o item: num video, trocar um pelo outro levou 2,5
static const double DE_NOVO = 60, BOOST_DE_NOVO = 1800;      // repete se continuar faltando
static const double LUTA = 3;                        // fora da luta ha quem tire o anel para poupar: so conta com bicho na tela

Avisos::Modelo Avisos::abrir(const char *h, int l, int a, int cores) {
    Modelo m{l, a, cores, {}, {}}; auto d = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
    for (int i = 0; i < l * a * cores; i++) m.v.push_back((float)(d(h[2 * i]) * 16 + d(h[2 * i + 1])));
    if (cores == 3) {                                // uns pontos bem azuis e outros bem vermelhos dizem depressa onde nao pode ser
        std::vector<std::pair<float, int>> z; for (int i = 0; i < l * a; i++) z.push_back({m.v[i * 3 + 2] - m.v[i * 3], i});
        std::sort(z.begin(), z.end());
        for (int k = 0; k < 3; k++) for (auto &[v, i] : {z[(size_t)k * l * a / 12], z[z.size() - 1 - k * 5]}) m.pontos.push_back({i % l, i / l, v * .3f});
    }
    double s = 0, q = 0; for (float v : m.v) s += v; s /= m.v.size(); for (float &v : m.v) v -= (float)s, q += v * v;
    q = std::sqrt(q); for (float &v : m.v) v /= (float)q;
    return m;
}

Avisos::Avisos() : loja(abrir(LOJA, LOJA_L, LOJA_A, 3)), botao(abrir(BOTAO, BOTAO_L, BOTAO_A, 3)),
    vazio{abrir(SEM_AMULETO, VAGA_L, VAGA_A, 1), abrir(SEM_ANEL, VAGA_L, VAGA_A, 1)} {}

double Avisos::Modelo::nota(const Quadro &q, int x, int y) const {
    if (x < 0 || y < 0 || x + l > q.w || y + a > q.h) return -1;
    double s = 0, qq = 0, ab = 0; const float *m = v.data();
    for (int j = 0; j < a; j++) {
        const uint8_t *p = q.em(x, y + j);
        for (int i = 0; i < l; i++, p += 4) {
            if (cores == 1) { double c = (p[0] + p[1] + p[2]) / 3.; s += c; qq += c * c; ab += c * *m++; }
            else for (int k = 0; k < 3; k++) { double c = p[k]; s += c; qq += c * c; ab += c * *m++; }
        }
    }
    qq -= s * s / v.size(); return qq < 1 ? 0 : ab / std::sqrt(qq);
}

std::vector<std::array<int, 2>> Avisos::procurar(const Quadro &q, const Modelo &m) const {
    std::vector<std::array<int, 2>> r;
    for (int y = 0; y + m.a <= q.h; y++) for (int x = 0; x + m.l <= q.w; x++) {
        bool pode = true;
        for (auto &k : m.pontos) { const uint8_t *p = q.em(x + k.x, y + k.y); float v = (float)p[2] - p[0]; if (k.v < 0 ? v > k.v : v < k.v) { pode = false; break; } }
        if (!pode || m.nota(q, x, y) < ACHEI) continue;
        int bx = x, by = y; double b = 0;            // o melhor ponto em volta
        for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) if (double v = m.nota(q, x + i, y + j); v > b) b = v, bx = x + i, by = y + j;
        if (std::none_of(r.begin(), r.end(), [&](auto &o) { return std::abs(o[0] - bx) < m.l && std::abs(o[1] - by) < m.a; })) r.push_back({bx, by});
    }
    return r;
}

bool Avisos::quer_inteiro(double t) const { return t - t_procura > (inventario ? 30 : 10); }

std::vector<std::array<int, 4>> Avisos::areas() const {
    std::vector<std::array<int, 4>> r;
    if (inventario) r.push_back({(*inventario)[0] - 76, (*inventario)[1] - 2, 110, 126});
    for (auto &b : botoes) r.push_back({b[0], b[1], botao.l, botao.a});
    return r;
}

std::vector<Aviso> Avisos::ver(const Quadro &q, double t, bool inteiro, bool lutando) {
    std::vector<Aviso> r;
    if (q.w != lw || q.h != lh) { inventario.reset(); botoes.clear(); lw = q.w; lh = q.h; t_procura = -1e9; }
    if (lutando) { if (t - t_luta > LUTA) t_entrou = t; t_luta = t; }
    if (inteiro && quer_inteiro(t)) {
        t_procura = t;
        if (!inventario) if (auto v = procurar(q, loja); !v.empty()) inventario = v[0], t_inventario = t;
        for (auto &b : procurar(q, botao)) if (std::none_of(botoes.begin(), botoes.end(), [&](auto &o) { return std::abs(o[0] - b[0]) < 4 && std::abs(o[1] - b[1]) < 4; }) && botoes.size() < 4) botoes.push_back(b);
    }
    if (t - t_olhou < .45) return r;
    t_olhou = t; const bool luta = t - t_luta < LUTA && t - t_entrou > FIRME;

    if (inventario) {
        const int x = (*inventario)[0], y = (*inventario)[1];
        if (loja.nota(q, x, y) > ACHEI) {            // outra janela na frente, ou o painel mudou de lugar: nao da para dizer nada
            t_inventario = t;
            for (int k = 0; k < 2; k++) {
                auto &v = vagas[k];
                double n = -1; for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) n = std::max(n, vazio[k].nota(q, x - 74 + i, y + 15 + k * 74 + j));
                if (n < VAZIO) {
                    if (v.cheia <= v.vazia) v.cheia = t;
                    if (t - v.cheia > FIRME) v.teve = true, v.falta = false, v.vezes = 0, v.disse = -1e9;
                } else {
                    if (v.vazia <= v.cheia) v.vazia = t;
                    if (v.teve && t - v.vazia > FIRME) v.falta = true;
                    if (v.falta && luta && v.vezes < 3 && t - v.disse > DE_NOVO) v.disse = t, v.vezes++, r.push_back(k ? SEM_O_ANEL : SEM_O_AMULETO);
                }
            }
        } else if (t - t_inventario > 3) inventario.reset();
    }
    const bool ha = std::any_of(botoes.begin(), botoes.end(), [&](auto &b) { return botao.nota(q, b[0], b[1]) > ACHEI; });
    if (ha) {
        if (!tem_botao) tem_botao = true, t_botao = t;
        t_sem_botao = -1e9;
        if (luta && t - t_botao > 5 && t - disse_boost > BOOST_DE_NOVO) disse_boost = t, r.push_back(SEM_O_BOOST);
    } else {                                         // o botao some com o boost ligado, e tambem com uma janela na frente
        if (t_sem_botao < 0) t_sem_botao = t;
        if (tem_botao && t - t_sem_botao > 20) tem_botao = false;
        if (t - t_sem_botao > 300 && t - t_inventario < 5) disse_boost = -1e9;               // teve boost de verdade: avisa quando acabar
    }
    return r;
}

std::string Avisos::estado() const {
    if (!inventario) return botoes.empty() ? "não achei o inventário na imagem" : tem_botao ? "sem boost de XP; não achei o inventário" : "não achei o inventário na imagem";
    auto um = [&](int k, const char *n) { return std::string(n) + (vagas[k].vazia > vagas[k].cheia ? " vazio" : " no lugar"); };
    return um(0, "amuleto") + ", " + um(1, "anel") + (tem_botao ? ", sem boost de XP" : "");
}
