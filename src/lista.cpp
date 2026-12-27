// A vida e a mana lidas da imagem: acha o painel "Party List" pelo titulo, le de cada linha o nome e as duas barras, e acha as barras
// de quem joga. Quem chama: Lista::ver, a cada quadro (plugin.cpp e testar.cpp). Entra o quadro; saem Lista::gente e Lista::eu, em %.
#include "onda.h"
#include "lista_modelo.h"
#include <algorithm>
#include <cmath>

static const double ACHEI = .72;                     // nota minima para ser o titulo: o do painel da .91 a .97; o do "Party Hunt", .57
static const int BARRAS_X = 22, BARRAS_L = 132;      // px: onde comecam as barras do painel, a partir do titulo, e a largura delas com a borda preta
static const int NOME_L = 107;                       // px de largura do nome; depois disso vem os escudos
static const int MOSTRA = 14;                        // linhas de gente que cabe procurar
static const int CONFIRMA = 3;                      // leituras iguais para um nome valer
static const int SALTO = 30;                        // em pontos por cento: a mana que muda mais que isto espera a leitura seguinte (ver Firme, em lista.h)
static const int PEQUENA = 92;                       // largura das minhas barras pequenas, em px
static const int BASE = 10, LINHAS = 13;             // a linha de base e a altura da letra do jogo, em px (como em visao.cpp)

static int claro(const uint8_t *p) { return (p[0] * 29 + p[1] * 150 + p[2] * 77) >> 8; }      // o brilho do ponto, de 0 a 255
static bool de_vida(const uint8_t *p) {              // a cor da minha barra de vida: verde, amarelo ou vermelho
    const int b = p[0], g = p[1], r = p[2];
    return (g > 70 && g > r * 1.2 && g > b * 1.2) || (std::min(r, g) > 70 && b < .6 * std::min(r, g)) || (r > 80 && r > 1.7 * g && r > 1.7 * b);
}
static bool de_mana(const uint8_t *p) { return p[0] > 85 && p[0] > 1.6 * std::max(p[1], p[2]); }      // o azul da minha barra de mana

Lista::Lista() : titulo(Avisos::abrir(TITULO, TITULO_L, TITULO_A, 3)) {}

std::set<std::string> Lista::nomes() const {
    std::set<std::string> r; for (auto &m : gente) if (m.firme && !m.cortado) r.insert(m.nome);
    return r;
}

// o painel, do titulo ate a ultima linha que e lida, e as minhas barras, com uma margem
std::vector<std::array<int, 4>> Lista::areas() const {
    std::vector<std::array<int, 4>> r;
    if (painel) r.push_back({(*painel)[0], (*painel)[1], BARRAS_X + BARRAS_L + 4, ate - (*painel)[1]});
    if (minhas) { auto &m = *minhas; r.push_back({m.x - 1, m.y - 1, m.fim ? m.fim - m.x + 3 : m.l + 4, m.fim ? 6 : 24}); }
    return r;
}

// Olha um quadro. Com o quadro inteiro, quando e hora, procura o painel pelo titulo e as minhas barras. Depois le o que ja achou, no
// maximo a cada .2 s. Quem nao e lido por 3 s sai da lista; as minhas barras, sem leitura por 20 s, sao procuradas de novo.
void Lista::ver(const Quadro &q, double t, bool inteiro, const std::optional<std::array<int, 2>> &inventario, const Fonte &fonte, const std::set<std::string> &sabidos) {
    if (q.w != lw || q.h != lh) { painel.reset(); minhas.reset(); gente.clear(); eu = {}; minhas_antes = {}; lw = q.w; lh = q.h; t_procura = -1e9; }
    if (inteiro && quer_inteiro(t)) {
        t_procura = t;
        // ate onde olhar no comeco: 40 px abaixo do titulo e mais 26 px para cada linha de gente
        if (!painel) if (auto v = Avisos::procurar(q, titulo, ACHEI); !v.empty()) painel = v[0], t_painel = t, ate = std::min(q.h, v[0][1] + 40 + MOSTRA * 26);
        if (!minhas) procurar_minhas(q, inventario);
    }
    if (t - t_olhou < .2) return;
    t_olhou = t;
    if (painel) ver_painel(q, t, fonte, sabidos);
    gente.erase(std::remove_if(gente.begin(), gente.end(), [&](const Membro &m) { return t - m.t > 3; }), gente.end());
    if (minhas && ver_minhas(q)) { eu.mana = minhas_antes.nova(eu.mana); t_eu = t; }
    if (t - t_eu > 3) { eu = {}; minhas_antes = {}; if (t - t_eu > 20) minhas.reset(); }
}

