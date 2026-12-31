// A recarga do Gran Sio, lida da barra que fica embaixo da janela do jogo. O Sio comum tem o desenho quase igual e volta em 1 s: os dois
// sao comparados em cada casa da barra, e so vale o que parece mais com o Gran Sio, por uma folga. Medido em videos de tres dias: o icone
// certo da .92 a .98, e o do outro fica .11 a .16 abaixo.
// Quem chama: plugin.cpp e testar_recarga.cpp (Recarga::ver, com cada quadro). Entra o quadro; sai Recarga::volta().
#include "recarga.h"
#include "recarga_modelos.h"
#include <algorithm>
#include <cmath>

static const double RECARGA = 60;                    // segundos ate o Gran Sio voltar
static const double ACHEI = .8;                      // nota minima dos 10 icones fixos, na media, e do Gran Sio. Os fixos dao .95, tambem apagados
static const double FOLGA = .08;                     // quanto o Gran Sio precisa passar do Sio para valer
static const int PASSO = 25, LADO = 20;              // px de um icone ao seguinte, e o tamanho do icone
static const int MAGIAS = 255;                       // px do primeiro icone fixo ate o primeiro icone de magia, ja com o separador
static const int CASAS = 16;                         // quantas casas de magia sao olhadas
static const double CADA = .1;                       // segundos entre duas olhadas
static const double SAIU = .4;                       // segundos sem o icone, com a barra no lugar, para dizer que voltou
static const double CEGO = 90;                       // segundos sem a barra: pode ter havido outro uso que ninguem viu
static const double POR_PX = 4.2, MEIO = .4;         // segundos por px da linha branca, que vai de 14 px a 0 nos 60 s; com n px faltam (n + MEIO) * POR_PX
static const double VIU = .5;                        // o icone entrou ate estes segundos depois de a barra ser vista sem ele: o uso foi visto
static const double PASSOU = 1;                      // segundos depois da hora com o icone ainda la, para adiar a hora

Recarga::Recarga() : sio(Avisos::abrir(SIO, ICONE_L, ICONE_A, 3)), gran(Avisos::abrir(GRAN_SIO, ICONE_L, ICONE_A, 3)) {
    for (auto g : GRUPOS) grupos.push_back(Avisos::abrir(g, ICONE_L, ICONE_A, 3));
}

double Recarga::nota_da_barra(const Quadro &q, int x, int y) const {
    double s = 0; for (size_t k = 0; k < grupos.size(); k++) s += grupos[k].nota(q, x + (int)k * PASSO + 1, y + 1);
    return s / grupos.size();
}

// Passa o terceiro icone fixo, o de suporte, por tudo o que esta abaixo da janela do jogo: apagado ele ainda tem contraste, e o da cura fica
// quase preto. Tres peneiras, da mais barata para a mais cara: 8 pares de pontos em que um e mais claro que o outro; um ponto de cada 9; e
// a barra inteira.
void Recarga::procurar(const Quadro &q, int abaixo) {
    struct Ponto { int i, j; float claro; }; std::vector<Ponto> onde; std::vector<float> f; const int QUAL = 2; const auto &m = grupos[QUAL]; double s = 0, qq = 0;
    for (int j = 0; j < m.a; j += 3) for (int i = 0; i < m.l; i += 3) { const float *v = &m.v[(size_t)(j * m.l + i) * 3]; onde.push_back({i, j, v[0] + v[1] + v[2]}); f.insert(f.end(), v, v + 3); }
    for (float v : f) s += v;
    for (float &v : f) v -= (float)(s / f.size()), qq += v * v;
    for (float &v : f) v /= (float)std::sqrt(qq);
    auto ordem = onde; std::sort(ordem.begin(), ordem.end(), [](auto &a, auto &b) { return a.claro > b.claro; });
    auto soma = [&](int x, int y, const Ponto &k) { const uint8_t *p = q.em(x + 1 + k.i, y + 1 + k.j); return p[0] + p[1] + p[2]; };
    double melhor = ACHEI;
    for (int y = std::max(0, abaixo); y + LADO <= q.h; y++) for (int x = QUAL * PASSO; x + PASSO * ((int)grupos.size() - 1 - QUAL) + LADO <= q.w; x++) {
        bool pode = true; for (int k = 0; k < 8 && pode; k++) pode = soma(x, y, ordem[k]) > soma(x, y, ordem[ordem.size() - 1 - k]) + 10;
        if (!pode) continue;
        float a = 0, b = 0, c = 0; const float *v = f.data();
        for (auto &k : onde) { const uint8_t *p = q.em(x + 1 + k.i, y + 1 + k.j); for (int n = 0; n < 3; n++) { const float z = p[n]; a += z; b += z * z; c += z * *v++; } }
        b -= a * a / f.size(); if (b < 100 || c < .6f * std::sqrt(b)) continue;
        if (double n = nota_da_barra(q, x - QUAL * PASSO, y); n > melhor) melhor = n, barra = {x - QUAL * PASSO, y};
    }
}

