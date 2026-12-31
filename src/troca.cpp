// O aviso de troca, achado pelo efeito que nasce na casa de quem vai ser trocado (troca_modelos.h).
//
// O efeito e pequeno, meio transparente e passa por baixo de outros. A cor sozinha nao basta, nem a forma: a conta e feita no tempo. O fundo de
// cada ponto e a mediana dele nas horas em que o efeito nao o pinta; a opacidade e quanto o ponto saiu do fundo na direcao da cor do efeito.
// A nota e a media dela onde e quando o efeito devia estar, menos a media nos mesmos pontos nas outras horas. Uma magia por cima muda as duas
// medias juntas, e a nota fica perto de zero.
#include "troca.h"
#include "troca_modelos.h"
#include <algorithm>
#include <cmath>
#include <emmintrin.h>
#include <tuple>

static const double ANTES = .3;                      // segundos antes do efeito que entram no fundo
static const float LIMITE = .24f;                    // nota minima
static const double CEDO = .4;                       // segundos: com 8 dos 10 desenhos vistos a nota ja e a mesma, e o aviso sai .1 s antes
static const float PASSA = .06f;                     // o que a peneira precisa ver numa casa para ela ir para a conta inteira: passa 1 em 40
static const double SUMIDO = 8, PASSOS = 5;          // segundos em que quem saiu da vista ainda pode ser o dono de uma marca; e quantas casas ele anda por segundo
static const double MEIA = .025, VIRADA = .2;        // segundos: quanto a hora do nascimento pode variar em volta da tentada; e a parte do desenho em que ele e o vizinho valem
static const int SOBRA = 8;                          // px em volta da janela que entram na medida das bordas
static const double MESMA = .4;                      // segundos: duas marcas na mesma pessoa mais perto que isso sao a mesma

Troca::Troca() {
    std::map<std::pair<int, int>, int> qual;
    for (int f = 0; f < FASES; f++) for (const char *s = TROCA_FASES[f]; *s; s += 3) {
        const int x = s[0] - '0' - P, y = s[1] - '0' - P; auto [k, novo] = qual.insert({{x, y}, (int)pontos.size()}); if (novo) pontos.push_back({x, y});
        desenhos[f].push_back({k->second, {}}); for (int b = 0; b < 3; b++) desenhos[f].back().cor[b] = TROCA_CORES[s[2] - '0'][b];
    }
    // a cor media de cada ponto, nos desenhos que o pintam
    std::vector<int> n(pontos.size()); for (auto &d : desenhos) for (auto &p : d) { n[p.qual]++; for (int b = 0; b < 3; b++) pontos[p.qual].media[b] += p.cor[b]; }
    for (size_t k = 0; k < pontos.size(); k++) for (float &v : pontos[k].media) v /= n[k];
    // os pontos dos desenhos 3 a 5, os maiores, para a peneira
    std::map<int, Meio> m; for (int f = 0; f < 3; f++) for (auto &p : desenhos[3 + f]) { auto &g = m[p.qual]; g.onde = (pontos[p.qual].y * L + pontos[p.qual].x) * 3; g.fases |= 1 << f; for (int b = 0; b < 3; b++) g.cor[f][b] = p.cor[b], g.media[b] = pontos[p.qual].media[b]; }
    for (auto &[k, g] : m) meio.push_back(g);
}

// A mediana de cada uma das m posicoes, entre as n linhas de v. As linhas sao ordenadas entre si aos pares, a posicao toda de uma vez
static void mediana(uint8_t *v, int n, int m) {
    for (int a = 0; a <= n / 2; a++) for (int b = n - 1; b > a; b--) {
        uint8_t *x = v + (size_t)(b - 1) * m, *y = v + (size_t)b * m;
        int k = 0; for (; k + 16 <= m; k += 16) { const __m128i p = _mm_loadu_si128((const __m128i *)(x + k)), q = _mm_loadu_si128((const __m128i *)(y + k)); _mm_storeu_si128((__m128i *)(x + k), _mm_min_epu8(p, q)); _mm_storeu_si128((__m128i *)(y + k), _mm_max_epu8(p, q)); }
        for (; k < m; k++) { const uint8_t p = x[k], q = y[k]; x[k] = std::min(p, q); y[k] = std::max(p, q); }
    }
}

