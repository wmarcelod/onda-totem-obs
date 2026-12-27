// A leitura de um quadro do jogo, so pela imagem. A entrada e Visao::ler, chamada pela thread de leitura do filtro (20 quadros
// por segundo) e pelo programa de teste. Entra o quadro (BGRA) e a hora dele, em segundos; sai uma Leitura: a casa de quem joga,
// quem da party esta em cada casa, as magic walls de pe e, no quadro em que ela aparece, a onda do totem. O que ja foi achado (a
// janela do jogo, o minimapa, o lugar, os nomes) fica guardado na Visao de um quadro para o outro.
//
// A ordem, em Visao::ler:
//  1. procurar_janela, enquanto nao ha janela do jogo: o retangulo 15 x 11 em que a imagem mexe. Sem ela a leitura para aqui.
//  2. O lugar. pelo_chao compara o chao da janela com o desenho de chao.h (Chao::olhar, perto e procurar). Quando acerta,
//     conferir_mapa so ve se o minimapa mostra o mesmo lugar, para servir de reserva. Quando falha, achar_lugar le o lugar pelo
//     minimapa: procurar_mapa (com molduras e comparar) na primeira vez, depois so as casas em volta, e outro_andar para a escada.
//  3. Sem lugar ha mais de 1 s, so conta as barras de vida de quem nao e da party e sai.
//  4. ler_gente: barras acha as barras de vida, nota_nome e ler_nome leem o nome em cima de cada uma e votar aceita um nome novo.
//     Mede tambem quanto a tela esta no meio de um passo (fx, fy), que a onda e as magic walls usam.
//  5. ver_onda: as casas que ficaram rosa de um quadro para o outro, contra o cone de cada lado (Mapa::pega).
//  6. ver_muros: a figura da magic wall em cada casa da tela, contra os modelos de muro.h.
// Os passos 4 e 6 ficam de fora no quadro em que o chao, que vinha dando o lugar, falhou e o minimapa nao serviu de reserva.
//
// As notas de "parece" (chao, nome, escudo, magic wall, onda) vao ate 1, e mais alto e melhor. A do minimapa (comparar) e uma
// diferenca: 0 igual, 1 nada a ver. Os prazos sao em segundos; as distancias, em casas do jogo ou em px da imagem.
#define NOMINMAX
#include "visao.h"
#include <chrono>
#include "mapa.h"
#include "muro.h"
#include "chao.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <tuple>
#include <xmmintrin.h>
#include <windows.h>

static const int DX[4] = {0, 1, 0, -1}, DY[4] = {-1, 0, 1, 0};      // um passo para cada lado: 0 norte, 1 leste, 2 sul, 3 oeste
static const int ALCANCE = 16;                       // casas do cone: ate onde a onda vai, contadas do totem
static const int LINHAS = 13, BASE = 10;             // linhas de uma letra; a base fica embaixo da linha 9
static const int BARRA = 31, MEIO = 15, SOBE = 3;    // a barra de vida: 31 x 4 px, com o meio a 15 px do canto; a base do nome fica 3 linhas acima dela
// o meio (x) e o alto (y) da barra de vida de um jogador e de um bicho, contados do canto da janela do jogo
static const double JOGADOR[2] = {7.27, 4.73}, BICHO[2] = {7.52, 4.92};      // a barra de quem esta na casa do meio, em casas
static const double PERDE = .62;                      // o quanto o minimapa ja achado pode diferir do mapa (1 - correlacao): acima disto a leitura do quadro nao vale
static const double MAL = .52;                        // acima disto por MAL_S segundos, o lugar nao e mais este
static const double MAL_S = 2;
// Notas do chao (correlacao, ate 1). CHAO_BOM: a partir dela o chao diz o lugar. CHAO_MIN: abaixo dela a leitura do quadro nao
// vale, e com CHAO_S segundos assim o chao esta perdido. CHAO_FOLGA: quanto o melhor lugar do mapa todo tem de ganhar do segundo.
static const double CHAO_BOM = .42, CHAO_MIN = .28, CHAO_FOLGA = .12, CHAO_S = .6;      // o quanto a janela do jogo se parece com o chao do lugar
// IGUAL: com menos que isto de diferenca, o minimapa sozinho confirma o lugar. CERTO_S: por quantos segundos o lugar confirmado vale sem nova prova
// (na hunt de 27/12, a party ficou no maximo 2 s sem o chao)
static const double IGUAL = .05, CERTO_S = 10;
// FORA: com mais desta parte do minimapa caindo onde o mapa nao tem nada, o lugar e outro. NOME_BOM: a nota do nome para dizer que o bicho e daqui;
// BICHO_S: por quantos segundos ter visto o bicho confirma o lugar que o minimapa da.
static const double FORA = .2, NOME_BOM = .6, BICHO_S = 3;
static const double PARECE = .4;                     // o quanto o minimapa pode diferir do mapa (1 - correlacao) para ser aceito numa procura
// o tamanho do minimapa na imagem, em px, e o ponto dele em que fica quem joga
static const int MAPA_LARG = 106, MAPA_ALT = 109, CENTRO_X = 53, CENTRO_Y = 54;      // a casa da pessoa comeca aqui no zoom 1, e um pouco antes nos maiores

static inline int brilho(const uint8_t *p) { return std::max({p[0], p[1], p[2]}); }       // o canal mais forte do ponto, de 0 a 255
static int divide(int a, int b) { int q = a / b; return (a % b != 0 && (a < 0) != (b < 0)) ? q - 1 : q; }     // divisao inteira, para baixo tambem nos negativos
static double resto(double v) { return v - std::floor(v + .5); }      // quanto v passa do inteiro mais perto, de -0,5 a 0,5: a fracao de casa

// ------------------------------------------------------------------ mapa
// Abre o desenho do minimapa: cada andar vem em pares (quantas casas seguidas, o indice da cor). `suaves` e o mesmo desenho com
// cada casa misturada com as 8 vizinhas (pesos 1, 2, 1), que e como ele aparece em video comprimido.
Mapa::Mapa() : x0(MAPA_X), y0(MAPA_Y), w(MAPA_W), h(MAPA_H) {
    for (auto &a : MAPA) {
        auto &v = andares[a.z];
        v.reserve((size_t)w * h);
        for (size_t i = 0; i + 1 < a.n; i += 2) v.insert(v.end(), a.dados[i], a.dados[i + 1]);
    }
    for (auto &t : TOTENS) totens.push_back({t[0], t[1], t[2]});
    for (auto &[z, v] : andares) {
        auto &s = suaves[z]; s.assign(v.size() * 3, 0);
        for (int y = 1; y + 1 < h; y++) for (int x = 1; x + 1 < w; x++) for (int k = 0; k < 3; k++) {
            int t = 0; for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) t += (2 - std::abs(i)) * (2 - std::abs(j)) * MAPA_CORES[v[(size_t)(y + i) * w + x + j]][k];
            s[((size_t)y * w + x) * 3 + k] = (uint8_t)(t / 16);
        }
    }
}
const uint8_t *Mapa::bgr(int x, int y, int z, bool suave) const {
    static const uint8_t preto[3] = {0, 0, 0};
    auto a = suaves.find(z);
    if (a == suaves.end() || x < x0 || y < y0 || x >= x0 + w || y >= y0 + h) return preto;
    return suave ? &a->second[((size_t)(y - y0) * w + x - x0) * 3] : MAPA_CORES[cor(x, y, z)];
}

bool Mapa::segura(const Casa &c) const {
    for (auto &p : PAREDES) {                        // um retangulo de letras para cada trecho de andar; '#' e a casa que segura a onda
        int i = c[1] - p.y0, j = c[0] - p.x0;
        if (p.z == c[2] && i >= 0 && j >= 0 && i < p.h && j < p.w && p.casas[(size_t)i * p.w + j] == '#') return true;
    }
    return false;
}

// O caminho da onda, do totem t ate a casa que fica `frente` casas adiante e `desvio` para o lado: uma casa para cada casa de
// avanco, numa reta. A ultima e a propria casa de chegada.
std::vector<Casa> Mapa::linha(const Casa &t, int lado, int frente, int desvio) {
    std::vector<Casa> r;
    for (int k = 1; k <= frente; k++) {
        int d = divide(desvio * k, frente);          // arredonda sempre para o oeste e para o norte
        if (DX[lado]) r.push_back({t[0] + k * DX[lado], t[1] + d, t[2]});
        else r.push_back({t[0] + d, t[1] + k * DY[lado], t[2]});
    }
    return r;
}

// A onda do lado `lado` pega a casa c? Sim, se c esta no cone de algum totem do andar (de 1 a ALCANCE casas a frente, e para o
// lado no maximo o tanto que esta a frente) e nenhuma casa do caminho e parede ou esta em `muros`, as magic walls com que se conta.
bool Mapa::pega(const Casa &c, int lado, const std::set<Casa> &muros) const {
    for (auto &t : totens) {
        if (t[2] != c[2]) continue;
        int vx = c[0] - t[0], vy = c[1] - t[1], frente = vx * DX[lado] + vy * DY[lado], desvio = DX[lado] ? vy : vx;
        if (frente < 1 || frente > ALCANCE || std::abs(desvio) > frente) continue;
        bool livre = true;
        for (auto &p : linha(t, lado, frente, desvio)) if (segura(p) || muros.count(p)) { livre = false; break; }
        if (livre) return true;
    }
    return false;
}

// ------------------------------------------------------------------ chao
// divide cada ponto pela claridade media em volta: a luz do personagem, que muda de pessoa para pessoa, sai da conta
// a: os tres canais de cor; m: 1 nos pontos que valem. A media e de 11 x 11 pontos (R = 5 para cada lado), passada duas vezes.
static void sem_luz(std::vector<float> *a, const std::vector<float> &m, int w, int h) {
    const int R = 5; std::vector<float> s(m.size()), n(m), o(m.size());
    for (size_t i = 0; i < s.size(); i++) s[i] = (a[0][i] + a[1][i] + a[2][i]) * m[i];
    for (auto *v : {&s, &n}) for (int passe = 0; passe < 2; passe++) {
        for (int y = 0; y < h; y++) { const float *p = &(*v)[(size_t)y * w]; float t = 0; for (int x = -R; x < w; x++) { if (x + R < w) t += p[x + R]; if (x - R - 1 >= 0) t -= p[x - R - 1]; if (x >= 0) o[(size_t)y * w + x] = t; } }
        std::vector<float> t(w, 0);
        for (int y = -R; y < h; y++) for (int x = 0; x < w; x++) { if (y + R < h) t[x] += o[(size_t)(y + R) * w + x]; if (y - R - 1 >= 0) t[x] -= o[(size_t)(y - R - 1) * w + x]; if (y >= 0) (*v)[(size_t)y * w + x] = t[x]; }
    }
    for (size_t i = 0; i < s.size(); i++) { const float g = m[i] ? 3 * n[i] / std::max(s[i], 1e-3f) : 0; for (int k = 0; k < 3; k++) a[k][i] *= g; }
}

static int valor(char c) { return c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : 63; }
std::array<uint8_t, 3> Chao::cor(int x, int y, int i, int j, int andar) {
    for (auto &c : CHAOS) if (c.z == andar && x >= c.x && y >= c.y && x < c.x + c.w && y < c.y + c.h) {
        const char *p = c.linhas[(y - c.y) * 2 + j] + ((x - c.x) * 2 + i) * 3; return {(uint8_t)(valor(p[0]) * 2), (uint8_t)(valor(p[1]) * 2), (uint8_t)(valor(p[2]) * 2)};
    }
    return {};
}