// ------------------------------------------------------------------ o painel
// A cor das barras nas linhas do painel. Elas tem tres linhas e uma borda, e num video borrado so a cor sobra.
// viva: cor forte, e nao cinza. azul: a da mana. quente: a da vida, do verde ao vermelho.
static bool viva(const uint8_t *p) { const int M = std::max({p[0], p[1], p[2]}), m = std::min({p[0], p[1], p[2]}); return M > 62 && M - m > .33 * M; }
static bool azul(const uint8_t *p) { return viva(p) && p[0] >= std::max(p[1], p[2]) && p[0] - std::max(p[1], p[2]) > .25 * p[0]; }
static bool quente(const uint8_t *p) { return viva(p) && !azul(p) && p[0] < .75 * std::max(p[1], p[2]); }

// A mana que vale: a lida agora, se esta a ate SALTO pontos da que valia ou da leitura anterior. Senao continua a que valia, e esta
// leitura espera a proxima para ser confirmada.
int Lista::Firme::nova(int mana) {
    if (mana < 0 || dita < 0 || std::abs(mana - dita) <= SALTO || (lida >= 0 && std::abs(mana - lida) <= SALTO)) dita = mana;
    lida = mana; return dita;
}

// quanto da barra nas linhas de..ate esta cheio, em %. Uma coluna esta cheia quando a cor aparece em metade das linhas ou mais
static int cheia(const Quadro &q, int x, int de, int ate, bool (*cor)(const uint8_t *)) {
    int fim = -1, ultima = -1, depois = 0;
    for (int k = 1; k < BARRAS_L - 1; k++) {
        int n = 0; for (int y = de; y < ate; y++) n += cor(q.em(x + k, y));
        if (2 * n >= ate - de) { ultima = k; depois += fim >= 0; } else if (fim < 0 && k > 2) fim = k;
    }
    if (ultima < 0) return 0;
    if (fim < 0 || depois > (BARRAS_L - 1 - fim) / 2) fim = ultima + 1;    // um buraco do video, e nao o fim da barra
    return std::min(100, (int)std::lround(100. * (fim - 1) / (BARRAS_L - 2)));
}

// a tinta do nome (0 a 1) acima da barra: o texto e cinza, claro para quem esta na tela e escuro para os outros
static bool tinta(const Quadro &q, int x, int y, std::vector<float> &s) {
    s.assign((size_t)NOME_L * LINHAS, 0); std::vector<int> v;
    for (int j = 2; j < BASE; j++) for (int i = 0; i < NOME_L; i++) v.push_back(claro(q.em(x + i, y + j)));
    // alto: o brilho que so 4% dos pontos da faixa passam, o das letras. Abaixo de 105 nao ha nome escrito ali
    std::nth_element(v.begin(), v.begin() + v.size() * 96 / 100, v.end()); const float alto = (float)v[v.size() * 96 / 100];
    if (alto < 105) return false;
    for (int j = 0; j < LINHAS; j++) for (int i = 0; i < NOME_L; i++) s[(size_t)j * NOME_L + i] = std::clamp((claro(q.em(x + i, y + j)) - 86.f) / (alto - 96.f), 0.f, 1.f);
    return true;
}