Troca::Nota Troca::nota(const Casa &c, double t0) const {
    static constexpr int MAX = 24; struct Vez { const uint8_t *p; double t; int x, y; }; Vez v[MAX]; int n = 0; Nota r;
    for (auto &f : fotos) if (f.t > t0 - ANTES && f.t < t0 + FASE * (FASES + 1) && f.eu[2] == c[2] && n < MAX)
        v[n++] = {f.bgr.data(), f.t, (int)std::lround((c[0] - f.eu[0] + 7 + f.fx) * P), (int)std::lround((c[1] - f.eu[1] + 5 + f.fy) * P)};
    if (n < 10) return r;
    // os pontos que cairam dentro da tela em todos os quadros
    int x0 = -P, x1 = P, y0 = -P, y1 = P; for (int k = 0; k < n; k++) x0 = std::max(x0, -v[k].x), x1 = std::min(x1, L - v[k].x), y0 = std::max(y0, -v[k].y), y1 = std::min(y1, A - v[k].y);
    static thread_local std::vector<int> lugar; static thread_local std::vector<uint8_t> cru, ordem; int m = 0;
    lugar.assign(pontos.size(), -1); static thread_local std::vector<int> onde; onde.clear();
    for (size_t k = 0; k < pontos.size(); k++) if (auto &p = pontos[k]; p.x >= x0 && p.x < x1 && p.y >= y0 && p.y < y1) lugar[k] = m++, onde.push_back((int)k);
    if (m < (int)pontos.size() / 2) return r;
    cru.resize((size_t)n * m * 3);
    for (int k = 0; k < n; k++) { const uint8_t *q = v[k].p + ((size_t)v[k].y * L + v[k].x) * 3; uint8_t *o = &cru[(size_t)k * m * 3]; for (int i = 0; i < m; i++, o += 3) { auto &p = pontos[onde[i]]; const uint8_t *a = q + (p.y * L + p.x) * 3; o[0] = a[0]; o[1] = a[1]; o[2] = a[2]; } }
    // o fundo: o efeito pinta cada ponto em 2 dos 10 desenhos, na media, e nao mexe na mediana
    ordem = cru; mediana(ordem.data(), n, m * 3); const uint8_t *B = &ordem[(size_t)(n / 2) * m * 3];
    // quanto cada ponto saiu do fundo: por ponto e canal, os n quadros em seguida
    static thread_local std::vector<float> saiu, media; saiu.resize((size_t)m * 3 * MAX); media.resize((size_t)m * MAX);
    for (int i = 0; i < m * 3; i++) for (int k = 0; k < n; k++) saiu[(size_t)i * MAX + k] = (float)(cru[(size_t)k * m * 3 + i] - B[i]);
    // Quanto o ponto i saiu do fundo na direcao da cor, em cada quadro: a opacidade do efeito nele
    auto opaco = [&](int i, const float *cor, float *o) {
        float d[3], e = 0; for (int b = 0; b < 3; b++) d[b] = cor[b] - B[i * 3 + b], e += d[b] * d[b];
        e = 1 / std::max(e, 400.f); const float *p = &saiu[(size_t)i * 3 * MAX], *q = p + MAX, *r = q + MAX;
        const __m128 a = _mm_set1_ps(d[0] * e), b = _mm_set1_ps(d[1] * e), c = _mm_set1_ps(d[2] * e), de = _mm_set1_ps(-.5f), ate = _mm_set1_ps(1.5f);
        for (int k = 0; k < n; k += 4) _mm_storeu_ps(o + k, _mm_min_ps(ate, _mm_max_ps(de, _mm_add_ps(_mm_add_ps(_mm_mul_ps(a, _mm_loadu_ps(p + k)), _mm_mul_ps(b, _mm_loadu_ps(q + k))), _mm_mul_ps(c, _mm_loadu_ps(r + k))))));
    };
    auto soma = [&](float *a, const float *b) { for (int k = 0; k < n; k += 4) _mm_storeu_ps(a + k, _mm_add_ps(_mm_loadu_ps(a + k), _mm_loadu_ps(b + k))); };
    // por quadro e desenho: a media nos pontos do desenho, com a cor dele, menos a dos outros pontos, com a cor media
    float todos[MAX] = {}, mostra[MAX][FASES];
    for (int i = 0; i < m; i++) opaco(i, pontos[onde[i]].media, &media[(size_t)i * MAX]), soma(todos, &media[(size_t)i * MAX]);
    for (int f = 0; f < FASES; f++) {
        float com[MAX] = {}, igual[MAX] = {}, o[MAX]; int de = 0;
        for (auto &p : desenhos[f]) if (const int i = lugar[p.qual]; i >= 0) de++, opaco(i, p.cor, o), soma(com, o), soma(igual, &media[(size_t)i * MAX]);
        if (de < (int)desenhos[f].size() / 2 || m <= de) return r;      // mais da metade fora da tela
        for (int k = 0; k < n; k++) mostra[k][f] = com[k] / de - (todos[k] - igual[k]) / (m - de);
    }
    // com o quadro tirado perto da virada de um desenho para o outro, vale o que estiver na tela
    auto conta = [&](double t, int *fases) {
        float s = 0; int m = 0; if (fases) *fases = 0;
        for (int k = 0; k < n; k++) {
            const double u = (v[k].t - t) / FASE; const int a = (int)std::floor(u - VIRADA), b = (int)std::floor(u + VIRADA); if (b < 0 || a >= FASES) continue;
            const float x = a < 0 ? mostra[k][b] : b >= FASES ? mostra[k][a] : std::max(mostra[k][a], mostra[k][b]); s += x; m++; if (fases) *fases += x > .1f;
        }
        return m < FASES - 3 ? -1.f : s / m;
    };
    for (double d = -MEIA; d <= MEIA + 1e-6; d += FASE / 4) { int f; if (const float x = conta(t0 + d, &f); x > r.v) r.v = x, r.t0 = t0 + d, r.fases = f; }
    if (r.v > 0) r.antes = conta(r.t0 - FASE, nullptr), r.depois = conta(r.t0 + FASE, nullptr);
    return r;
}