// Abre o desenho do chao: 2 x 2 pontos por casa, 3 letras por ponto (um numero de 0 a 63 para cada canal de cor; 0 no primeiro:
// chao desconhecido). Dobra para 4 x 4 pontos por casa, tira a luz e monta `casas`, a lista de onde procurar() tenta.
Chao::Chao() : z(CHAOS[0].z) {
    for (auto &t : tela) t.assign((size_t)L * A, 0);
    vale.assign((size_t)L * A, 1);
    for (auto &c : CHAOS) {
        const int W = c.w * 2, H = c.h * 2, rl = W * 2, ra = H * 2;
        auto &d = andares.emplace_back(Andar{c.z, c.x, c.y, rl, ra, {}, {}, {}}); auto &ref = d.ref; auto &sabe = d.sabe;
        auto em = [&](int x, int y, int k) { return valor(c.linhas[std::clamp(y, 0, H - 1)][std::clamp(x, 0, W - 1) * 3 + k]); };
        sabe.assign((size_t)rl * ra, 0); for (auto &r : ref) r.assign(sabe.size(), 0);
        for (int y = 0; y < ra; y++) for (int x = 0; x < rl; x++) {
            if (!em(x / 2, y / 2, 0)) continue;
            // entre dois pontos do desenho, a mistura dos vizinhos (3/4 e 1/4)
            const int vx = x / 2 + (x % 2 ? 1 : -1), vy = y / 2 + (y % 2 ? 1 : -1); size_t i = (size_t)y * rl + x; sabe[i] = 1;
            for (int k = 0; k < 3; k++) {
                float a = (float)em(x / 2, y / 2, k), b = (float)em(vx, y / 2, k), c = (float)em(x / 2, vy, k), d = (float)em(vx, vy, k);
                if (!b) b = a; if (!c) c = a; if (!d) d = a;
                ref[k][i] = (9 * a + 3 * b + 3 * c + d) / 16;
            }
        }
        sem_luz(ref, sabe, rl, ra);
        // a casa entra na lista se o chao dela e conhecido e o de mais de 90 das 165 casas da tela em volta dela tambem
        for (int y = 5; y + 6 <= c.h; y++) for (int x = 7; x + 8 <= c.w; x++) {
            int n = 0; for (int j = 0; j < 11; j++) for (int i = 0; i < 15; i++) n += sabe[(size_t)((y - 5 + j) * 4) * rl + (x - 7 + i) * 4] > 0;
            if (n > 90 && sabe[(size_t)(y * 4) * rl + x * 4] > 0) d.casas.push_back({x, y});
        }
    }
}

// Reduz a janela do jogo (canto jx, jy e tamanho jw, jh, em px da imagem) a L x A pontos, cada um a media de 6 x 6 amostras.
// Depois zera o que um efeito cobre e tira a luz. O resultado fica em `tela` e `vale`, para nota().
void Chao::olhar(const Quadro &q, double jx, double jy, double jw, double jh) {
    const double pw = jw / L, ph = jh / A;
    std::vector<int> px; for (int i = 0; i < L; i++) for (int k = 0; k < 6; k++) px.push_back(std::clamp((int)(jx + (i + (k + .5) / 6) * pw), 0, q.w - 1) * 4);
    for (int j = 0; j < A; j++) {
        int s[L][3] = {};
        for (int k = 0; k < 6; k++) {
            const uint8_t *p = q.em(0, std::clamp((int)(jy + (j + (k + .5) / 6) * ph), 0, q.h - 1));
            for (int i = 0, n = 0; i < L; i++) for (int m = 0; m < 6; m++, n++) { const uint8_t *c = p + px[n]; s[i][0] += c[0]; s[i][1] += c[1]; s[i][2] += c[2]; }
        }
        for (int i = 0; i < L; i++) for (int c = 0; c < 3; c++) tela[c][(size_t)j * L + i] = s[i][c] / 36.f;
    }
    // onda, magia e golpe: muito mais claros ou coloridos que o chao a mesma distancia da pessoa
    // anel: a distancia ao meio da tela, em casas (0 a 7). base: o brilho que um terco dos pontos do anel nao passa, tido como o
    // do chao. Sai o ponto mais de 1,9 vez mais claro que a base, ou com mais de 0,75 dela entre o canal mais forte e o mais fraco.
    std::vector<float> anel[8]; auto dist = [](int x, int y) { return std::min(7, (int)(std::hypot(x + .5 - L / 2, y + .5 - A / 2) / 4)); };
    auto claro = [&](size_t i) { return std::max({tela[0][i], tela[1][i], tela[2][i]}); };
    for (int y = 0; y < A; y++) for (int x = 0; x < L; x++) anel[dist(x, y)].push_back(claro((size_t)y * L + x));
    float base[8]; for (int k = 0; k < 8; k++) { std::nth_element(anel[k].begin(), anel[k].begin() + anel[k].size() / 3, anel[k].end()); base[k] = std::max(8.f, anel[k][anel[k].size() / 3]); }
    for (int y = 0; y < A; y++) for (int x = 0; x < L; x++) {
        const size_t i = (size_t)y * L + x; const float c = claro(i), b = base[dist(x, y)];
        // a casa do meio e o nome em cima dela sao a propria pessoa
        vale[i] = c < 1.9f * b && c - std::min({tela[0][i], tela[1][i], tela[2][i]}) < .75f * b && !(x >= 28 && x < 32 && y >= 16 && y < 28);
        for (auto &t : tela) t[i] *= vale[i];
    }
    sem_luz(tela, vale, L, A);
}

// A correlacao (-1 a 1) entre a tela e o chao conhecido, com o canto da tela no ponto (cx, cy) do desenho. So contam os pontos
// que valem dos dois lados. salto: olha uma linha a cada `salto`. Devolve -1 se sobra menos de um quarto da tela para comparar,
// ou se a tela ou o chao dali e quase de uma cor so.
float Chao::nota(const Andar &d, int cx, int cy, int salto) const {
    const int rl = d.rl, ra = d.ra;
    if (cx <= -L || cy <= -A || cx >= rl || cy >= ra) return -1;
    float n = 0, sa[3] = {}, sb[3] = {}, aa = 0, bb = 0, ab = 0;
    for (int j = std::max(0, -cy); j < std::min(A, ra - cy); j += salto) {
        const int i0 = (std::max(0, -cx) + 3) / 4 * 4, i1 = std::min(L, rl - cx) / 4 * 4;
        const float *m = &d.sabe[(size_t)(cy + j) * rl] + cx, *u = &vale[(size_t)j * L]; __m128 N = _mm_setzero_ps(), X = N, Y = N, Z = N;
        for (int i = i0; i < i1; i += 4) N = _mm_add_ps(N, _mm_mul_ps(_mm_loadu_ps(m + i), _mm_loadu_ps(u + i)));
        for (int k = 0; k < 3; k++) {
            const float *b = &d.ref[k][(size_t)(cy + j) * rl] + cx, *a = &tela[k][(size_t)j * L]; __m128 SA = _mm_setzero_ps(), SB = SA;
            for (int i = i0; i < i1; i += 4) {
                __m128 v = _mm_mul_ps(_mm_loadu_ps(a + i), _mm_loadu_ps(m + i)), r = _mm_mul_ps(_mm_loadu_ps(b + i), _mm_loadu_ps(u + i));
                SA = _mm_add_ps(SA, v); SB = _mm_add_ps(SB, r); X = _mm_add_ps(X, _mm_mul_ps(v, v)); Y = _mm_add_ps(Y, _mm_mul_ps(r, r)); Z = _mm_add_ps(Z, _mm_mul_ps(v, r));
            }
            alignas(16) float f[4]; _mm_store_ps(f, SA); sa[k] += f[0] + f[1] + f[2] + f[3]; _mm_store_ps(f, SB); sb[k] += f[0] + f[1] + f[2] + f[3];
        }
        alignas(16) float f[4]; _mm_store_ps(f, N); n += f[0] + f[1] + f[2] + f[3]; _mm_store_ps(f, X); aa += f[0] + f[1] + f[2] + f[3];
        _mm_store_ps(f, Y); bb += f[0] + f[1] + f[2] + f[3]; _mm_store_ps(f, Z); ab += f[0] + f[1] + f[2] + f[3];
    }
    if (n * salto < .25f * L * A) return -1;
    for (int k = 0; k < 3; k++) aa -= sa[k] * sa[k] / n, bb -= sb[k] * sb[k] / n, ab -= sa[k] * sb[k] / n;
    return aa < .003f * n || bb < .003f * n ? -1 : ab / std::sqrt(aa * bb);
}

// O melhor encaixe da tela perto de (x, y), a casa do meio: tenta cada quarto de casa ate `alcance` quartos para cada lado.
// freio: desconto na nota por casa de distancia, ao quadrado; so serve para escolher, a nota devolvida vai sem ele. Devolve um
// Lugar com nota -1 se nenhum ponto deu resposta.
Chao::Lugar Chao::perto(double x, double y, int alcance, float freio) const {
    auto d = std::find_if(andares.begin(), andares.end(), [&](auto &a) { return a.z == z; }); if (d == andares.end()) return {};
    const int cx = (int)std::lround((x - d->x0 - 7) * 4), cy = (int)std::lround((y - d->y0 - 5) * 4), n = 2 * alcance + 1;
    std::vector<float> v((size_t)n * n, -1); int m = 0;
    for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) { 
        const int k = j * n + i, di = i - alcance, dj = j - alcance; v[k] = nota(*d, cx + di, cy + dj, 2);
        if (v[k] >= 0) v[k] = std::max(0.f, v[k] - freio * (di * di + dj * dj) / 16);
        if (v[k] > v[m]) m = k;
    }
    const int i = m % n, j = m / n; if (v[m] < 0) return {};
    // entre dois quartos: o alto da parabola
    auto pico = [](float a, float b, float c) { float d = a - 2 * b + c; return a < 0 || c < 0 || d > -1e-5f ? 0. : std::clamp(.5 * (a - c) / d, -.5, .5); };
    double fx = i > 0 && i + 1 < n ? pico(v[m - 1], v[m], v[m + 1]) : 0, fy = j > 0 && j + 1 < n ? pico(v[m - n], v[m], v[m + n]) : 0;
    const int di = i - alcance, dj = j - alcance;
    return {v[m] + freio * (di * di + dj * dj) / 16, (cx + i - alcance + fx) / 4 + 7 + d->x0, (cy + j - alcance + fy) / 4 + 5 + d->y0, z};
}

// O melhor encaixe nos dois andares: a tela com o meio em cada casa de `casas`. segunda: a melhor nota a mais de uma casa da
// vencedora. Quem chama so aceita se a vencedora ganha dela por CHAO_FOLGA: assim um lugar parecido com outro nao engana.
Chao::Lugar Chao::procurar(double &segunda) const {
    // por alto, uma casa sim e outra nao e uma linha a cada quatro; depois as 40 melhores e as quatro vizinhas de cada uma, com mais linhas
    std::vector<std::tuple<float, const Andar *, int, int>> alto; std::vector<Lugar> v; Lugar r; segunda = -1;
    for (auto &d : andares) for (auto &c : d.casas) if ((c[0] + c[1]) % 2 == 0) alto.push_back({nota(d, (c[0] - 7) * 4, (c[1] - 5) * 4, 4), &d, c[0], c[1]});
    const size_t n = std::min<size_t>(40, alto.size()); std::partial_sort(alto.begin(), alto.begin() + n, alto.end(), [](auto &a, auto &b) { return std::get<0>(a) > std::get<0>(b); });
    for (size_t i = 0; i < n; i++) for (auto [dx, dy] : {std::pair{0, 0}, {0, -1}, {1, 0}, {0, 1}, {-1, 0}}) {
        const auto &[por_alto, d, x, y] = alto[i];
        v.push_back({nota(*d, (x + dx - 7) * 4, (y + dy - 5) * 4, 2), (double)x + dx + d->x0, (double)y + dy + d->y0, d->z}); if (v.back().nota > r.nota) r = v.back();
    }
    for (auto &l : v) if (l.z != r.z || std::max(std::abs(l.x - r.x), std::abs(l.y - r.y)) > 1) segunda = std::max(segunda, l.nota);
    return r;
}