// O quanto a tinta parece este nome escrito com a letra do jogo: a media da tinta onde as letras tem tinta, menos duas vezes a media
// onde nao tem (e nos 12 px depois do fim). Um nome com menos de 20 pontos de tinta nao da nota.
static double nota(const std::vector<float> &s, const Fonte &f, const std::string &nome) {
    double si = 0, sf = 0; int ni = 0, nf = 0, pen = 0;
    for (unsigned char c : nome) {
        const Letra &l = f.letras[c < 128 ? c : '?'];
        for (int y = 0; y < LINHAS; y++) for (int k = 0; k < l.avanco && pen + k < NOME_L; k++) {
            float v = s[(size_t)y * NOME_L + pen + k]; if (l.tinta[(size_t)y * l.larg + k + 1]) si += v, ni++; else sf += v, nf++;
        }
        pen += l.avanco;
    }
    for (int y = 0; y < LINHAS; y++) for (int k = pen; k < std::min(NOME_L, pen + 12); k++) sf += s[(size_t)y * NOME_L + k], nf++;       // letra sobrando depois do fim
    return ni < 20 ? 0 : si / ni - 2 * sf / std::max(1, nf);
}

// Le um nome que ainda nao se conhece, letra por letra. d[x]: o menor erro para explicar a tinta ate a coluna x com letras do jogo;
// veio[x]: de que coluna e com que letra se chegou la. No fim escolhe a coluna de chegada com menos erro por ponto de tinta.
// Devolve o nome e a nota: 1 menos o erro por ponto de tinta.
static std::pair<std::string, double> soletrar(const std::vector<float> &s, const Fonte &f) {
    static const std::string LETRAS = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ '-.";
    const int n = (int)LETRAS.size(); std::vector<float> coluna(NOME_L + 1, 0), d(NOME_L + 1, 1e9f), tem(n, 0); std::vector<std::pair<int, int>> veio(NOME_L + 1, {-1, -1});
    for (int x = 0; x < NOME_L; x++) { float c = 0; for (int y = 0; y < LINHAS; y++) { float v = s[(size_t)y * NOME_L + x]; c += v * v; } coluna[x + 1] = coluna[x] + c; }
    for (int i = 0; i < n; i++) for (uint8_t k : f.letras[(unsigned char)LETRAS[i]].tinta) tem[i] += k;
    d[0] = 0;
    for (int x = 0; x < NOME_L; x++) if (d[x] < 1e8f) for (int i = 0; i < n; i++) {
        const char c = LETRAS[i], antes = x ? LETRAS[veio[x].second] : ' '; const Letra &l = f.letras[(unsigned char)c];
        const bool maiuscula = c >= 'A' && c <= 'Z', letra = maiuscula || (c >= 'a' && c <= 'z'), separa = antes == ' ' || antes == '-' || antes == '\'';
        // no jogo, maiuscula so no comeco de palavra, e o ponto so aparece em nome cortado
        if (x == 0 ? !maiuscula : antes == '.' ? c != '.' : separa ? !letra : maiuscula) continue;
        const int e = x + l.avanco; if (e > NOME_L) continue;
        // o custo fixo de cada sinal (espaco 1, letra ou ponto .5, hifen ou apostrofo 3), mais o erro da tinta, ponto a ponto
        float v = d[x] + (c == ' ' ? 1.f : c == '.' ? .5f : letra ? .5f : 3.f);
        for (int y = 0; y < LINHAS; y++) for (int k = 0; k < l.avanco; k++) { float a = s[(size_t)y * NOME_L + x + k]; v += l.tinta[(size_t)y * l.larg + k + 1] ? (1 - a) * (1 - a) : a * a; }
        if (v < d[e]) d[e] = v, veio[e] = {x, i};
    }
    // O fim do nome: de 12 px em diante. Nao servem: menos de 2 sinais, separador no fim, pontos que nao sejam os tres do nome cortado,
    // menos de 14 pontos de tinta. A tinta nos 14 px depois do fim conta como erro.
    std::string melhor; double nota = 0;
    for (int e = 12; e <= NOME_L; e++) if (d[e] < 1e8f) {
        std::string k; float t = 0; for (int x = e; veio[x].first >= 0; x = veio[x].first) k.insert(k.begin(), LETRAS[veio[x].second]), t += tem[veio[x].second];
        const size_t p = std::count(k.begin(), k.end(), '.');
        if (k.size() < 2 || k.back() == ' ' || k.back() == '-' || k.back() == '\'' || (p && p != 3) || t < 14) continue;
        if (double v = 1 - (d[e] + coluna[std::min(NOME_L, e + 14)] - coluna[e]) / t; v > nota) nota = v, melhor = k;
    }
    return {melhor, nota};
}

