// Os avisos de amuleto, anel e boost de XP, lidos da imagem: acha o icone da Store, que fica no canto do inventario, e o botao azul
// "XP Boost", e depois confere se os dois espacos estao vazios e se o botao continua la. Quem chama: plugin.cpp e testar.cpp
// (Avisos::ver, com cada quadro); lista.cpp usa abrir(), procurar() e a nota. Entra o quadro; sai Avisos::faltas().
#include "avisos.h"
#include "avisos_modelos.h"
#include <algorithm>
#include <cmath>

static const double ACHEI = .7;                      // nota minima para achar: o icone e o botao dao .82 a .98; o resto da tela, ate .50
static const double VAZIO = .6;                      // nota minima para o espaco estar vazio: o espaco vazio da .88 a 1; com item, ate .11
static const double FIRME = 3;                       // segundos sem o item: num video, trocar um pelo outro levou 2,5
static const double DESISTE = 600;                   // segundos: vazio por tanto tempo e porque a pessoa quis
static const double BOTAO_S = 5;                     // segundos com o botao do boost na tela para avisar
static const double LUTA = 3;                        // segundos que a luta ainda vale depois do ultimo bicho. Fora da luta ha quem tire o anel para poupar: so conta com bicho na tela

// Monta a figura a partir do texto em hexadecimal (avisos_modelos.h e lista_modelo.h): tira a media e divide pela norma, e assim a nota
// nao depende do brilho nem do contraste da imagem.
Avisos::Modelo Avisos::abrir(const char *h, int l, int a, int cores) {
    Modelo m{l, a, cores, {}, {}}; auto d = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
    for (int i = 0; i < l * a * cores; i++) m.v.push_back((float)(d(h[2 * i]) * 16 + d(h[2 * i + 1])));
    if (cores == 3) {                                // uns pontos bem azuis e outros bem vermelhos dizem depressa onde nao pode ser
        // ate 3 de cada ponta, e so os que tem mais de 40 de diferenca entre o vermelho e o azul; na imagem bastam 30% dessa diferenca
        std::vector<std::pair<float, int>> z; for (int i = 0; i < l * a; i++) z.push_back({m.v[i * 3 + 2] - m.v[i * 3], i});
        std::sort(z.begin(), z.end());
        for (int k = 0; k < 3; k++) for (auto &[v, i] : {z[(size_t)k * l * a / 12], z[z.size() - 1 - k * 5]}) if (std::abs(v) > 40) m.pontos.push_back({i % l, i / l, v * .3f});
    }
    double s = 0, q = 0; for (float v : m.v) s += v; s /= m.v.size(); for (float &v : m.v) v -= (float)s, q += v * v;
    q = std::sqrt(q); for (float &v : m.v) v /= (float)q;
    return m;
}

Avisos::Avisos() : loja(abrir(LOJA, LOJA_L, LOJA_A, 3)), botao(abrir(BOTAO, BOTAO_L, BOTAO_A, 3)),
    vazio{abrir(SEM_AMULETO, VAGA_L, VAGA_A, 1), abrir(SEM_ANEL, VAGA_L, VAGA_A, 1)} {}

// A correlacao entre a figura e o pedaco da imagem com o canto em x, y: 1 quando sao iguais, perto de 0 quando nao tem nada a ver.
// -1: nao cabe na imagem. Um pedaco liso da 0.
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

// Passa a figura pelo quadro inteiro. Onde a nota chega a `achei`, fica com o melhor ponto a ate 2 px em volta, e nao repete um achado
// que cairia por cima de outro.
std::vector<std::array<int, 2>> Avisos::procurar(const Quadro &q, const Modelo &m, double achei) {
    std::vector<std::array<int, 2>> r;
    for (int y = 0; y + m.a <= q.h; y++) for (int x = 0; x + m.l <= q.w; x++) {
        bool pode = true;
        for (auto &k : m.pontos) { const uint8_t *p = q.em(x + k.x, y + k.y); float v = (float)p[2] - p[0]; if (k.v < 0 ? v > k.v : v < k.v) { pode = false; break; } }
        if (!pode || m.nota(q, x, y) < achei) continue;
        int bx = x, by = y; double b = 0;            // o melhor ponto em volta
        for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) if (double v = m.nota(q, x + i, y + j); v > b) b = v, bx = x + i, by = y + j;
        if (std::none_of(r.begin(), r.end(), [&](auto &o) { return std::abs(o[0] - bx) < m.l && std::abs(o[1] - by) < m.a; })) r.push_back({bx, by});
    }
    return r;
}

// um quadro inteiro a cada 10 s enquanto o inventario nao foi achado; depois, a cada 30 s, quando o botao e procurado de novo
bool Avisos::quer_inteiro(double t) const { return t - t_procura > (inventario ? 30 : 10); }