// ------------------------------------------------------------------ letras: a mesma fonte do jogo, desenhada pelo Windows
// Desenha cada letra (codigos 32 a 126) em Verdana negrito de 11 px, sem suavizar, e guarda a tinta e o contorno de 1 px em
// volta dela. ok: o M saiu desenhado (mais de 20 pontos de tinta).
Fonte::Fonte() {
    HDC dc = CreateCompatibleDC(nullptr);
    HFONT f = CreateFontA(-11, 0, 0, 0, FW_BOLD, 0, 0, 0, ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, DEFAULT_PITCH, "Verdana");
    BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = 40; bi.bmiHeader.biHeight = -24; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    void *bits = nullptr; HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (dc && f && bm) {
        HGDIOBJ a = SelectObject(dc, f), b = SelectObject(dc, bm);
        SetTextColor(dc, 0xffffff); SetBkMode(dc, TRANSPARENT); SetTextAlign(dc, TA_BASELINE | TA_LEFT);
        for (int c = 32; c < 127; c++) {
            memset(bits, 0, 40 * 24 * 4);
            char s[2] = {(char)c, 0}; SIZE t{}; GetTextExtentPoint32A(dc, s, 1, &t);
            TextOutA(dc, 4, 14, s, 1); GdiFlush();
            Letra &l = letras[c]; l.avanco = t.cx; l.larg = t.cx + 2; l.tinta.assign((size_t)l.larg * LINHAS, 0); l.borda = l.tinta;
            for (int y = 0; y < LINHAS; y++) for (int x = 0; x < l.larg; x++)
                l.tinta[(size_t)y * l.larg + x] = (((uint32_t *)bits)[(size_t)(y + 14 - BASE) * 40 + x + 3] & 0xffffff) != 0;
            for (int y = 0; y < LINHAS; y++) for (int x = 0; x < l.larg; x++) if (!l.tinta[(size_t)y * l.larg + x])
                for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++)
                    if (y + i >= 0 && y + i < LINHAS && x + j >= 0 && x + j < l.larg && l.tinta[(size_t)(y + i) * l.larg + x + j]) l.borda[(size_t)y * l.larg + x] = 1;
            ok = ok || (c == 'M' && std::count(l.tinta.begin(), l.tinta.end(), 1) > 20);
        }
        SelectObject(dc, a); SelectObject(dc, b);
    }
    DeleteObject(bm); DeleteObject(f); DeleteDC(dc);
}
int Fonte::largura(const std::string &s) const { int w = 0; for (unsigned char c : s) w += letras[c < 128 ? c : '?'].avanco; return w; }

// ------------------------------------------------------------------ barras de vida
// A cor da parte cheia de uma barra de vida: V verde, A amarelo, R vermelho; 0 se nao e nenhuma das tres, e entao nao e uma barra.
static char cor_de_vida(int b, int g, int r) {
    if (g > 60 && g > r * 1.06 && g > b * 1.06) return 'V';
    if (std::min(r, g) > 60 && b < .6 * std::min(r, g) && std::abs(r - g) < .25 * std::max(r, g)) return 'A';
    return r > 60 && r > 1.7 * g && r > 1.7 * b ? 'R' : 0;
}

static const uint8_t ESCUDOS[2][144] = {                  // brilho do escudo de lider e do de membro, 12 x 12
    {92, 51, 112, 108, 121, 112, 100, 94, 101, 55, 88, 89, 51, 255, 67, 55, 53, 58, 51, 55, 55, 250, 51, 105, 48, 217, 255, 255, 255, 254, 253, 248, 247, 216, 56, 91, 44, 216, 216, 239, 255, 253, 246, 106, 75, 197, 59, 104, 46, 223, 222, 211, 225, 255, 215, 196, 90, 205, 60, 88, 50, 217, 218, 97, 191, 189, 202, 92, 184, 205, 59, 71, 96, 87, 199, 234, 118, 206, 96, 210, 202, 85, 112, 89, 92, 74, 175, 237, 250, 97, 231, 222, 193, 78, 97, 89, 105, 113, 70, 215, 245, 255, 236, 197, 71, 114, 95, 94, 98, 119, 119, 71, 232, 255, 223, 84, 116, 97, 94, 89, 100, 107, 114, 117, 47, 36, 56, 96, 95, 94, 90, 92, 88, 93, 96, 99, 106, 109, 90, 90, 89, 91, 85, 87},
    {70, 43, 82, 75, 77, 74, 72, 66, 69, 43, 73, 75, 41, 87, 56, 54, 58, 42, 42, 51, 46, 123, 53, 74, 45, 110, 158, 240, 244, 255, 214, 162, 146, 127, 62, 71, 45, 121, 166, 223, 248, 255, 216, 96, 68, 121, 60, 74, 34, 113, 156, 170, 191, 255, 142, 194, 101, 103, 52, 75, 31, 104, 146, 89, 195, 142, 201, 107, 153, 113, 58, 68, 69, 42, 142, 200, 84, 201, 89, 168, 161, 53, 74, 71, 67, 41, 128, 203, 231, 80, 218, 180, 162, 57, 81, 84, 74, 72, 33, 178, 220, 255, 219, 187, 55, 83, 80, 84, 73, 74, 73, 48, 190, 242, 201, 60, 74, 74, 79, 81, 81, 81, 87, 80, 32, 30, 25, 74, 74, 75, 83, 83, 74, 78, 86, 83, 82, 85, 74, 79, 83, 87, 79, 77}};

// quanto a figura neste canto parece o escudo da party: a correlacao do brilho dos 12 x 12 px com cada modelo, a maior (ate 1)
static double parece_escudo(const Quadro &q, int x, int y) {
    if (x < 0 || y < 0 || x + 12 > q.w || y + 12 > q.h) return 0;
    double melhor = 0;
    for (auto &e : ESCUDOS) {
        double sa = 0, sb = 0, aa = 0, bb = 0, ab = 0;
        for (int k = 0; k < 144; k++) { double u = brilho(q.em(x + k % 12, y + k / 12)), v = e[k]; sa += u; sb += v; aa += u * u; bb += v * v; ab += u * v; }
        aa -= sa * sa / 144; bb -= sb * sb / 144; ab -= sa * sb / 144;
        if (aa > 0) melhor = std::max(melhor, ab / std::sqrt(aa * bb));
    }
    return melhor;
}

// As barras de vida na janela do jogo. Uma barra e uma moldura escura de 31 x 4 px com duas linhas de cor por dentro. De cada
// uma devolve o canto (px da imagem), a % cheia, a cor e se tem o escudo da party ao lado; sem escudo, nao e da party.
std::vector<Barra> Visao::barras(const Quadro &q) const {
    std::vector<Barra> r;
    int X0 = std::max(1, (int)janela->x), Y0 = std::max(16, (int)janela->y);
    int X1 = std::min(q.w - 1, (int)(janela->x + janela->w)), Y1 = std::min(q.h - 6, (int)(janela->y + janela->h) - 4);
    const int ESCURO = 58;                           // brilho (0 a 255) abaixo do qual o ponto e da moldura
    int larg = X1 - X0;
    if (larg < 100 || Y1 - Y0 < 80) return r;        // janela pequena demais, em px
    std::vector<uint8_t> v((size_t)larg * (Y1 - Y0 + 4));
    for (int y = Y0; y < Y1 + 4; y++) for (int x = 0; x < larg; x++) v[(size_t)(y - Y0) * larg + x] = (uint8_t)brilho(q.em(X0 + x, y));
    for (int y = Y0; y < Y1; y++) {
        const uint8_t *a = &v[(size_t)(y - Y0) * larg], *b = a + larg, *c = b + larg, *d = c + larg;
        int sa = 0, sd = 0;
        for (int x = 0; x < BARRA; x++) sa += a[x] < ESCURO, sd += d[x] < ESCURO;
        for (int x = 0; x + BARRA < larg; x++) {
            // a moldura: 27 ou mais dos 31 pontos escuros na linha de cima e na de baixo, e o miolo claro logo depois da borda
            if (sa >= 27 && sd >= 27 && b[x + 1] > 62 && c[x + 1] > 62 && b[x] < .7 * b[x + 1] && a[x + 1] < .7 * b[x + 1] && d[x + 1] < .7 * c[x + 1]) {
                int m[3] = {0, 0, 0}, n = 0;
                for (int k = 1; k < 5; k++) for (int j = 1; j < 3; j++, n++) for (int i = 0; i < 3; i++) m[i] += q.em(X0 + x + k, y + j)[i];
                for (int &k : m) k /= n;
                // cheia: quantos dos 29 pontos do miolo estao acesos, da esquerda para a direita (uma falha de 1 ponto passa). O
                // resto tem de ser escuro (80% dos pontos ou mais) e a borda direita tambem. vida = cheia / 29
                int alto = std::max({m[0], m[1], m[2]}), cheia = 0, falha = 0;
                for (int k = 1; k < 30; k++) {
                    if (std::max(b[x + k], c[x + k]) > std::max(48, alto / 2)) cheia += 1 + falha, falha = 0;
                    else if (++falha > 1) break;
                }
                int sobra = 0; for (int k = cheia + 2; k < 30; k++) sobra += b[x + k] < ESCURO + 12;
                bool fim = b[x + 30] < .75 * alto && c[x + 30] < .75 * alto;
                char cor = cor_de_vida(m[0], m[1], m[2]);
                if (cor && cheia > 0 && fim && sobra >= .8 * std::max(0, 28 - cheia)) {
                    Barra o{X0 + x, y, (int)std::lround(100. * cheia / 29), cor, false, (float)(sa + sd)};
                    bool repetida = false;           // a mesma barra de novo, a menos de 8 px de lado e 4 de altura: fica a de moldura mais escura
                    for (auto &e : r) if (std::abs(e.x - o.x) < 8 && std::abs(e.y - o.y) < 4) { repetida = true; if (o.firme > e.firme) e = o; break; }
                    if (!repetida) r.push_back(o);
                }
            }
            sa += (a[x + BARRA] < ESCURO) - (a[x] < ESCURO); sd += (d[x + BARRA] < ESCURO) - (d[x] < ESCURO);
        }
    }
    for (auto &b : r) b.escudo = parece_escudo(q, b.x + 25, b.y + 6) > .55;       // logo abaixo e a direita; .55: a nota minima do escudo
    return r;
}

// quanto o ponto parece a tinta do nome (0 a 1): claro como as letras e da cor da vida
// claro: o brilho das letras, de claridade(). Ate 28% dele o ponto vale 0, de 88% para cima vale 1; o de outra cor vale so 35%.
static inline float tinta(const uint8_t *p, char cor, float claro) {
    float v = (brilho(p) - .28f * claro) / (.6f * claro);
    int outro = cor == 'V' ? std::max(p[0], p[2]) - p[1] : cor == 'A' ? p[0] - std::min(p[1], p[2]) : cor == 'R' ? std::max(p[0], p[1]) - p[2] : -1;
    if (outro > 8) v *= .35f;
    return v < 0 ? 0 : v > 1 ? 1 : v;
}

// o percentil 85 do brilho numa faixa de 24 px de largura em volta de cx; no minimo 60, e 200 se a faixa cai fora da imagem
static float claridade(const Quadro &q, int cx, int y0) {      // o brilho das letras no meio do nome
    std::vector<int> v;
    for (int y = y0 + 3; y < y0 + BASE; y++) for (int x = std::max(0, cx - 12); x < std::min(q.w, cx + 12); x++) if (y >= 0) v.push_back(brilho(q.em(x, y)));
    if (v.empty()) return 200;
    std::nth_element(v.begin(), v.begin() + v.size() * 85 / 100, v.end());
    return (float)std::max(60, v[v.size() * 85 / 100]);
}

// Quanto o que esta escrito em cima da barra b parece `nome` (ate 1). Desenha o nome com a fonte, centrado na barra, e mede a
// tinta onde ha letra menos a tinta onde ha contorno; tenta 1 px para cada lado e fica com a melhor. Devolve 0 se menos de 20
// pontos de letra caem dentro da janela do jogo.
double Visao::nota_nome(const Quadro &q, const Barra &b, const std::string &nome) const {
    int w = fonte.largura(nome), x0 = b.x + MEIO - (w + 1) / 2 - 1, y0 = b.y - SOBE - BASE, L = w + 2;
    std::vector<uint8_t> m((size_t)L * LINHAS, 0);   // 1 tinta, 2 contorno
    int pen = 0;
    for (unsigned char c : nome) {
        const Letra &l = fonte.letras[c < 128 ? c : '?'];
        for (int y = 0; y < LINHAS; y++) for (int x = 0; x < l.larg && pen + x < L; x++) {
            size_t i = (size_t)y * l.larg + x; uint8_t &o = m[(size_t)y * L + pen + x];
            if (l.tinta[i]) o = 1; else if (l.borda[i] && !o) o = 2;
        }
        pen += l.avanco;
    }
    double melhor = 0; const float claro = claridade(q, b.x + MEIO, y0);
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
        double si = 0, sf = 0; int ni = 0, nf = 0;
        for (int y = 0; y < LINHAS; y++) for (int x = 0; x < L; x++) {
            uint8_t o = m[(size_t)y * L + x]; if (!o) continue;
            int X = x0 + x + dx, Y = y0 + y + dy;
            if (X < janela->x || Y < janela->y || X >= janela->x + janela->w || Y >= janela->y + janela->h) continue;
            float v = tinta(q.em(X, Y), b.cor, claro);
            if (o == 1) si += v, ni++; else sf += v, nf++;
        }
        if (ni >= 20) melhor = std::max(melhor, si / ni - sf / std::max(1, nf));
    }
    return melhor;
}