// Le o painel: confere o titulo, desce pela coluna das barras e, a cada barra de vida, le a de mana logo abaixo e o nome logo acima.
// O nome: primeiro tenta os que ja se conhecem; senao soletra, e ele so vale depois de CONFIRMA leituras iguais.
void Lista::ver_painel(const Quadro &q, double t, const Fonte &fonte, const std::set<std::string> &sabidos) {
    const int x = (*painel)[0], y0 = (*painel)[1]; double v = -1;
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) v = std::max(v, titulo.nota(q, x + i, y0 + j));      // o titulo, com 1 px de tolerancia
    if (v < ACHEI) { if (t - t_painel > 3) painel.reset(); return; }       // fechado, mudado de lugar ou com algo na frente; depois de 3 s assim, e procurado de novo
    t_painel = t; const int bx = x + BARRAS_X; if (bx + BARRAS_L >= q.w) return;
    std::vector<float> s; std::set<std::string> certos = nomes(); certos.insert(sabidos.begin(), sabidos.end());
    const int fundo = std::min(ate, q.h - 10);
    // se a linha y tem a cor: em mais de 2 dos 4 pontos olhados no comeco da barra
    auto cor_de = [&](int y, bool (*cor)(const uint8_t *)) { int n = 0; for (int k = 2; k < 6; k++) n += cor(q.em(bx + k, y)); return n > 2; };
    int ultima = y0 + 34;                            // o primeiro fica logo abaixo do titulo, ou da linha de botoes
    for (int y = y0 + 24; y < fundo && y - ultima <= 30; y++) {            // 30 px sem barra: a lista acabou
        if (!cor_de(y, quente)) continue;
        // fim: onde acaba a barra de vida (ate 7 linhas). m0 a m1: a de mana, que comeca ate 10 linhas abaixo e tem ate 8. ny: o alto do
        // nome, que tem a linha de base 4 px acima da barra
        int fim = y; while (fim < y + 7 && cor_de(fim, quente)) fim++;
        int m0 = fim; while (m0 < y + 10 && !cor_de(m0, azul)) m0++;
        int m1 = m0; while (m1 < m0 + 8 && cor_de(m1, azul)) m1++;
        const int vida = cheia(q, bx, y, fim, quente), mana = m1 > m0 ? cheia(q, bx, m0, m1, azul) : -1, ny = y - 4 - BASE;
        ultima = y; y = std::max(y + 10, m1);
        // um nome conhecido serve com nota acima de .7; o soletrado, acima de .6. O nome pode estar 1 px acima ou abaixo
        std::string n; double m = .7;
        for (int dy : {0, -1, 1}) if (n.empty() && ny > 1 && tinta(q, bx, ny + dy, s)) for (auto &k : certos) if (double v = nota(s, fonte, k); v > m) m = v, n = k;
        bool firme = !n.empty();
        if (!firme) {
            m = .6; for (int dy : {0, -1, 1}) if (m < .85 && ny > 1 && tinta(q, bx, ny + dy, s)) if (auto [k, v] = soletrar(s, fonte); v > m) m = v, n = k;
            if (mana < 0) n.clear();                      // sem barra de mana e um bicho da Battle List, que pode estar logo embaixo
            if (!n.empty()) {
                Voto &v = votos[n]; if (v.n < CONFIRMA && t - v.desde > 60) v = {0, t};      // tres vezes em um minuto; um erro raro nao se junta
                v.n++; firme = v.n >= CONFIRMA;
                for (auto &[k, o] : votos) if (o.n > v.n && o.n >= CONFIRMA && parecidos(k, n)) { n = k; firme = true; break; }      // um parecido, lido mais vezes, fica no lugar deste
            }
        }
        bool cortado = n.size() > 3 && n.compare(n.size() - 3, 3, "...") == 0; if (cortado) n.resize(n.size() - 3);
        while (!n.empty() && n.back() == ' ') n.pop_back();
        // com algo na frente do nome, continua sendo quem estava nesta linha
        if (!firme) for (auto &g : gente) if (g.firme && g.t < t && std::abs(g.y - ny) < 3) { n = g.nome; cortado = g.cortado; firme = true; break; }
        if (n.empty()) continue;
        auto igual = std::find_if(gente.begin(), gente.end(), [&](auto &g) { return g.nome == n; });
        if (igual == gente.end()) igual = gente.insert(gente.end(), Membro{});
        Firme antes = igual->antes; const int certa = antes.nova(mana); *igual = {n, cortado, {vida, certa}, t, firme, ny, antes};
    }
    ate = std::min(q.h, ultima + 70);                // mais uma pessoa que entre ainda cabe
}