bool Troca::escolher(double t0) {
    static const double HORAS[] = {-.28, -.2, -.12, -.05, .375, .175, .225, .275}; static_assert(sizeof HORAS / sizeof *HORAS == FUNDO + 3);
    for (int k = 0; k < FUNDO + 3; k++) { vez[k] = nullptr; double longe = .04; for (auto &g : fotos) if (const double d = std::abs(g.t - t0 - HORAS[k]); d < longe) longe = d, vez[k] = &g; if (!vez[k]) return false; }
    return true;
}

// Primeiro com 1 ponto em cada 4, e so quem passa nisso e visto com todos
bool Troca::peneira(const Casa &c) const {
    static constexpr int N = FUNDO + 3; const uint8_t *q[N];
    for (int k = 0; k < N; k++) {
        const Foto &f = *vez[k]; if (f.eu[2] != c[2]) return false;
        const int x = (int)std::lround((c[0] - f.eu[0] + 7 + f.fx) * P), y = (int)std::lround((c[1] - f.eu[1] + 5 + f.fy) * P); if (x < P || y < P || x > L - P || y > A - P) return false;
        q[k] = f.bgr.data() + ((size_t)y * L + x) * 3;
    }
    for (int salto : {4, 1}) {
        const int n = ((int)meio.size() + salto - 1) / salto, m = n * 3; static thread_local std::vector<uint8_t> v; v.resize((size_t)m * N);
        for (int k = 0; k < N; k++) { uint8_t *o = &v[(size_t)k * m]; const uint8_t *p = q[k]; for (int i = 0; i < n; i++, o += 3) { const uint8_t *a = p + meio[(size_t)i * salto].onde; o[0] = a[0]; o[1] = a[1]; o[2] = a[2]; } }
        mediana(v.data(), FUNDO, m); const uint8_t *B = &v[(size_t)(FUNDO / 2) * m]; float s = 0;
        for (int f = 0; f < 3; f++) {
            const uint8_t *a = &v[(size_t)(FUNDO + f) * m], *b = B; float com = 0, sem = 0; int nc = 0;
            for (int i = 0; i < n; i++, a += 3, b += 3) {
                auto &g = meio[(size_t)i * salto]; const bool pinta = g.fases >> f & 1; const float *cor = pinta ? g.cor[f] : g.media; float e = 0, d = 0;
                for (int k = 0; k < 3; k++) { const float w = cor[k] - b[k]; e += w * w; d += w * (a[k] - b[k]); }
                d = std::clamp(d / std::max(e, 400.f), -.5f, 1.5f); if (pinta) com += d, nc++; else sem += d;
            }
            if (nc && nc < n) s += com / nc - sem / (n - nc);
        }
        if (s / 3 < (salto > 1 ? .02f : PASSA)) return false;
    }
    return true;
}