// Os bichos que so existem nos andares dos totens. Os outros quatro da hunt aparecem tambem na area vizinha, a oeste, e nao provam nada.
static const char *const SO_DAQUI[] = {"Meandering Mushroom", "Oozing Carcass", "Rotten Man-Maggot", "Sopping Carcass", "Radicular Totem"};
double Visao::bicho_daqui(const Quadro &q, const std::vector<Barra> &bs, int quantas) const {
    double melhor = 0;
    for (auto &b : bs) if (!b.escudo) {
        if (quantas-- <= 0) break;
        for (auto n : SO_DAQUI) melhor = std::max(melhor, nota_nome(q, b, n));
        if (melhor > .6) break;
    }
    return melhor;
}

// Le o nome em cima da barra b sem saber qual e. Para cada comeco possivel, acha a sequencia de letras de menor custo que vai
// dali ate o ponto igual do outro lado da barra. O custo e a tinta que falta onde a letra tem tinta, mais a que sobra no
// contorno e no vazio. Devolve o texto e a nota (ate 1); texto vazio se nada serve.
std::pair<std::string, double> Visao::ler_nome(const Quadro &q, const Barra &b) const {
    static const std::string LETRAS = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ '-";
    const int R = 95, L = 2 * R + 1;                 // a faixa lida: 95 px para cada lado do meio da barra
    int cx = b.x + MEIO, y0 = b.y - SOBE - BASE;
    if (y0 < 1 || cx - R < 0 || cx + R >= q.w) return {"", 0};
    std::vector<float> s((size_t)L * LINHAS); const float claro = claridade(q, cx, y0);
    for (int y = 0; y < LINHAS; y++) for (int x = 0; x < L; x++) {
        int X = cx - R + x;
        s[(size_t)y * L + x] = X < janela->x || X >= janela->x + janela->w ? 0 : tinta(q.em(X, y0 + y), b.cor, claro);
    }
    std::vector<float> coluna(L + 1, 0);             // tinta acumulada, para cobrar a que sobra em volta
    for (int x = 0; x < L; x++) { float c = 0; for (int y = 2; y < LINHAS - 1; y++) { float v = s[(size_t)y * L + x]; c += v * v; } coluna[x + 1] = coluna[x] + c; }
    const int n = (int)LETRAS.size();
    std::vector<float> custo((size_t)n * L, 1e9f), tem(n, 0);
    for (int i = 0; i < n; i++) {
        const Letra &l = fonte.letras[(unsigned char)LETRAS[i]];
        for (uint8_t k : l.tinta) tem[i] += k;
        for (int x = 0; x + l.avanco < L; x++) {
            // o custo da letra i posta em x: um tanto fixo (1,5 o espaco; 4 o hifen e o apostrofo; 0,8 as outras) mais o
            // quanto a figura difere dela
            float c = LETRAS[i] == ' ' ? 1.5f : LETRAS[i] == '-' || LETRAS[i] == '\'' ? 4.f : .8f;
            for (int y = 0; y < LINHAS; y++) for (int k = 0; k < l.avanco; k++) {
                float v = s[(size_t)y * L + x + k]; size_t j = (size_t)y * l.larg + k + 1;
                c += l.tinta[j] ? (1 - v) * (1 - v) : (l.borda[j] ? 1.f : LETRAS[i] == ' ' && y > 2 && y < BASE ? .8f : .06f) * v * v;
            }
            custo[(size_t)i * L + x] = c;
        }
    }
    std::string melhor; double nota = 0;
    for (int ini = 2; ini < R - 6; ini++) {          // a largura do nome sai do comeco: ele e centrado na barra
        std::vector<float> d(L + 1, 1e9f); std::vector<std::pair<int, int>> veio(L + 1, {-1, -1});
        d[ini] = 0;
        int fim = 2 * R - ini;
        // as regras de um nome: comeca com maiuscula; depois de espaco, hifen ou apostrofo vem uma letra; no meio da palavra, so
        // minuscula
        for (int x = ini; x < fim; x++) if (d[x] < 1e8f) for (int i = 0; i < n; i++) {
            bool maiuscula = LETRAS[i] >= 'A' && LETRAS[i] <= 'Z';
            char antes = x == ini ? ' ' : LETRAS[veio[x].second]; bool separa = antes == ' ' || antes == '-' || antes == '\'';
            if (LETRAS[i] == ' ' && x != ini && (veio[x].first == ini || LETRAS[veio[veio[x].first].second] == ' ')) continue;      // palavra de uma letra so
            if (x == ini ? !maiuscula : separa ? LETRAS[i] == ' ' || LETRAS[i] == '-' || LETRAS[i] == '\'' : maiuscula) continue;
            int e = x + fonte.letras[(unsigned char)LETRAS[i]].avanco; float v = d[x] + custo[(size_t)i * L + x];
            if (e <= fim && v < d[e]) d[e] = v, veio[e] = {x, i};
        }
        // o fim pode ficar 1 px antes. Vale o nome com 3 letras ou mais e 25 pontos de tinta ou mais. A nota: 1 menos o custo por
        // ponto de tinta; a tinta que sobra ate 14 px de cada lado do nome tambem custa (.3 de cada ponto)
        for (int f : {fim, fim - 1}) if (d[f] < 1e8f) {
            std::string k; float t = 0;
            for (int x = f; veio[x].first >= 0; x = veio[x].first) k.insert(k.begin(), LETRAS[veio[x].second]), t += tem[veio[x].second];
            float fora = coluna[ini] - coluna[std::max(0, ini - 14)] + coluna[std::min(L, f + 14)] - coluna[f];
            if (k.size() < 3 || k.back() == ' ' || k.back() == '-' || t < 25) continue;
            double v = 1 - (d[f] + .3 * fora) / t;
            if (v > nota) nota = v, melhor = k;
        }
    }
    return {melhor, nota};
}

// ------------------------------------------------------------------ janela do jogo: o retangulo 15 x 11 em que a imagem mexe
// Nao conhece a interface do jogo: a cada 0,4 s compara o quadro com o anterior e soma, ponto a ponto, quantas vezes a imagem
// mudou. Com 12 amostras ou mais, e depois a cada 6, procura o retangulo de proporcao 15:11 que mexe por dentro e fica parado
// por fora nas quatro bordas. O achado vai para `janela`.
void Visao::procurar_janela(const Quadro &q, double t) {
    if (t - t_amostra < .4 && t >= t_amostra) return;
    if (mw != q.w || mh != q.h) { mw = q.w; mh = q.h; amostras = 0; antes_cinza.clear(); mexeu.assign((size_t)mw * mh, 0); }
    std::vector<uint8_t> g((size_t)mw * mh);
    for (int y = 0; y < mh; y++) { const uint8_t *p = q.em(0, y); for (int x = 0; x < mw; x++, p += 4) g[(size_t)y * mw + x] = (uint8_t)((p[0] + 2 * p[1] + p[2]) / 4); }
    if (!antes_cinza.empty()) {
        // um ponto mexeu se o cinza dele mudou mais de 9 (em 255). A amostra so conta se mexeu entre 1/12 e 80% da imagem
        size_t dif = 0;
        for (size_t i = 0; i < g.size(); i += 7) dif += std::abs(g[i] - antes_cinza[i]) > 9;
        if (dif * 7 > g.size() / 12 && dif * 7 < g.size() * .8) {       // parado, um quadro nao ensina nada
            for (size_t i = 0; i < g.size(); i++) mexeu[i] += std::abs(g[i] - antes_cinza[i]) > 9;
            amostras++;
        }
    }
    antes_cinza.swap(g); t_amostra = t;
    if (amostras < 12 || amostras % 6) return;
    // B: a largura da faixa medida de cada lado de uma borda, em px. cheio: o ponto que mudou em 34% das amostras ja vale 1 (mexe)
    const int W = mw, H = mh, B = 3; const float cheio = .34f * amostras;
    std::vector<float> A((size_t)W * H);
    for (size_t i = 0; i < A.size(); i++) A[i] = std::min(1.f, mexeu[i] / cheio);
    auto em = [&](int x, int y) { return A[(size_t)y * W + x]; };
    // soma acumulada do contraste dentro/fora: por coluna para os lados, por linha para cima e baixo
    std::vector<float> E((size_t)W * (H + 1), 0), D(E), C((size_t)(W + 1) * H, 0), F(C);
    auto corta = [](float v) { v *= 1.5f; return v < -1 ? -1.f : v > 1 ? 1.f : v; };
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        float e = 0, d = 0, c = 0, f = 0;
        for (int k = 0; k < B; k++) {
            if (x + B <= W) e += em(x + k, y) - (x - 2 - k >= 0 ? em(x - 2 - k, y) : 0);
            if (x >= B - 1) d += em(x - k, y) - (x + 2 + k < W ? em(x + 2 + k, y) : 0);
            if (y + B <= H) c += em(x, y + k) - (y - 2 - k >= 0 ? em(x, y - 2 - k) : 0);
            if (y >= B - 1) f += em(x, y - k) - (y + 2 + k < H ? em(x, y + 2 + k) : 0);
        }
        size_t i = (size_t)y * W + x, j = (size_t)y * (W + 1) + x;
        E[i + W] = E[i] + corta(e / B); D[i + W] = D[i] + corta(d / B);
        C[j + 1] = C[j] + corta(c / B); F[j + 1] = F[j] + corta(f / B);
    }
    auto picos = [](std::vector<float> v, int n) {   // as posicoes dos n maiores valores acima de zero, sem vizinhas
        std::vector<int> r;
        while (n-- > 0) {
            int i = (int)(std::max_element(v.begin(), v.end()) - v.begin()); if (v[i] <= 0) break;
            r.push_back(i); for (int k = std::max(0, i - 1); k < std::min((int)v.size(), i + 2); k++) v[k] = -1;
        }
        return r;
    };
    // pe, pd: para cada coluna, o melhor contraste de borda esquerda e de borda direita num trecho de um quarto da altura
    int m = H / 4; std::vector<float> pe(W, -1e9f), pd(W, -1e9f);
    for (int y = 0; y + m <= H; y++) for (int x = 0; x < W; x++) {
        size_t i = (size_t)y * W + x, j = i + (size_t)m * W;
        pe[x] = std::max(pe[x], E[j] - E[i]); pd[x] = std::max(pd[x], D[j] - D[i]);
    }
    // Cada par das 50 melhores bordas de cada lado da uma largura (ao menos 28% da imagem); a altura sai da proporcao 11:15, com
    // 1 px a mais ou a menos. A nota e a media do contraste das quatro bordas (cada uma acima de .2), menos .01 por px fora da
    // proporcao; a minima para aceitar e .45
    double melhor = .45; Ret achado;
    auto es = picos(pe, 50), ds = picos(pd, 50);
    for (int a : es) for (int b : ds) {
        int w = b - a + 1; if (w < .28 * W) continue;
        double ideal = w * 11. / 15; int h = (int)std::lround(ideal);
        for (int hh = h - 1; hh <= h + 1; hh++) for (int y = 0; y + hh <= H; y++) {
            float alto = (C[(size_t)y * (W + 1) + b + 1] - C[(size_t)y * (W + 1) + a]) / w;
            if (alto < .2f) continue;
            float baixo = (F[(size_t)(y + hh - 1) * (W + 1) + b + 1] - F[(size_t)(y + hh - 1) * (W + 1) + a]) / w;
            float esq = (E[(size_t)(y + hh) * W + a] - E[(size_t)y * W + a]) / hh, dir = (D[(size_t)(y + hh) * W + b] - D[(size_t)y * W + b]) / hh;
            double v = (alto + baixo + esq + dir) / 4 - .01 * std::abs(hh - ideal);
            if (v > melhor && std::min({alto, baixo, esq, dir}) > .2) melhor = v, achado = {(double)a, (double)y, (double)w, (double)hh};
        }
    }
    if (achado.w > 0) {
        janela = achado;
        relato += "janela " + std::to_string((int)achado.x) + " " + std::to_string((int)achado.y) + " " + std::to_string((int)achado.w) + " " + std::to_string((int)achado.h) + " nota " + std::to_string(melhor) + "\n";
    }
}