// ------------------------------------------------------------------ as minhas
// Grandes: lado a lado no alto ou embaixo do jogo, a vida cresce para a direita e a mana, ao contrario; o meio pode ter icones.
// Pequenas: uma em cima da outra, com um coracao e um raio do lado.
// forte: o canal c (2 vermelho, 0 azul) bem acima dos outros dois.
static bool forte(const uint8_t *p, int c) { return p[c] > (c ? 125 : 100) && p[c] - std::max(p[1], p[2 - c]) > (c ? 55 : 42); }

// o alto da barra pequena de vida que passa por este ponto, se a de mana esta embaixo e o coracao do lado
std::optional<Lista::Minhas> Lista::pequena(const Quadro &q, int x, int y) {
    // altura: leva `de` ao alto da faixa da cor c na coluna x + 6 e conta as linhas dela. A de vida tem de 6 a 11 linhas; a de mana,
    // de 6 a 12, e comeca de 10 a 14 linhas abaixo. lado: o vermelho do coracao, de 4 a 16 px a esquerda; fora: a coluna 3 px a
    // esquerda, que fica entre o coracao e a barra e nao e vermelha.
    auto altura = [&](int &de, int c) { int n = 0; while (de > 1 && forte(q.em(x + 6, de - 1), c)) de--; while (de + n < q.h - 1 && n < 14 && forte(q.em(x + 6, de + n), c)) n++; return n; };
    int de = y, n = altura(de, 2); if (n < 6 || n > 11) return std::nullopt;
    int m = de + 15; if (m + 8 >= q.h || !forte(q.em(x + 6, m), 0)) return std::nullopt;
    int k = altura(m, 0); if (k < 6 || k > 12 || m - de < 10 || m - de > 14 || m + k - de < 18) return std::nullopt;
    int lado = 0, fora = 0; for (int j = de; j < de + 9; j++) { for (int i = 4; i < 17; i++) lado += forte(q.em(x - i, j), 2); fora += forte(q.em(x - 3, j), 2); }
    if (lado < 15 || fora > 2) return std::nullopt;
    return Minhas{x - 1, m - 12, PEQUENA, 0};
}

// a ponta da barra: num video a cor dela comeca apagada, mas a borda escura continua la
static int ponta(const Quadro &q, int x, int y, int passo) {
    for (int k = 0; k < 10 && x + (k + 1) * passo > 0 && x + (k + 1) * passo < q.w; k++) if (claro(q.em(x + (k + 1) * passo, y)) < 50) return x + k * passo;
    return x;
}