// Uma borda do eixo: a primeira posicao, vindo de fora, em que a imagem muda mais que a metade do que muda la dentro. passo: 1 para a do comeco, -1 para a do fim
static int borda(const std::vector<float> &muda, int perto, int passo) {
    const int n = (int)muda.size(); std::vector<float> d;
    for (int k = 12; k < 60; k++) if (const int i = perto + passo * k; i >= 0 && i < n) d.push_back(muda[i]);
    if (d.size() < 30) return -1;
    std::nth_element(d.begin(), d.begin() + d.size() / 2, d.end()); const float meio = d[d.size() / 2] / 2;
    for (int k = -SOBRA; k <= SOBRA; k++) if (const int i = perto + passo * k; i >= 0 && i < n && muda[i] > meio) return i;
    return -1;
}

// O comeco e o tamanho de um eixo, com fracao: perto das bordas a e b (a primeira e a ultima posicao de dentro), o encaixe em que as viradas de um ponto
// do jogo para o outro caem onde a imagem mais difere. Um ponto inteiro de erro encaixa quase igual: por isso cada px de distancia das bordas custa 3%.
// Os que empatam sao os vizinhos de um quarto de px: vale o do meio deles
static std::pair<double, double> grade(const std::vector<float> &difere, int a, int b, int pontos, double tamanho) {
    double melhor = -1, sx = 0, sw = 0; int n = 0; const double w0 = tamanho > 0 ? tamanho : b - a + 1;
    for (double w = w0 - (tamanho > 0 ? .5 : 1.5); w <= w0 + (tamanho > 0 ? .5 : 1.5) + .01; w += .25) for (double x = a - .75; x <= a + .76; x += .25) {
        const double fora = std::abs(x - a) + std::abs(x + w - b - 1); if (std::abs(x + w - b - 1) > .8) continue;
        double s = 0; for (int k = 1; k < pontos; k++) if (const size_t i = (size_t)std::max(0., x + k * w / pontos + .5); i < difere.size()) s += difere[i];
        s *= 1 - .03 * fora;
        if (s > melhor * 1.0005) melhor = s, sx = x, sw = w, n = 1; else if (s > melhor * .9995) sx += x, sw += w, n++;
    }
    return {sx / std::max(1, n), sw / std::max(1, n)};
}

int Troca::sobra() const { return medida ? 0 : SOBRA; }

void Troca::acertar(const Quadro &q, double t, const Visao::Ret &j) {
    auto longe = [&](const Visao::Ret &a, double px) { return std::max({std::abs(a.x - j.x), std::abs(a.y - j.y), std::abs(a.w - j.w), std::abs(a.h - j.h)}) > px; };
    if (!base || longe(*base, 1)) { base = j; medida = false; medidas = 0; cinza.clear(); t_medida = -1e9; if (exata && longe(*exata, 5)) exata.reset(); }
    if (medida || t - t_medida < .4) return;
    t_medida = t; const int X0 = std::max(1, (int)j.x - SOBRA), X1 = std::min(q.w, (int)(j.x + j.w) + SOBRA), Y0 = std::max(1, (int)j.y - SOBRA), Y1 = std::min(q.h, (int)(j.y + j.h) + SOBRA), l = X1 - X0;
    if (l < 100 || Y1 - Y0 < 100) return;
    std::vector<uint8_t> g((size_t)l * (Y1 - Y0));
    for (int y = Y0; y < Y1; y++) { const uint8_t *p = q.em(X0, y); uint8_t *o = &g[(size_t)(y - Y0) * l]; for (int x = 0; x < l; x++, p += 4) o[x] = (uint8_t)((p[0] + 2 * p[1] + p[2]) / 4); }
    if (cinza.size() == g.size()) {
        if (!medidas) for (auto *e : {&ex, &ey}) e->muda.assign(std::max(q.w, q.h), 0), e->difere.assign(std::max(q.w, q.h), 0);
        // longe dos cantos, para uma borda nao entrar na conta da outra
        size_t mudou = 0; for (size_t i = 0; i < g.size(); i += 11) mudou += std::abs(g[i] - cinza[i]) > 9;
        if (mudou * 11 > g.size() / 12) {
            for (int y = 3 * SOBRA; y < Y1 - Y0 - 3 * SOBRA; y += 2) for (int x = 1; x < l; x++) { const size_t i = (size_t)y * l + x; ex.muda[X0 + x] += (float)std::abs(g[i] - cinza[i]); ex.difere[X0 + x] += (float)std::abs(g[i] - g[i - 1]); }
            for (int y = 1; y < Y1 - Y0; y++) for (int x = 3 * SOBRA; x < l - 3 * SOBRA; x += 2) { const size_t i = (size_t)y * l + x; ey.muda[Y0 + y] += (float)std::abs(g[i] - cinza[i]); ey.difere[Y0 + y] += (float)std::abs(g[i] - g[i - l]); }
            medidas++;
        }
    }
    cinza.swap(g); if (medidas < 12) return;
    const int a = borda(ex.muda, (int)j.x, 1), b = borda(ex.muda, (int)(j.x + j.w) - 1, -1), c = borda(ey.muda, (int)j.y, 1), d = borda(ey.muda, (int)(j.y + j.h) - 1, -1);
    Visao::Ret r = j;
    if (a >= 0 && b > a && c >= 0 && d > c && std::abs((b - a + 1) * 11. / 15 - (d - c + 1)) < 3) {
        std::tie(r.x, r.w) = grade(ex.difere, a, b, L, 0); std::tie(r.y, r.h) = grade(ey.difere, c, d, A, r.w * 11 / 15);
        char s[120]; snprintf(s, sizeof s, "janela exata: %.2f %.2f %.2f %.2f, bordas %d %d %d %d\n", r.x, r.y, r.w, r.h, a, c, b, d); relato += s;
        exata = r; medida = true; return;
    }
    // outra tentativa daqui a pouco; ate la vale a janela como a Visao achou
    relato += "janela exata: sem bordas claras\n"; if (!exata) exata = j;
    medidas = 0; cinza.clear(); t_medida = t + 20;
}