// ------------------------------------------------------------------ minimapa
// Compara o minimapa da imagem (canto em mx, my; z px por casa) com o mapa, supondo quem joga na casa c. salto: olha um ponto
// a cada `salto` px. como: COR, as cores do mapa; SUAVE, as cores misturadas com as das casas vizinhas; LUZ, so o brilho.
double Visao::comparar(const Quadro &q, int mx, int my, double z, Como como, const Casa &c, int salto) const {
    // 0: a figura e o mapa variam juntos; 1: nada a ver. So onde esta pessoa ja explorou
    double sp[3] = {}, sm[3] = {}, pp = 0, mm = 0, pm = 0; int n = 0;
    // ex, ey: o ponto do minimapa em que comeca a casa de quem joga, neste zoom
    const int ex = (int)std::floor(CENTRO_X + .5 - z / 2), ey = (int)std::floor(CENTRO_Y + 1 - z / 2);
    for (int j = salto / 2; j < MAPA_ALT; j += salto) for (int i = salto / 2; i < MAPA_LARG; i += salto) {
        if (std::abs(i - CENTRO_X) < 5 && std::abs(j - CENTRO_Y) < 5) continue;                 // a marca de quem joga
        const uint8_t *p = q.em(mx + i, my + j);
        if (brilho(p) < 26) continue;                // preto: a pessoa ainda nao explorou ali
        const uint8_t *m = mapa.bgr(c[0] + (int)std::floor((i - ex) / z), c[1] + (int)std::floor((j - ey) / z), c[2], como == SUAVE);
        // video comprimido guarda a cor com metade dos pontos, e ela sai ate um ponto do lugar; o brilho fica
        auto soma = [&](int k, double a, double b) { sp[k] += a; sm[k] += b; pp += a * a; mm += b * b; pm += a * b; };
        if (como == LUZ) soma(0, .114 * p[0] + .587 * p[1] + .299 * p[2], .114 * m[0] + .587 * m[1] + .299 * m[2]);
        else for (int k = 0; k < 3; k++) soma(k, p[k], m[k]);
        n++;
    }
    if (n < 40) return 1;                            // menos de 40 pontos para comparar: nao da para dizer
    for (int k = 0; k < 3; k++) { pp -= sp[k] * sp[k] / n; mm -= sm[k] * sm[k] / n; pm -= sp[k] * sm[k] / n; }
    // com o mapa ou a figura quase de uma cor so, tambem nao da para dizer
    const double canais = como == LUZ ? 1 : 3;
    return mm < 130. * canais * n || pp < 33. * canais * n ? 1 : 1 - pm / std::sqrt(pp * mm);
}

// Uma sala pequena de outro lugar tem poucos pontos explorados, e a figura dela se parece com algum pedaco do mapa; mas parte dela
// cai na rocha, onde o mapa e preto (boss de 27/12: de 40 a 61% dos pontos; na hunt, ate 4%).
double Visao::fora(const Quadro &q, int mx, int my, double z, const Casa &c) const {
    int n = 0, f = 0; const int ex = (int)std::floor(CENTRO_X + .5 - z / 2), ey = (int)std::floor(CENTRO_Y + 1 - z / 2);
    for (int j = 1; j < MAPA_ALT; j += 2) for (int i = 1; i < MAPA_LARG; i += 2) {
        if ((std::abs(i - CENTRO_X) < 5 && std::abs(j - CENTRO_Y) < 5) || brilho(q.em(mx + i, my + j)) < 26) continue;
        n++; f += !mapa.cor(c[0] + (int)std::floor((i - ex) / z), c[1] + (int)std::floor((j - ey) / z), c[2]);
    }
    return n ? (double)f / n : 0;
}

// os cantos onde ha uma moldura do tamanho do minimapa, os melhores antes
// No maximo 4. Uma moldura serve se a linha dela aparece em metade ou mais da esquerda e da direita, e em 30% ou mais do alto
// e de baixo.
std::vector<std::array<int, 2>> Visao::molduras(const Quadro &q) const {
    const int W = q.w, H = q.h;
    // a moldura: uma linha escura antes (esquerda e alto) e uma clara depois (direita e baixo), sobre o painel cinza
    // brilho de 0 a 255: a escura fica entre 6 e 46, a clara entre 84 e 160, e as duas a mais de 22 do ponto de fora
    std::vector<int> E((size_t)W * (H + 1), 0), D(E), C((size_t)(W + 1) * H, 0), B(C);
    auto escura = [](int v, int fora) { return v > 6 && v < 46 && fora - v > 22; };
    auto clara = [](int v, int fora) { return v > 84 && v < 160 && v - fora > 22; };
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        int v = brilho(q.em(x, y)); size_t i = (size_t)y * W + x, j = (size_t)y * (W + 1) + x;
        E[i + W] = E[i] + (x > 0 && escura(v, brilho(q.em(x - 1, y)))); D[i + W] = D[i] + (x + 1 < W && clara(v, brilho(q.em(x + 1, y))));
        C[j + 1] = C[j] + (y > 0 && escura(v, brilho(q.em(x, y - 1)))); B[j + 1] = B[j] + (y + 1 < H && clara(v, brilho(q.em(x, y + 1))));
    }
    struct Canto { double v; int x, y; }; std::vector<Canto> cs;
    for (int y = 1; y + MAPA_ALT < H; y++) for (int x = 1; x + MAPA_LARG < W; x++) {
        auto col = [&](const std::vector<int> &S, int c) { return (S[(size_t)(y + MAPA_ALT) * W + c] - S[(size_t)y * W + c]) / (double)MAPA_ALT; };
        auto lin = [&](const std::vector<int> &S, int l) { return (S[(size_t)l * (W + 1) + x + MAPA_LARG] - S[(size_t)l * (W + 1) + x]) / (double)MAPA_LARG; };
        double e = col(E, x - 1); if (e < .5) continue;
        double d = col(D, x + MAPA_LARG); if (d < .5) continue;
        double c = lin(C, y - 1), b = lin(B, y + MAPA_ALT); if (std::min(c, b) < .3) continue;
        cs.push_back({e + d + c + b, x, y});
    }
    std::sort(cs.begin(), cs.end(), [](const Canto &a, const Canto &b) { return a.v > b.v; });
    std::vector<std::array<int, 2>> r; for (auto &c : cs) if (r.size() < 4) r.push_back({c.x, c.y});
    return r;
}

// Com o lugar vindo do chao, o minimapa e a reserva para quando um efeito cobre a tela. So vale se mostra este mesmo lugar.
void Visao::conferir_mapa(const Quadro &q, double t) {
    const Como como = mapa.tem_totem((*lugar)[2]) ? LUZ : SUAVE;
    if (canto_mapa) {
        if (t - t_confere < .5 && t >= t_confere) return;                 // confere a cada 0,5 s; mais de 8 vezes ruins seguidas, esquece o canto
        t_confere = t; mapa_bom = comparar(q, (*canto_mapa)[0], (*canto_mapa)[1], zoom, como, *lugar, 2) < MAL;
        if (mapa_bom) erros = 0; else if (++erros > 8) canto_mapa.reset(), erros = procuras = 0, t_mapa = t;       // mudou de zoom ou de lugar na tela
    } else if (procuras < 4 && (t - t_mapa > 4 || t < t_mapa)) {         // sem o canto: ate 4 procuras, uma a cada 4 s, em cada moldura e zoom
        t_mapa = t; procuras++; double b = PARECE;
        for (auto &m : molduras(q)) for (double z : {1., 2., 4.}) if (double v = comparar(q, m[0], m[1], z, SUAVE, *lugar, 1); v < b) b = v, canto_mapa = m, zoom = z;
        if (canto_mapa) mapa_bom = true, t_confere = t, relato += "minimapa " + std::to_string((*canto_mapa)[0]) + " " + std::to_string((*canto_mapa)[1]) + " zoom " + std::to_string(zoom) + " diferenca " + std::to_string(b) + "\n";
    }
}

// Sem saber onde a pessoa esta, no maximo a cada 3 s: em cada moldura e em cada zoom, compara o minimapa com o mapa em volta de
// cada casa, de 2 em 2 casas e com pontos espacados; refina as 40 melhores e aceita a de menor diferenca, se ela fica abaixo
// de PARECE. Guarda o canto do minimapa, o zoom e o lugar.
bool Visao::procurar_mapa(const Quadro &q, double t) {
    if (t - t_mapa < 3 && t >= t_mapa) return false;
    t_mapa = t;
    double melhor = PARECE; Casa onde{}; double z_ = 1; int mx = 0, my = 0;
    // So onde o chao pode confirmar depois: fora do desenho dele (a area vizinha, a oeste) nao ha totem.
    auto confere = [&](int x, int y, int a) { const int z = desenho_de(a), k = z - a; return z && chao.tem(x - k, y - k, z); };
    // Todos os andares do mapa: no que nao tem totem a onda nao pega, e e preciso saber que a pessoa esta la. Ele e uma sala
    // so, com quase tudo preto em volta: com pontos espacados nao sobraria nenhum em cima dela.
    // Afastado (menos de 1 ponto por casa) ele nao diz a casa exata: ai so o chao da janela serve.
    for (auto &c : molduras(q)) for (double z : {1., 2., 4.}) {
        std::vector<std::pair<double, Casa>> bons;                                              // os melhores por alto, no mapa suavizado
        for (auto &[a, v_] : mapa.andares) for (int y = mapa.y0; y < mapa.y0 + mapa.h; y += 2) for (int x = mapa.x0; x < mapa.x0 + mapa.w; x += 2) if (mapa.cor(x, y, a) && confere(x, y, a)) {
            double v = comparar(q, c[0], c[1], z, SUAVE, {x, y, a}, mapa.tem_totem(a) ? 7 : 2);
            if (v < .85 && (bons.size() < 40 || v < bons.back().first)) {                       // com .85 ou mais de diferenca nem entra na lista
                bons.insert(std::upper_bound(bons.begin(), bons.end(), v, [](double v, auto &o) { return v < o.first; }), {v, {x, y, a}});
                if (bons.size() > 40) bons.pop_back();
            }
        }
        // as 9 casas em volta de cada uma: primeiro com pontos espacados; a que chega a .1 da melhor, ponto a ponto, na cor
        // exata e na suave
        for (auto &o : bons) for (int ay = -1; ay <= 1; ay++) for (int ax = -1; ax <= 1; ax++) {
            Casa p{o.second[0] + ax, o.second[1] + ay, o.second[2]};
            if (double v = comparar(q, c[0], c[1], z, SUAVE, p, mapa.tem_totem(p[2]) ? 3 : 2); v < melhor + .1) for (Como s : {COR, SUAVE}) {
                v = comparar(q, c[0], c[1], z, s, p, 1);
                if (v < melhor && fora(q, c[0], c[1], z, p) < FORA) melhor = v, onde = p, z_ = z, mx = c[0], my = c[1];
            }
        }
    }
    if (melhor >= PARECE) return false;
    // a casa exata, entre as 25 em volta da achada: pelo brilho no andar com totem, pela cor suave no outro
    double luz = 2; const Casa meio = onde;
    for (int ay = -2; ay <= 2; ay++) for (int ax = -2; ax <= 2; ax++) {
        Casa p{meio[0] + ax, meio[1] + ay, meio[2]}; if (double v = comparar(q, mx, my, z_, mapa.tem_totem(p[2]) ? LUZ : SUAVE, p, 1); v < luz) luz = v, onde = p;
    }
    canto_mapa = std::array<int, 2>{mx, my}; zoom = z_; lugar = onde; t_lugar = t_mal = t; erros = negou = 0;
    // o minimapa so compara o que a pessoa ja explorou: uma sala de boss pequena se parece com algum pedaco daqui (27/12: .236 no andar 15)
    t_certo = melhor < IGUAL ? t : -1e9; achado++;
    relato += "minimapa " + std::to_string(mx) + " " + std::to_string(my) + " zoom " + std::to_string(z_) + " em " + std::to_string(onde[0]) + " " + std::to_string(onde[1]) + " " + std::to_string(onde[2]) + " diferenca " + std::to_string(melhor) + " pelo brilho " + std::to_string(luz) + "\n";
    return true;
}