// Procura as minhas barras no quadro inteiro, linha por linha. Grandes: um trecho com a cor da vida e outro com a da mana na mesma linha,
// a mais de 300 px um do outro, cada um embaixo de uma linha escura do mesmo comprimento. Pequenas: um trecho vermelho de 20 a 94 px que
// passa em pequena(). CORRE: quantos px seguidos da cor fazem um trecho.
void Lista::procurar_minhas(const Quadro &q, const std::optional<std::array<int, 2>> &inventario) {
    const int CORRE = 40; Minhas melhor{};
    for (int y = 1; y + 26 < q.h; y++) {
        std::vector<int> vida, mana; int v = 0, m = 0, r = 0;
        for (int x = 0; x < q.w; x++) {
            const uint8_t *p = q.em(x, y + 2);
            if (de_vida(p)) { if (++v == CORRE) vida.push_back(ponta(q, x - CORRE + 1, y + 2, -1)); } else v = 0;
            if (de_mana(p)) m++; else { if (m >= CORRE) mana.push_back(ponta(q, x - 1, y + 2, 1)); m = 0; }
            if (forte(p, 2)) r++; else {
                if (r >= 20 && r <= PEQUENA + 2 && x - r > 16 && x - r + PEQUENA < q.w && !melhor.l) if (auto p = pequena(q, x - r, y + 2)) melhor = *p;
                r = 0;
            }
        }
        for (int a : vida) for (int b : mana) if (b - a > 300 && a > 0) {
            // a linha escura em cima vai de ponta a ponta de cada uma
            auto borda = [&](int x, int passo) { int l = 0, claros = 0; for (; claros < 3 && x + l * passo > 0 && x + l * passo < q.w; l++) claros = claro(q.em(x + l * passo, y - 1)) < 46 ? 0 : claros + 1; return l - claros; };
            int A = borda(a, 1), B = borda(b, -1); if (A > b - a - 10 && B > b - a - 10) A = B = (b - a - 6) / 2;    // o vao entre elas tambem e escuro
            // cada uma com 150 px ou mais, as duas do mesmo tamanho (ate 14 px de diferenca) e sem passar uma por cima da outra;
            // nas quatro linhas de baixo, a cor e a borda conferem em 11 de 12 pontos
            if (A < 150 || std::abs(A - B) > 14 || a + A > b - B + 8) continue;
            int cor = 0; for (int j = 1; j < 5; j++) cor += de_vida(q.em(a + 8, y + j)) + de_mana(q.em(b - 8, y + j)) + (claro(q.em(a - 1, y + j)) < 50);
            if (cor >= 11 && A > melhor.l) melhor = {a, y, A, b};
        }
        if (melhor.fim) break;
    }
    // as pequenas ficam sempre no mesmo lugar em relacao ao inventario (60 px a esquerda e 30 px acima do canto achado); num video reduzido, nao
    if (melhor.fim || (melhor.l && inventario && std::abs(melhor.x + 60 - (*inventario)[0]) < 5 && std::abs(melhor.y + 30 - (*inventario)[1]) < 6)) minhas = melhor;
}

// Le as minhas barras onde foram achadas: ate que coluna cada uma tem cor, em % da largura. false: nao estao mais la.
bool Lista::ver_minhas(const Quadro &q) {
    const auto [x, y, l, fim] = *minhas; int vida = 0, mana = 0;
    if (fim) {
        int borda = 0, n = 0; for (int k = 4; k < l - 4; k += 4, n += 2) borda += (claro(q.em(x + k, y - 1)) < 50) + (claro(q.em(fim - k, y - 1)) < 50);
        if (borda < .8 * n) return false;            // uma janela na frente, ou elas mudaram de lugar
        auto tem = [&](int k, bool (*cor)(const uint8_t *)) { return cor(q.em(k, y + 1)) + cor(q.em(k, y + 2)) + cor(q.em(k, y + 3)) > 1; };
        for (int k = 0; k < l; k++) { if (tem(x + k, de_vida)) vida = k + 1; if (tem(fim - k, de_mana)) mana = k + 1; }
    } else {                                         // so a metade de baixo conta: em cima, o vazio da mana tambem e azul
        auto ler = [&](int de, int c) {
            int f = 0; for (int k = 0; k < l; k++) { int v = 0; for (int j = de; j < de + 3; j++) v += forte(q.em(x + k, j), c); if (v > 1) f = k + 1; }
            return f;
        };
        vida = ler(y + 5, 2), mana = ler(y + 17, 0); if (!forte(q.em(x + 3, y + 5), 2) || !forte(q.em(x + 3, y + 17), 0)) return false;
    }
    eu = {std::min(100, (int)std::lround(100. * vida / l)), std::min(100, (int)std::lround(100. * mana / l))}; return true;
}

std::string Lista::estado() const {
    return (painel ? "painel Party List com " + std::to_string(gente.size()) : std::string("não achei o painel Party List")) + (eu.vida < 0 ? "; não achei as minhas barras" : "; as minhas também");
}