// O efeito de verdade cai para a metade quando a hora erra por um desenho. Uma magia por cima fica igual.
bool Troca::Nota::firme() const { return v > LIMITE && antes < .6f * v && depois < .8f * v && fases >= 7; }

// Numa casa em que alguem estava, ou do lado dela, e dessa pessoa. Longe de todos os que vejo, e de quem sumiu da vista ha pouco (o nome coberto por
// outros) e podia ter chegado ali; por fim, de quem esta a duas casas, porque quem anda e lido ate um passo atrasado
void Troca::marcar(const Casa &c, double nasceu, const Nota &n, int bichos) {
    const std::string *dono = nullptr; double melhor = 1e9, sumiu = 0; auto dist = [&](const Casa &a) { return std::max(std::abs(a[0] - c[0]), std::abs(a[1] - c[1])) + .01 * (std::abs(a[0] - c[0]) + std::abs(a[1] - c[1])); };
    auto vejo = [&](double ate) { for (auto &[nome, v] : onde) for (auto &[h, casa] : v) if (std::abs(h - nasceu) < .1 && casa[2] == c[2]) if (const double d = dist(casa); d < ate && d < melhor) melhor = d, dono = &nome; };
    vejo(1.1); if (!dono) for (auto &[nome, v] : onde) if (const auto &[h, casa] = v.back(); nasceu - h > .1 && casa[2] == c[2]) if (const double d = dist(casa); d < 1.1 + PASSOS * (nasceu - h) && d < melhor) melhor = d, dono = &nome, sumiu = nasceu - h;
    if (!dono) vejo(2.1);
    achadas.push_back({n.t0, c}); char b[200];
    snprintf(b, sizeof b, "troca: %s em %d %d, nota %.2f, antes %.2f, depois %.2f, %d desenhos, %d criaturas, sem ver ha %.1f s\n", dono ? dono->c_str() : "nao sei quem", c[0], c[1], n.v, n.antes, n.depois, n.fases, bichos, sumiu); relato += b;
    if (dono) marcas[*dono] = {n.t0, n.v, bichos};
}