// A escada leva para outro andar quase no mesmo ponto. O minimapa de la ainda se parece um pouco com o daqui, entao o que vale
// e com qual andar ele se parece mais.
bool Visao::outro_andar(const Quadro &q, double t, const Casa &daqui) {
    const int mx = (*canto_mapa)[0], my = (*canto_mapa)[1];
    const double aqui = comparar(q, mx, my, zoom, SUAVE, daqui, 2);
    // O outro andar ganha se a diferenca dele e pelo menos .1 menor que a daqui e fica abaixo de PARECE + .1. Procura ate 8 casas
    // para cada lado, de 2 em 2, e depois nas vizinhas da melhor.
    double melhor = std::min(PARECE + .1, aqui - .1); Casa onde{}; bool mudou = false;
    for (auto &[z, v_] : mapa.andares) if (std::abs(z - daqui[2]) == 1) {
        const int salto = mapa.tem_totem(z) ? 5 : 2; double b = 1; Casa o{};
        for (int dy = -8; dy <= 8; dy += 2) for (int dx = -8; dx <= 8; dx += 2) {
            Casa p{daqui[0] + dx, daqui[1] + dy, z}; if (double v = comparar(q, mx, my, zoom, SUAVE, p, salto); v < b) b = v, o = p;
        }
        if (b < 1) for (int ay = -1; ay <= 1; ay++) for (int ax = -1; ax <= 1; ax++) {
            Casa p{o[0] + ax, o[1] + ay, z}; if (double v = comparar(q, mx, my, zoom, SUAVE, p, 2); v < melhor) melhor = v, onde = p, mudou = true;
        }
    }
    if (!mudou || fora(q, mx, my, zoom, onde) >= FORA) return false;
    relato += "andar " + std::to_string(onde[2]) + " em " + std::to_string(onde[0]) + " " + std::to_string(onde[1]) + " diferenca " + std::to_string(melhor) + ", no " + std::to_string(daqui[2]) + " era " + std::to_string(aqui) + "\n";
    de = onde; lugar = onde; t_lugar = t_moveu = t_mal = t; erros = 0; vistos.clear();
    t_certo = melhor < IGUAL ? t : -1e9; achado++;           // quem sai da hunt por teleporte tambem passa por aqui
    return true;
}

// O lugar pelo minimapa. Sem canto ou sem lugar, procura tudo (procurar_mapa). Senao confere o andar a cada 0,4 s e procura, ate
// 3 casas em volta da ultima, a casa em que o minimapa menos difere do mapa. Devolve se o lugar foi lido neste quadro.
bool Visao::achar_lugar(const Quadro &q, double t) {
    if (!canto_mapa || !lugar) return procurar_mapa(q, t);
    if (t - t_andar >= .4 || t < t_andar) {
        t_andar = t; if (outro_andar(q, t, *lugar)) return true;
        if (fora(q, (*canto_mapa)[0], (*canto_mapa)[1], zoom, *lugar) >= FORA) { canto_mapa.reset(); lugar.reset(); relato += "o minimapa saiu do mapa\n"; return false; }      // foi para outra parte do jogo
    }
    const Como como = mapa.tem_totem((*lugar)[2]) ? LUZ : SUAVE;
    double b = 1; Casa o = *lugar;
    // do raio 0 ao 3; para de abrir quando a diferenca ja e quase nenhuma (menos de .02). Fora da casa atual a diferenca leva .003
    // a mais: no empate, fica onde estava
    for (int r = 0; r <= 3 && b >= .02; r++) for (int dy = -r; dy <= r; dy++) for (int dx = -r; dx <= r; dx++) if (std::max(std::abs(dx), std::abs(dy)) == r) {
        Casa p{(*lugar)[0] + dx, (*lugar)[1] + dy, (*lugar)[2]};
        double v = comparar(q, (*canto_mapa)[0], (*canto_mapa)[1], zoom, como, p, 2) + (r ? .003 : 0); if (v < b) b = v, o = p;
    }
    // Acima de PERDE a leitura nao vale, e na nona seguida o canto e o lugar sao esquecidos. Entre MAL e PERDE ha mais de MAL_S
    // segundos, sao esquecidos na hora.
    if (b < MAL || t < t_mal) t_mal = t;
    if (b > PERDE || t - t_mal > MAL_S) {  // outro zoom, outro andar ou longe: procura de novo
        if (++erros > 8 || b <= PERDE) { canto_mapa.reset(); lugar.reset(); }
        return false;
    }
    erros = 0; if (b < IGUAL) t_certo = t;
    if (o != *lugar) { de = *lugar; t_moveu = t; }
    lugar = o; t_lugar = t;
    return true;
}

// Do andar de cima o jogo mostra o de baixo em volta, uma casa deslocado, e a tela se parece com a de baixo. Onde embaixo so ha
// rocha e em cima da para andar, a pessoa esta em cima. So vale para o 13: o 14 e o 15 tem desenho proprio.
// x, y: a casa lida pelo chao, na conta do andar do desenho. Devolve a casa em que a pessoa esta de fato, com o andar.
Casa Visao::andar_de(int x, int y) const {
    auto anda = [&](int x, int y, int z) { return mapa.cor(x, y, z) > 2; };
    if (!chao.tem(chao.z - 1) && !anda(x, y, chao.z) && anda(x + 1, y + 1, chao.z - 1)) return {x + 1, y + 1, chao.z - 1};
    return {x, y, chao.z};
}

// O chao da janela do jogo: vale com o minimapa em qualquer zoom, coberto ou fechado
// Seguindo (no_chao): procura so perto de onde a tela deve estar agora. Sem lugar, a cada 0,3 s: acerta a casa que o minimapa deu,
// ou procura no mapa todo e so aceita o mesmo canto duas vezes seguidas. Devolve se o lugar foi lido neste quadro.
bool Visao::pelo_chao(const Quadro &q, double t) {
    if (!no_chao && t - t_busca < .3 && t >= t_busca) return false;
    chao.olhar(q, janela->x, janela->y, janela->w, janela->h);
    Chao::Lugar a;
    if (no_chao) {
        // px, py: onde a tela deve estar, pela velocidade da ultima leitura, por no maximo 0,3 s. Procura ate 3 quartos de casa
        // em volta; com nota abaixo de CHAO_BOM ou a mais de .6 casa do previsto, ate 7 quartos
        const double dt = t - t_chao, px = cam[0] + passo[0] * std::min(dt, .3), py = cam[1] + passo[1] * std::min(dt, .3);      // segue no mesmo embalo
        a = chao.perto(px, py, 3, .03f);
        if (a.nota < CHAO_BOM || std::max(std::abs(a.x - px), std::abs(a.y - py)) > .6) a = chao.perto(px, py, 7, .03f);
        nota_chao = a.nota;
        if (a.nota < CHAO_MIN) { if (t - t_chao > CHAO_S || t < t_chao) { no_chao = false; relato += "chao perdido\n"; } return false; }
    } else {
        t_busca = t; double outra = -1; bool achou = false;
        if (lugar && t - t_lugar < .5 && desenho_de((*lugar)[2])) {        // o minimapa ja disse onde: aqui so acerta a casa
            chao.z = desenho_de((*lugar)[2]); const int k = chao.z - (*lugar)[2]; a = chao.perto((*lugar)[0] - k, (*lugar)[1] - k, 7); achou = a.nota >= CHAO_BOM;
            // o minimapa de outra parte do jogo as vezes se parece com um pedaco deste; o chao de la, nao
            // k: do andar de cima a tela aparece uma casa deslocada (andar_de). Uma nota abaixo de CHAO_MIN nega duas vezes. O minimapa e o lugar
            // que ele deu sao esquecidos com 4 (0,6 s) se nada o confirmou, e com mais de 10 se ele estava confirmado. Com um bicho daqui na tela o
            // chao nao nega: um efeito ou uma imagem por cima do jogo e que o cobre
            negou = achou || a.nota < 0 || t - t_bicho < BICHO_S ? 0 : negou + (a.nota < CHAO_MIN ? 2 : 1);
            if (negou > (t - t_certo < CERTO_S ? 10 : 3)) { negou = 0; canto_mapa.reset(); lugar.reset(); t_mapa = t; relato += "o chao nao e o de la, nota " + std::to_string(a.nota) + "\n"; return false; }
        }
        if (!achou) {
            // no mapa todo: a nota tem de chegar a CHAO_BOM e ganhar por CHAO_FOLGA da segunda; "mesmo canto" e a menos de 4 casas
            Chao::Lugar b = chao.procurar(outra);
            if (b.nota < CHAO_BOM || b.nota - outra < CHAO_FOLGA) { palpite.reset(); return false; }
            chao.z = b.z; a = chao.perto(b.x, b.y, 3);
            const bool igual = palpite && (*palpite)[2] == b.z && std::max(std::abs((*palpite)[0] - a.x), std::abs((*palpite)[1] - a.y)) < 4;   // duas vezes seguidas no mesmo canto
            palpite = std::array<double, 3>{a.x, a.y, (double)b.z};
            if (!igual) return false;
        }
        palpite.reset(); no_chao = true; passo[0] = passo[1] = 0; t_chao = t;
        for (int k = 0; k < 2; k++) cam[k] = k ? a.y : a.x, pe[k] = (int)std::lround(cam[k]);
        Casa c = andar_de(pe[0], pe[1]); if (lugar != c) de = lugar.value_or(c), lugar = c;
        relato += "chao em " + std::to_string(c[0]) + " " + std::to_string(c[1]) + " " + std::to_string(c[2]) + " nota " + std::to_string(a.nota) + " a outra " + std::to_string(outra) + "\n";
    }
    // quem anda ja esta na casa para onde vai
    // Com a tela a menos de .1 casa do meio de uma casa, a pessoa esta nela. Se a tela andou mais de .04 casa desde a ultima
    // leitura, a casa e a da frente. passo: a velocidade em casas por segundo, no maximo 12; zero se a ultima leitura tem mais
    // de 0,5 s
    const double v[2] = {a.x, a.y};
    for (int k = 0; k < 2; k++) {
        const double d = v[k] - cam[k], r = resto(v[k]);
        if (std::abs(r) < .1) pe[k] = (int)std::lround(v[k]);
        else if (std::abs(d) > .04) pe[k] = (int)(d > 0 ? std::ceil(v[k]) : std::floor(v[k]));
        else if (std::abs(pe[k] - v[k]) >= 1) pe[k] = (int)std::lround(v[k]);
        if (const double dt = t - t_chao; dt > .01) passo[k] = dt > .5 ? 0 : std::clamp(d / dt, -12., 12.);
        cam[k] = v[k];
    }
    if (Casa n = andar_de(pe[0], pe[1]); n != *lugar) {
        if (n[2] != (*lugar)[2]) { vistos.clear(); de = n; relato += "andar " + std::to_string(n[2]) + " em " + std::to_string(n[0]) + " " + std::to_string(n[1]) + "\n"; } else de = *lugar;
        t_moveu = t; lugar = n;
    }
    nota_chao = a.nota; t_chao = t_lugar = t_mal = t; erros = 0; t_certo = t;
    return true;
}

// ------------------------------------------------------------------ quem esta onde
// quantas letras e preciso trocar, tirar ou por para um nome virar o outro
size_t distancia(const std::string &a, const std::string &b) {
    std::vector<size_t> d(b.size() + 1); for (size_t j = 0; j < d.size(); j++) d[j] = j;
    for (size_t i = 0; i < a.size(); i++) {
        size_t canto = d[0]; d[0] = i + 1;
        for (size_t j = 0; j < b.size(); j++) { size_t v = std::min({d[j + 1] + 1, d[j] + 1, canto + (a[i] != b[j])}); canto = d[j + 1]; d[j + 1] = v; }
    }
    return d.back();
}

// duas leituras do mesmo nome: poucas letras trocadas, ou uma cortada por algo na frente
// poucas: ate 2/5 das letras do maior, e 1 sempre pode. Cortada: o menor, com mais de 3 letras, e o comeco do maior.
bool parecidos(const std::string &a, const std::string &b) {
    const std::string &menor = a.size() < b.size() ? a : b, &maior = a.size() < b.size() ? b : a;
    return distancia(a, b) <= std::max<size_t>(1, maior.size() * 2 / 5) || (menor.size() > 3 && maior.compare(0, menor.size(), menor) == 0);
}

// o nome de v mais parecido com k; vazio se nenhum e parecido
static std::string mais_perto(const std::set<std::string> &v, const std::string &k) {
    std::string r; size_t d = 99;
    for (auto &n : v) if (size_t e = distancia(n, k); e < d && parecidos(n, k)) d = e, r = n;
    return r;
}