// a barra, com 14 casas de magia ou mais, e as 2 linhas da faixa branca que ficam embaixo dos icones
std::vector<std::array<int, 4>> Recarga::areas() const {
    if (!barra) return {};
    return {{(*barra)[0], (*barra)[1], MAGIAS + CASAS * PASSO, LADO + 3}};
}

Recarga::Olhada Recarga::olhar(const Quadro &q) const {
    Olhada r; const int x0 = (*barra)[0], y = (*barra)[1]; r.barra = nota_da_barra(q, x0, y) >= ACHEI; if (!r.barra) return r;
    for (int k = 0; k < CASAS; k++) {
        const int x = x0 + MAGIAS + k * PASSO; const double g = gran.nota(q, x + 1, y + 1);
        if (g < ACHEI || g - sio.nota(q, x + 1, y + 1) < FOLGA) continue;
        r.gran = true;
        // a linha branca comeca no canto esquerdo do icone e encolhe ate sumir
        if (y + LADO + 2 <= q.h) for (int i = 0; i < LADO; i++) { const uint8_t *p = q.em(x + i, y + LADO); if (std::min({p[0], p[1], p[2]}) > 170) r.largura++; }
        break;
    }
    return r;
}

void Recarga::ver(const Quadro &q, double t, bool inteiro, std::optional<int> abaixo) {
    if (q.w != lw || q.h != lh) barra.reset(), lw = q.w, lh = q.h, t_procura = -1e9;
    if (inteiro && abaixo && quer_inteiro(t)) { t_procura = t; procurar(q, *abaixo); tentativas = barra ? 0 : tentativas + 1; if (barra) t_barra = t; }
    if (!barra || t - t_olhou < CADA) return;
    t_olhou = t; const Olhada o = olhar(q);
    if (!o.barra) { if (t - t_barra > 3) barra.reset(), t_procura = t - 8; return; }      // outra janela na frente, ou ela mudou de lugar: e procurada de novo em 2 s
    t_barra = t;
    if (o.gran) {
        t_saiu = -1; if (t_veio < 0) t_veio = t, seguidas = 0;
        if (++seguidas < 2) return;                  // um quadro so nao basta
        const double conta = t + (o.largura + MEIO) * POR_PX, erra = 3 * POR_PX;      // a volta pela linha branca, e quanto ela pode errar
        if (!usado) {
            // Apareceu agora: foi usado, e volta em 60 s. Se ninguem viu a barra sem ele logo antes, ou se a linha ja esta curta, foi usado
            // antes de este filtro olhar, e vale a linha.
            usado = true; fora = 0; fim = t_veio + RECARGA; if (t_veio - t_sem > VIU || fim - conta > erra) fim = conta;
            relato += "gran sio: em recarga, volta em " + std::to_string(std::lround(fim - t)) + " s\n";
        } else if (std::abs(fim - conta) > erra) {
            // A conta de quem viu o uso acerta em decimos, e a linha nao: ela so vale com mais de 3 px de diferenca, por 3 olhadas. Comprida de novo:
            // outro uso, com a barra tampada entre os dois. Curta demais: alguma coisa adiantou a recarga.
            if (++fora >= 3) fora = 0, fim = conta, relato += "gran sio: acertado pela barra, volta em " + std::to_string(std::lround(fim - t)) + " s\n";
        } else fora = 0;
        // Passou da hora com o icone la: a hora vai para a frente de uma vez. Aos poucos, a pagina alternaria entre pronto e 1 s.
        if (t - fim > PASSOU) fim = conta, relato += "gran sio: passou da hora, volta em " + std::to_string(std::lround(fim - t)) + " s\n";
        return;
    }
    t_veio = -1; seguidas = 0; t_sem = t;
    if (!usado) return;
    if (t_saiu < 0) t_saiu = t;
    if (t - t_saiu < SAIU) return;
    // O icone saiu. Perto da hora, e isso: voltou quando ele sumiu. Longe dela, foi a barra que nao coube na tela: vale a conta.
    if (fim - t_saiu > 8 && t < fim) return;
    usado = false; if (fim > t_saiu) fim = t_saiu;
    relato += "gran sio: voltou\n";
}

std::optional<double> Recarga::volta(double t) const { return fim < 0 || t - t_barra > CEGO ? std::nullopt : std::optional(fim); }

std::string Recarga::estado(double t) const {
    if (!barra) return "não achei a barra de recarga na imagem";
    if (fim < 0) return "Gran Sio ainda não usado";
    return fim > t ? "Gran Sio volta em " + std::to_string((int)std::ceil(fim - t)) + " s" : "Gran Sio pronto";
}