// o icone da Store com os dois espacos (110 x 126 px, a partir de 76 px a esquerda e 2 px acima do icone) e cada botao achado
std::vector<std::array<int, 4>> Avisos::areas() const {
    std::vector<std::array<int, 4>> r;
    if (inventario) r.push_back({(*inventario)[0] - 76, (*inventario)[1] - 2, 110, 126});
    for (auto &b : botoes) r.push_back({b[0], b[1], botao.l, botao.a});
    return r;
}

// Olha um quadro. Com o quadro inteiro, quando e hora, procura o icone da Store e o botao do boost (ate 4 lugares). Depois, no maximo
// a cada .45 s, confere os dois espacos e o botao nos lugares ja achados.
void Avisos::ver(const Quadro &q, double t, bool inteiro, bool lutando) {
    if (q.w != lw || q.h != lh) { inventario.reset(); botoes.clear(); lw = q.w; lh = q.h; t_procura = -1e9; }
    if (lutando) { if (t - t_luta > LUTA) t_entrou = t; t_luta = t; }        // sem bicho por mais de LUTA segundos, esta e outra luta
    if (inteiro && quer_inteiro(t)) {
        t_procura = t;
        if (!inventario) if (auto v = procurar(q, loja, ACHEI); !v.empty()) inventario = v[0], t_inventario = t;
        for (auto &b : procurar(q, botao, ACHEI)) if (std::none_of(botoes.begin(), botoes.end(), [&](auto &o) { return std::abs(o[0] - b[0]) < 4 && std::abs(o[1] - b[1]) < 4; }) && botoes.size() < 4) botoes.push_back(b);
    }
    if (t - t_olhou < .45) return;
    t_olhou = t; const bool luta = t - t_luta < LUTA && t - t_entrou > FIRME;      // em luta, e ha mais de FIRME segundos

    if (inventario) {
        const int x = (*inventario)[0], y = (*inventario)[1];
        if (loja.nota(q, x, y) > ACHEI) {            // outra janela na frente, ou o painel mudou de lugar: nao da para dizer nada
            t_inventario = t;
            for (int k = 0; k < 2; k++) {
                auto &v = vagas[k];
                // O espaco do amuleto fica 74 px a esquerda e 15 px abaixo do icone; o do anel, 74 px abaixo do amuleto. 1 px de tolerancia.
                // Com o item por FIRME segundos, a pessoa "teve" o item. Vazio: avisa se ela teve, esta em luta e ja se passaram FIRME segundos.
                double n = -1; for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) n = std::max(n, vazio[k].nota(q, x - 74 + i, y + 15 + k * 74 + j));
                if (n < VAZIO) {
                    if (v.cheia <= v.vazia) v.cheia = t;
                    v.falta = false; if (t - v.cheia > FIRME) v.teve = true;
                } else {
                    if (v.vazia <= v.cheia) v.vazia = t;
                    if (t - v.vazia > DESISTE) v.teve = v.falta = false;
                    if (v.teve && luta && t - v.vazia > FIRME) v.falta = true;
                }
            }
        } else if (t - t_inventario > 3) inventario.reset();      // 3 s sem o icone no lugar: e procurado de novo
    }
    const bool ha = std::any_of(botoes.begin(), botoes.end(), [&](auto &b) { return botao.nota(q, b[0], b[1]) > ACHEI; });
    if (ha) {
        if (!tem_botao) tem_botao = true, t_botao = t;
        t_sem_botao = -1e9;
    } else {                                         // o botao some com o boost ligado, e tambem com uma janela na frente
        if (t_sem_botao < 0) t_sem_botao = t;
        if (tem_botao && t - t_sem_botao > 20) tem_botao = false;      // 20 s sem o botao: o aviso do boost acaba
    }
}

// o boost: com o botao na tela ha mais de BOTAO_S segundos. O amuleto e o anel: so enquanto o inventario esta achado
int Avisos::faltas(double t) const {
    int r = tem_botao && t - t_botao > BOTAO_S ? FALTA_BOOST : 0;
    if (inventario) r |= (vagas[0].falta ? FALTA_AMULETO : 0) | (vagas[1].falta ? FALTA_ANEL : 0);
    return r;
}

std::string Avisos::estado() const {
    if (!inventario) return botoes.empty() ? "não achei o inventário na imagem" : tem_botao ? "sem boost de XP; não achei o inventário" : "não achei o inventário na imagem";
    auto um = [&](int k, const char *n) { return std::string(n) + (vagas[k].vazia > vagas[k].cheia ? " vazio" : " no lugar"); };
    return um(0, "amuleto") + ", " + um(1, "anel") + (tem_botao ? ", sem boost de XP" : "");
}