// Recebe uma leitura de nome e devolve o nome que vale para ela: o sabido parecido, se ha; o ja aceito parecido, enquanto ele
// tem tantos votos quanto esta leitura; ou a propria leitura, quando ela chega a `minimo` vezes iguais. Ai ela entra em `nomes`,
// no lugar do parecido. Devolve vazio se ainda nao ha nome que valha.
std::string Visao::votar(const std::string &k, int minimo) {
    if (k.empty()) return k;
    if (auto n = mais_perto(sabidos, k); !n.empty()) return n;
    int v = ++votos[k]; std::string igual = mais_perto(nomes, k);
    if (igual == k) return k;
    if (!igual.empty() && votos[igual] >= v) return igual;           // leitura torta de um nome ja conhecido
    if (v < minimo) return igual;
    if (!igual.empty()) { nomes.erase(igual); if (meu_nome == igual) meu_nome = k; }
    nomes.insert(k); relato += "nome " + k + (igual.empty() ? "" : " no lugar de " + igual) + "\n";
    return k;
}

// Quem esta em cada casa. As barras sem escudo sao contadas em r.bichos; as com escudo sao da party. Primeiro mede fx, fy, o
// quanto a tela esta no meio de um passo: pelo chao, pelas barras dos bichos ou pelo nome de um totem. Depois acha o meu nome,
// na casa do meio, e poe em r.gente cada um da party, com a casa do mapa em que a barra dele esta.
void Visao::ler_gente(const Quadro &q, double t, Leitura &r) {
    const double tw = janela->w / 15, th = janela->h / 11;      // px de uma casa
    auto bs = barras(q);
    // quanto a tela ainda deve ao passo: enquanto ela desliza, os bichos parados aparecem fora da casa
    fx = fy = 0; ancora = false; for (auto &b : bs) r.bichos += !b.escudo;
    const bool firme = no_chao && t_chao == t;
    if (firme) {                                     // a tela, medida pelo chao
        fx = pe[0] - cam[0]; fy = pe[1] - cam[1]; if (std::abs(fx) < .07) fx = 0; if (std::abs(fy) < .07) fy = 0;
    } else if (t - t_moveu < .6) {
        // ate 0,6 s depois de trocar de casa: tenta 21 fracoes do passo e fica com a que poe mais barras de bichos no ponto certo
        // de uma casa (a .06 casa dele a barra ja conta so a metade). Uma fracao so toma o lugar da anterior se ganha por .3
        double melhor = 0; int ddx = (*lugar)[0] - de[0], ddy = (*lugar)[1] - de[1];
        for (int k = 0; k <= 20; k++) {
            double f = k / 20., v = 0, gx = f * ((ddx > 0) - (ddx < 0)), gy = f * ((ddy > 0) - (ddy < 0));
            for (auto &b : bs) if (!b.escudo) {
                double x = resto((b.x + MEIO - janela->x) / tw - BICHO[0] - gx), y = resto((b.y - janela->y) / th - BICHO[1] - gy);
                v += std::exp(-(x * x + y * y) / .005);
            }
            if (v > melhor + .3) melhor = v, fx = gx, fy = gy;
        }
    }
    // o nome do totem e melhor que essa conta, que as vezes erra uma casa inteira: a casa dele se sabe
    // So o totem deste andar que esta na tela ou a uma casa dela. Com o chao: a barra a menos de .3 casa de onde ele deve estar e
    // a dele, e nao conta como bicho. Sem o chao: a barra ate 1,6 casa dali com o nome dele em cima (nota acima de .5).
    for (auto &T : mapa.totens) {
        const int dx = T[0] - (*lugar)[0], dy = T[1] - (*lugar)[1];
        if (T[2] != (*lugar)[2] || std::abs(dx) > 8 || std::abs(dy) > 6) continue;
        double melhor = .5; ancora |= firme;         // com um totem na tela, as paredes interessam mesmo andando
        for (auto &b : bs) if (!b.escudo) {
            double x = (b.x + MEIO - janela->x) / tw - BICHO[0] - dx, y = (b.y - janela->y) / th - BICHO[1] - dy;
            if (firme) {                             // o mesmo ponto, medido mais fino
                if (std::abs(x - fx) < .3 && std::abs(y - fy) < .3) { r.bichos--; fx = std::abs(x) < .07 ? 0 : x; fy = std::abs(y) < .07 ? 0 : y; break; }
                continue;
            }
            if (std::abs(x) > 1.6 || std::abs(y) > 1.6) continue;
            if (double v = nota_nome(q, b, "Radicular Totem"); v > melhor) melhor = v, ancora = true, fx = std::abs(x) < .07 ? 0 : x, fy = std::abs(y) < .07 ? 0 : y;
        }
        if (ancora && !firme) break;
    }
    if (!firme) r.bichos -= ancora;                  // o totem nao e bicho
    // um bicho daqui confirma o lugar; a cada 0,3 s, e so quando faz mais de 1 s que um foi visto. Seis barras por vez, cada vez de um ponto da lista
    if (!no_chao && t - t_bicho > 1 && t - t_nomes > .3) {
        std::vector<Barra> deles; for (auto &b : bs) if (!b.escudo) deles.push_back(b);
        if (!deles.empty()) std::rotate(deles.begin(), deles.begin() + (size_t)(t / .3) % deles.size(), deles.end());
        t_nomes = t; if (bicho_daqui(q, deles, 6) > NOME_BOM) { if (t - t_certo > CERTO_S) relato += "bicho daqui\n"; t_bicho = t; }
    }
    int lidos = 0;
    // O nome em cima de uma barra: um sabido ou ja lido, com nota acima de .5 (o sabido leva .1 de vantagem). Senao le letra a
    // letra, no maximo duas barras por quadro; a leitura vale com nota acima de .55 e tres vezes iguais. O nome ja lido e relido
    // a cada 0,3 s ate ter 12 votos, e depois a cada 5 s.
    auto nome_de = [&](const Barra &b) {
        double melhor = .5; std::string n;
        for (auto &k : sabidos) { double v = nota_nome(q, b, k) + .1; if (v > melhor) melhor = v, n = k; }
        if (!n.empty()) return n;
        for (auto &k : nomes) { double v = nota_nome(q, b, k); if (v > melhor) melhor = v, n = k; }
        if (lidos < 2 && (n.empty() || t - lido_em[n] > (votos[n] < 12 ? .3 : 5))) {
            lidos++; if (!n.empty()) lido_em[n] = t;
            auto [k, v] = ler_nome(q, b); if (v > .55) n = votar(k, 3);
        }
        return n;
    };
    // mx, my: onde fica a barra de quem joga, na casa do meio. E dele a barra a menos de 20 px dali. O nome dele e procurado a
    // cada 0,5 s; depois de achado, so e conferido a cada 2 s.
    const int mx = (int)std::lround(janela->x + JOGADOR[0] * tw) - MEIO, my = (int)std::lround(janela->y + JOGADOR[1] * th);
    auto minha = [&](const Barra &b) { return std::abs(b.x - mx) < 20 && std::abs(b.y - my) < 20; };
    if (t - t_meu > (meu_nome.empty() ? .5 : 2.)) {  // o meu nome fica sempre no mesmo lugar, com ou sem barra
        t_meu = t;
        if (!meu_nome.empty()) {                     // sumiu do lugar por muito tempo: a janela do jogo mudou de tamanho
            // muito tempo: nota abaixo de .3 em 10 conferencias seguidas, uns 20 s
            sem_nome = nota_nome(q, {mx + ajuste[0], my + ajuste[1], 100, '?', true, 0}, meu_nome) > .3 ? 0 : sem_nome + 1;
            if (sem_nome > 9) { relato += "janela perdida\n"; recomecar(); return; }
        }
        if (meu_nome.empty()) {                      // o desenho da pessoa (roupa, montaria) empurra o nome alguns pontos para o lado
            Barra eu{mx, my, 100, '?', true, 0}; double e = .6; bool achei = false;
            for (auto &b : bs) if (minha(b) && b.escudo) eu.x = b.x, eu.y = b.y, achei = true;
            // sem barra, o escudo sobe para junto do nome; e procurado em volta, e vale com nota acima de .6
            if (!achei) for (int y = my - 9; y <= my + 13; y++) for (int x = mx + 11; x <= mx + 39; x++) if (double v = parece_escudo(q, x, y); v > e) e = v, eu.x = x - 25, eu.y = y - 1, achei = true;
            // o nome em volta desse ponto (1 px para os lados, de 1 px acima a 2 abaixo): a nota minima e .42, e so vale com
            // quatro leituras iguais. a: quantos px ele fica fora do lugar de costume (vai para `ajuste`)
            double melhor = .42; std::string n; std::array<int, 2> a{};
            for (int dy = -1; dy <= 2 && achei; dy++) for (int dx = -1; dx <= 1; dx++) {
                Barra b = eu; b.x += dx; b.y += dy;
                for (auto &k : sabidos) if (double v = nota_nome(q, b, k) + .1; v > melhor) melhor = v, n = k, a = {b.x - mx, b.y - my};
                if (auto [k, v] = ler_nome(q, b); v > melhor) melhor = v, n = k, a = {b.x - mx, b.y - my};
            }
            if (!(n = votar(n, 4)).empty()) { meu_nome = n; ajuste = a; relato += "eu: " + n + " em " + std::to_string(a[0]) + " " + std::to_string(a[1]) + "\n"; }
        }
    }
    if (auto n = mais_perto(sabidos, meu_nome); !n.empty()) meu_nome = n;
    int vida = -1; for (auto &b : bs) if (minha(b)) vida = b.vida;
    r.gente.push_back({meu_nome, *lugar, true, t - t_moveu < .35, vida});       // andando: troquei de casa ha menos de 0,35 s
    for (auto &b : bs) if (b.escudo && !minha(b)) {
        std::string n = nome_de(b); if (n.empty() || n == meu_nome) continue;
        // x, y: a casa da pessoa no mapa, com fracao, ja sem o deslize da tela. v.dx, v.dy: para que lado ela anda. Zeram se ela
        // nao era vista ha 0,5 s ou pulou mais de 3 casas; mudam quando ela andou mais de .06 casa de um quadro para o outro; e
        // voltam a zero quando ela para a menos de .08 do meio de uma casa.
        double x = (b.x + MEIO - janela->x) / tw - JOGADOR[0] + (*lugar)[0] - fx, y = (b.y - janela->y) / th - JOGADOR[1] + (*lugar)[1] - fy;
        auto &v = vistos[n];
        double dx = x - v.x, dy = y - v.y;
        if (t - v.t > .5 || std::abs(dx) > 3 || std::abs(dy) > 3) v.dx = v.dy = 0;
        else {
            if (std::abs(dx) > .06) v.dx = dx > 0 ? 1 : -1; else if (std::abs(resto(x)) < .08) v.dx = 0;
            if (std::abs(dy) > .06) v.dy = dy > 0 ? 1 : -1; else if (std::abs(resto(y)) < .08) v.dy = 0;
        }
        v.x = x; v.y = y; v.t = t;
        // quem anda ja esta na casa para onde vai; a menos de .12 casa do meio de uma casa, esta parado nela
        auto casa = [](double c, int d) { return std::abs(resto(c)) < .12 || !d ? (int)std::lround(c) : d > 0 ? (int)std::ceil(c) : (int)std::floor(c); };
        r.gente.push_back({n, {casa(x, v.dx), casa(y, v.dy), (*lugar)[2]}, false, std::abs(resto(x)) >= .12 || std::abs(resto(y)) >= .12, b.vida});
    }
}