void Troca::ver(const Quadro &q, double t, const Visao::Ret &janela, const Casa &eu, double fx, double fy, const std::vector<Alguem> &gente, int bichos) {
    acertar(q, t, janela); if (!exata) return;
    const auto &j = *exata;
    if (!fotos.empty() && (t <= fotos.back().t || t - fotos.back().t > .5)) fotos.clear(), onde.clear();
    Foto f{t, eu, fx, fy, {}}; if (fotos.size() > 24 || (!fotos.empty() && t - fotos.front().t > 1.2)) f.bgr = std::move(fotos.front().bgr), fotos.pop_front();
    f.bgr.resize((size_t)L * A * 3);
    // cada ponto do jogo ocupa um ou mais px, de virada a virada: vale a media de dois deles, em diagonal
    static thread_local std::vector<int> x0, x1, y0, y1;
    auto lugares = [](double comeco, double tamanho, int n, int maximo, std::vector<int> &a, std::vector<int> &b) {
        a.resize(n); b.resize(n); auto virada = [&](int k) { return (int)std::floor(comeco + k * tamanho / n + .5); };
        for (int k = 0; k < n; k++) { const int v = virada(k), px = std::max(1, virada(k + 1) - v); a[k] = std::clamp(v + px / 4, 0, maximo - 1); b[k] = std::clamp(v + px * 3 / 4, 0, maximo - 1); }
    };
    lugares(j.x, j.w, L, q.w, x0, x1); lugares(j.y, j.h, A, q.h, y0, y1);
    for (int y = 0; y < A; y++) {
        const uint8_t *a = q.em(0, y0[y]), *b = q.em(0, y1[y]); uint8_t *o = &f.bgr[(size_t)y * L * 3];
        for (int x = 0; x < L; x++, o += 3) {
            const uint8_t *c = a + x0[x] * 4, *d = b + x1[x] * 4; o[0] = (uint8_t)((c[0] + d[0] + 1) / 2); o[1] = (uint8_t)((c[1] + d[1] + 1) / 2); o[2] = (uint8_t)((c[2] + d[2] + 1) / 2);
        }
    }
    fotos.push_back(std::move(f));
    for (auto &p : gente) if (!p.nome.empty() && t - p.visto < .001) onde[p.nome].push_back({t, p.casa});
    std::erase_if(onde, [&](auto &k) {
        auto &v = k.second; while (v.size() > 1 && t - v.front().first > 1.5) v.pop_front();
        return t - v.back().first > SUMIDO || std::none_of(gente.begin(), gente.end(), [&](const Alguem &p) { return p.nome == k.first; });       // o nome lido torto some quando o certo aparece
    });
    while (!achadas.empty() && t - achadas.front().t > 2) achadas.pop_front();
    auto olhar = [&](const Casa &c, double nasceu, bool cedo) {
        // a mesma marca, vista em outro quadro ou, fraca, na casa do lado
        for (auto &a : achadas) if (const int d = std::max(std::abs(a.casa[0] - c[0]), std::abs(a.casa[1] - c[1])); std::abs(a.t - nasceu) < (d ? MESMA / 2 : MESMA) && d <= 1) return;
        const Nota n = nota(c, nasceu); if (n.firme()) marcar(c, nasceu, n, bichos); else if (cedo && n.v > LIMITE / 2) quase.push_back({nasceu, c});
    };
    // As casas da party vao direto para a conta. As outras passam antes pela peneira: as vizinhas delas e as que alguem sumido pode ter alcancado
    const double nasceu = t - CEDO; std::set<Casa> dela; std::vector<std::pair<Casa, double>> perto;
    for (auto &[nome, v] : onde) {
        bool viu = false; for (auto &[h, c] : v) if (std::abs(h - nasceu) < .1) dela.insert(c), viu = true;
        if (!viu) perto.push_back({v.back().second, 1 + PASSOS * std::max(0., nasceu - v.back().first)});
    }
    for (auto &c : dela) olhar(c, nasceu, true), perto.push_back({c, 1});
    if (escolher(nasceu)) for (int y = -5; y <= 5; y++) for (int x = -7; x <= 7; x++) {
        const Casa c{eu[0] + x, eu[1] + y, eu[2]};
        if (!dela.count(c) && std::any_of(perto.begin(), perto.end(), [&](auto &p) { return std::max(std::abs(p.first[0] - c[0]), std::abs(p.first[1] - c[1])) <= p.second; }) && peneira(c)) olhar(c, nasceu, true);
    }
    // as que ficaram na duvida, outra vez, com os 10 desenhos vistos
    for (; !quase.empty() && t - quase.front().t > FASE * FASES - .001; quase.pop_front()) if (t - quase.front().t < FASE * FASES + .06) olhar(quase.front().casa, quase.front().t, false);
}