// ------------------------------------------------------------------ magic walls
// Le as magic walls da tela, no maximo a cada 0,1 s. Para cada casa que nao e parede, compara a figura de 2 x 2 casas que acaba
// nela, em duas medidas de cor, com os 18 modelos de muro.h, e fica com a maior correlacao. Em `muros` entra a que foi vista,
// com a hora em que nasceu quando da para saber, e sai a que deixou de ser vista.
void Visao::ver_muros(const Quadro &q, double t) {
    if (t - t_muros < .1 || (!ancora && t - t_moveu < .5)) return;       // andando e sem o totem na tela, uma casa se confunde com a do lado
    t_muros = t;
    const double ox = ancora ? fx : 0, oy = ancora ? fy : 0;             // com o totem na tela, desconta o deslize da tela
    const int P = MURO_LADO / 2, W = 17 * P, H = 13 * P;                 // amostras por casa; uma casa de sobra em volta
    const double tw = janela->w / 15, th = janela->h / 11;
    std::vector<float> cor[2]; for (auto &c : cor) c.assign((size_t)W * H, 0);
    std::vector<char> visivel((size_t)W * H, 0);
    // Cada amostra e a media de 3 x 3 pontos; visivel: os 9 cairam dentro da janela do jogo. cor[0]: quanto a amostra e amarela
    // (verde e vermelho acima do azul); cor[1]: quanto e azul (azul acima do vermelho).
    for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) {
        int s[3] = {0, 0, 0}, n = 0;
        for (int b = 0; b < 3; b++) for (int a = 0; a < 3; a++) {
            int x = (int)(janela->x + ((i + (a + .5) / 3) / P - 1 + ox) * tw), y = (int)(janela->y + ((j + (b + .5) / 3) / P - 1 + oy) * th);
            if (x < janela->x || y < janela->y || x >= janela->x + janela->w || y >= janela->y + janela->h) continue;
            const uint8_t *p = q.em(x, y); for (int k = 0; k < 3; k++) s[k] += p[k]; n++;
        }
        visivel[(size_t)j * W + i] = n == 9;
        if (n) cor[0][(size_t)j * W + i] = std::max(0.f, (float)(std::min(s[1], s[2]) - s[0]) / n), cor[1][(size_t)j * W + i] = std::max(0.f, (float)(s[0] - s[2]) / n);
    }
    const int N = MURO_LADO * MURO_LADO;
    for (int y = 0; y < 11; y++) for (int x = 0; x < 15; x++) {
        Casa c{(*lugar)[0] + x - 7, (*lugar)[1] + y - 5, (*lugar)[2]};
        if (mapa.segura(c)) continue;
        double nota = 0;
        for (int k = 0; k < 2; k++) {
            double sa = 0, aa = 0; const float *o = &cor[k][(size_t)y * P * W + x * P];     // do canto de cima: a casa do noroeste
            for (int j = 0; j < MURO_LADO; j++) for (int i = 0; i < MURO_LADO; i++) { double v = o[j * W + i]; sa += v; aa += v * v; }
            aa -= sa * sa / N; if (aa < N * 150.) continue;                                  // essa cor quase nao varia na figura: nao ha o que comparar
            for (int f = 0; f < 9; f++) {                                                    // os 9 modelos dessa cor
                const char *m = MUROS[k * 9 + f]; double sb = 0, bb = 0, ab = 0;
                for (int j = 0; j < MURO_LADO; j++) for (int i = 0; i < MURO_LADO; i++) { double v = m[j * MURO_LADO + i] - '0'; sb += v; bb += v * v; ab += v * o[j * W + i]; }
                bb -= sb * sb / N; ab -= sa * sb / N; nota = std::max(nota, ab / std::sqrt(aa * bb));
            }
        }
        auto &antes = sem_muro[c]; auto v = muros.find(c);
        // so uma casa inteira na tela diz que nao ha parede; com ela de pe a nota quase nunca cai de .40, e sem ela fica ate .30
        bool inteira = true; for (int j = P; j < MURO_LADO; j++) for (int i = P; i < MURO_LADO; i++) inteira &= visivel[(size_t)(y * P + j) * W + x * P + i] != 0;
        const bool vazia = inteira && nota < .35;
        // de verdade da .72 a .97; os efeitos da luta chegam a .71 por um instante
        // .74 para aceitar uma nova, ate a segunda leitura; .55 para continuar vendo a que ja foi vista duas vezes
        if (nota > (v == muros.end() || v->second.vezes < 2 ? .74 : .55)) {
            if (v == muros.end()) {
                double nasceu = t - antes < 1 ? antes : -1;               // vi a casa vazia ha pouco: nasceu dali para ca
                // tampada por um instante: e a mesma, com a idade que tinha
                // um instante: voltou em menos de 1,5 s, e tinha menos de 15,5 s de idade ao sumir (ou idade desconhecida)
                if (auto s = sumiu.find(c); s != sumiu.end() && t - s->second.t < 1.5 && (s->second.nasceu < 0 || s->second.t - s->second.nasceu < 15.5)) nasceu = s->second.nasceu;
                v = muros.insert({c, {nasceu, t, 0}}).first;
            }
            auto &m = v->second; m.visto = m.falta = m.olhei = t; m.vazias = 0;
            if (t - m.nasceu > 24) m.nasceu = -1;                         // mais de 24 s, o maximo que uma dura: outra no lugar da que acabou
            m.vezes += nota > .85 ? 2 : 1;                                // bem nitida: uma vez basta
        } else if (v != muros.end()) {                                    // some com tres leituras seguidas da casa vazia, ou 1,2 s sem ela na duvida
            if (!inteira) continue;
            // se a casa ficou mais de 0,6 s sem ser olhada inteira, a conta das vazias e a do tempo sem ela recomecam
            auto &m = v->second; if (t - m.olhei > .6) m.falta = t, m.vazias = 0;
            m.olhei = t; m.vazias = vazia ? m.vazias + 1 : 0;
            if (m.vazias >= 3 || t - m.falta > 1.2) sumiu[c] = {t, m.nasceu}, muros.erase(v), antes = t;
        } else if (vazia) antes = t;
    }
    for (auto i = muros.begin(); i != muros.end();) i = t - i->second.visto > 24 ? muros.erase(i) : std::next(i);      // 24 s sem ser vista: esquece
}

// ------------------------------------------------------------------ a onda: as casas do cone ficam rosa no mesmo quadro
// Mede quanto rosa ha no miolo de cada casa da tela e compara com um quadro de ~0,1 s antes. Para cada lado, conta as casas que
// acenderam dentro do cone desse lado (so as paredes do mapa cortam o cone aqui) e fora dele. Com 5 ou mais acesas dentro e nota
// acima de .45, e a onda desse lado, e vai em r.onda. Depois de uma onda, fica 2 s sem procurar outra.
void Visao::ver_onda(const Quadro &q, double t, Leitura &r) {
    static const std::set<Casa> nada;
    const double tw = janela->w / 15, th = janela->h / 11;
    Rosa a; a.t = t;
    // O miolo da casa: .38 casa para cada lado do centro, ja com o deslize da tela (fx, fy). Rosa: vermelho e azul mais de 10
    // acima do verde, vermelho acima de 60, e os dois a menos de 90 um do outro. Cada ponto soma ate 60; a casa fica com a media.
    for (int j = -5; j <= 5; j++) for (int i = -7; i <= 7; i++) {
        double cx = janela->x + (i + 7.5 + fx) * tw, cy = janela->y + (j + 5.5 + fy) * th;
        int x0 = (int)(cx - .38 * tw), x1 = (int)(cx + .38 * tw), y0 = (int)(cy - .38 * th), y1 = (int)(cy + .38 * th);
        if (x0 < janela->x || y0 < janela->y || x1 > janela->x + janela->w || y1 > janela->y + janela->h) continue;
        float s = 0; int n = 0;
        for (int y = y0; y < y1; y += 2) for (int x = x0; x < x1; x += 2, n++) {
            const uint8_t *p = q.em(x, y); int v = std::min(p[0], p[2]) - p[1];
            if (v > 10 && p[2] > 60 && std::abs(p[2] - p[0]) < 90) s += std::min(v, 60);
        }
        a.v[{(*lugar)[0] + i, (*lugar)[1] + j, (*lugar)[2]}] = s / std::max(1, n);
    }
    const Rosa *ref = nullptr;                       // ~0,1 s antes: o cone acende inteiro de uma vez
    for (auto &o : rosas) if (t - o.t >= .08 && t - o.t < .3) ref = &o;      // o quadro mais novo entre 0,08 e 0,3 s antes
    if (ref && t - t_onda > 2) {
        double melhor = .45; Onda o{t, -1, 0};
        for (int l = 0; l < 4; l++) {
            int dentro = 0, acesas = 0, fora = 0, sobra = 0;
            for (auto &[c, v] : a.v) {
                auto k = ref->v.find(c); if (k == ref->v.end()) continue;
                bool acendeu = v - k->second > .8f && v > 1.f;                   // o rosa da casa subiu mais de .8 e passou de 1
                if (mapa.pega(c, l, nada)) dentro++, acesas += acendeu; else fora++, sobra += acendeu;
            }
            if (acesas < 5) continue;
            // a nota: a parte do cone na tela que acendeu, menos 1,5 vez a parte de fora dele que tambem acendeu
            double v = (double)acesas / dentro - 1.5 * sobra / std::max(1, fora);
            if (v > melhor) melhor = v, o.lado = l, o.casas = acesas;
        }
        if (o.lado >= 0) r.onda = o, t_onda = t;
    }
    rosas.push_back(std::move(a));
    while (rosas.size() > 12) rosas.pop_front();     // guarda os ultimos 12 quadros
}

// Esquece a janela do jogo, o minimapa, o lugar e o meu nome: a imagem mudou de tamanho, ou o meu nome saiu de onde ficava. Os
// nomes ja lidos da party ficam.
void Visao::recomecar() {
    janela.reset(); canto_mapa.reset(); lugar.reset(); antes_cinza.clear(); mexeu.assign(mexeu.size(), 0); amostras = 0;
    rosas.clear(); muros.clear(); sem_muro.clear(); vistos.clear(); erros = sem_nome = 0; meu_nome.clear(); no_chao = mapa_bom = false; procuras = negou = 0; palpite.reset();
}

// Le um quadro; a ordem dos passos esta no alto do arquivo. partes[]: quantos ms cada um levou (o lugar, a gente, a onda, as
// magic walls).
Leitura Visao::ler(const Quadro &q, double t) {
    Leitura r; r.t = t; auto antes = std::chrono::steady_clock::now(); for (auto &p : partes) p = 0;
    auto parte = [&](int i) { auto a = std::chrono::steady_clock::now(); partes[i] = std::chrono::duration<float, std::milli>(a - antes).count(); antes = a; };
    if (q.w != lw || q.h != lh) { if (lw) recomecar(); lw = q.w; lh = q.h; }       // a imagem mudou de tamanho: o que foi achado nao vale mais
    if (!janela) { estado = "procurando a janela do jogo"; procurar_janela(q, t); }
    r.janela = janela.has_value();
    if (!janela) return r;
    if (pelo_chao(q, t)) r.minimapa = true, conferir_mapa(q, t);           // o chao basta; o minimapa fica de reserva
    else if (!no_chao || (mapa_bom && canto_mapa)) {
        // O chao nao deu o lugar neste quadro. Vale o minimapa, se o chao ainda nao tinha achado nada ou se o minimapa foi
        // conferido. Lido por ele, a conta do chao recomeca dessa casa.
        r.minimapa = achar_lugar(q, t); if (!lugar) no_chao = false;
        if (no_chao && r.minimapa) { if (int z = desenho_de((*lugar)[2])) chao.z = z; for (int k = 0, d = chao.z - (*lugar)[2]; k < 2; k++) cam[k] = pe[k] = (*lugar)[k] - d, passo[k] = 0; }
    }
    parte(0);
    const bool velho = no_chao && !r.minimapa;       // sem um nem outro neste quadro: nada a dizer de quem esta onde
    if (!lugar || t - t_lugar > 1) {                 // outra hunt: aqui so os avisos servem, e eles perguntam se ha luta
        // sem lugar lido ha mais de 1 s: so conta as barras de quem nao e da party, a cada 0,5 s
        if (t - t_bichos > .5) { t_bichos = t; bichos = 0; for (auto &b : barras(q)) bichos += !b.escudo; }
        r.bichos = bichos; estado = "procurando o lugar no mapa"; return r;
    }
    r.eu = *lugar; r.achado = achado;
    if (!velho) { ler_gente(q, t, r); parte(1); if (!janela) return Leitura{}; }       // ler_gente pode dar a janela do jogo por perdida
    if (t - t_bicho < BICHO_S && !no_chao && r.minimapa) t_certo = t;       // o chao esta coberto, mas o bicho e o minimapa sao daqui
    r.certo = t - t_certo < CERTO_S;
    ver_onda(q, t, r); parte(2);
    if (!velho) ver_muros(q, t), parte(3);
    for (auto &[c, m] : muros) if (m.vezes > 1) r.muros.push_back({c, m.nasceu, m.visto});      // so a vista duas vezes, ou uma vez bem nitida
    estado = "lendo";
    return r;
}
