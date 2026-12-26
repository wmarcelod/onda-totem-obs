#include "diario.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

static const double DIZ[] = {1, .5, .15}, OLHA[] = {-.5, .1, .6};        // segundos antes da onda em que anoto o que disse; e em que tiro cada imagem
static const double ANTES = .5, DEPOIS = 1.1, FECHA = 1.2;               // onde a onda pode acender em volta da hora prevista

std::string Tempos::resumo() {
    if (v.empty()) return "null";
    std::sort(v.begin(), v.end()); char b[60]; snprintf(b, sizeof b, "[%.1f,%.1f,%.0f]", v[v.size() / 2], v[v.size() * 9 / 10], v.back()); v.clear(); return b;
}

static Registro::Foto tirar(const Quadro &q, const Visao::Ret &j, double t) {
    const int L = Registro::LARGURA, A = Registro::ALTURA; Registro::Foto f{t, std::vector<uint8_t>((size_t)L * A * 3)};
    for (int y = 0; y < A; y++) {
        int y0 = std::clamp((int)(j.y + y * j.h / A), 0, q.h - 1), y1 = std::clamp((int)(j.y + (y + 1) * j.h / A), y0 + 1, q.h);
        for (int x = 0; x < L; x++) {
            int x0 = std::clamp((int)(j.x + x * j.w / L), 0, q.w - 1), x1 = std::clamp((int)(j.x + (x + 1) * j.w / L), x0 + 1, q.w), s[3] = {}, n = 0;
            for (int b = y0; b < y1; b++) for (int a = x0; a < x1; a++, n++) { const uint8_t *p = q.em(a, b); s[0] += p[0]; s[1] += p[1]; s[2] += p[2]; }
            for (int c = 0; c < 3; c++) f.bgr[((size_t)y * L + x) * 3 + c] = (uint8_t)(s[c] / n);
        }
    }
    return f;
}

void Diario::ver(const Quadro &q, double t, const Leitura &r, const Visao &v, const Painel &p, bool imagens, double gasto) {
    gastos.por(gasto);
    if (alvo && t > alvo->t + FECHA) { if (t < alvo->t + FECHA + 1) fechar(v.mapa, p); alvo.reset(); }
    auto o = p.proxima(t);
    if (o && o->t - t < DIZ[0] + .1 && o->t - t > .05 && (!alvo || std::abs(alvo->t - o->t) < 1)) {      // ate perto da onda a hora dela ainda se acerta
        if (!alvo) ditos.clear(), quadros.clear(), fotos.clear(), eu.reset();
        alvo = o;
    }
    if (!alvo || !r.eu || !v.janela) return;
    Quadrinho k{t, {}, {}}; if (!v.rosas.empty() && v.rosas.back().t == t) k.rosa = v.rosas.back().v;
    for (auto &g : r.gente) if (!g.nome.empty()) k.gente[g.nome] = {g.casa, g.eu && p.minha.vida >= 0 ? p.minha.vida : g.vida};
    double falta = alvo->t - t;
    if (ditos.size() < std::size(DIZ) && falta > .05 && falta <= DIZ[ditos.size()]) {
        Dito d{falta, {}}; for (auto &g : r.gente) if (!g.nome.empty()) d.gente[g.nome] = {g.casa, p.lados(g.casa, v.mapa, *alvo) >> alvo->lado & 1};
        ditos.push_back(d); muros = p.muros; eu = r.eu;
    }
    if (imagens && fotos.size() < std::size(OLHA) && -falta >= OLHA[fotos.size()]) fotos.push_back(tirar(q, *v.janela, t));
    quadros.push_back(std::move(k));
}

void Diario::fechar(const Mapa &mapa, const Painel &p) {
    if (ditos.empty() || !eu) return;
    // o quadro em que o cone acende: todas as casas dele ficam rosa juntas; ao redor dele, as que acenderam um quadro antes ou depois
    auto acesas = [&](size_t i, std::set<Casa> &s) {
        const Quadrinho *ref = nullptr; for (size_t j = 0; j < i; j++) if (double d = quadros[i].t - quadros[j].t; d >= .08 && d < .3) ref = &quadros[j];
        if (!ref) return; for (auto &[c, x] : quadros[i].rosa) if (auto k = ref->rosa.find(c); x > 1 && k != ref->rosa.end() && x - k->second > .8f) s.insert(c);
    };
    double melhor = .08; size_t onde = quadros.size(); int cone = 0;
    for (size_t i = 0; i < quadros.size(); i++) {
        if (double d = quadros[i].t - alvo->t; d < -ANTES || d > DEPOIS || quadros[i].rosa.empty()) continue;
        std::set<Casa> s; acesas(i, s); int dentro = 0, sim = 0, fora = 0, sobra = 0;
        for (auto &[c, x] : quadros[i].rosa) { bool a = s.count(c); if (mapa.pega(c, alvo->lado, {})) dentro++, sim += a; else fora++, sobra += a; }
        if (sim < 4) continue; double n = (double)sim / dentro - 1.5 * sobra / std::max(1, fora); if (n > melhor) melhor = n, onde = i, cone = dentro;
    }
    std::set<Casa> s; if (onde < quadros.size()) for (size_t i = onde ? onde - 1 : 0; i < std::min(quadros.size(), onde + 3); i++) acesas(i, s);
    // uma casa sozinha pode ter acendido por uma magia: quem diz onde a onda passou e o desenho inteiro, com as paredes que melhor o explicam
    std::vector<Casa> casas, paredes; if (onde < quadros.size()) for (auto &[c, x] : quadros[onde].rosa) if (mapa.pega(c, alvo->lado, {})) casas.push_back(c);
    for (auto i = s.begin(); i != s.end();) i = mapa.pega(*i, alvo->lado, {}) ? std::next(i) : s.erase(i);
    for (auto &[w, m] : muros) if (paredes.size() < 5 && std::any_of(casas.begin(), casas.end(), [&](const Casa &c) { return !mapa.pega(c, alvo->lado, {w}); })) paredes.push_back(w);
    double explica = 0; std::set<Casa> de_pe;
    for (int k = 0; casas.size() >= 6 && k < 1 << paredes.size(); k++) {
        std::set<Casa> w; for (size_t i = 0; i < paredes.size(); i++) if (k >> i & 1) w.insert(paredes[i]);
        int certas = 0; for (auto &c : casas) certas += mapa.pega(c, alvo->lado, w) == (s.count(c) > 0);
        if (double e = (double)certas / casas.size(); e > explica) explica = e, de_pe = w;
    }
    const bool claro = explica >= .8;
    Registro f; f.t = alvo->t; f.lado = alvo->lado; std::string g, w; char b[160];
    std::set<std::string> nomes; for (auto &d : ditos) for (auto &[n, x] : d.gente) nomes.insert(n);
    if (onde < quadros.size()) for (auto &[n, x] : quadros[onde].gente) nomes.insert(n);
    for (auto &n : nomes) {
        std::string disse; int ultimo = -1;
        for (auto &d : ditos) { auto i = d.gente.find(n); disse += (disse.empty() ? "" : ",") + (i == d.gente.end() ? "null" : std::to_string(i->second.second)); ultimo = i == d.gente.end() ? -1 : i->second.second; }
        const std::pair<Casa, int> *aqui = nullptr; if (onde < quadros.size()) if (auto i = quadros[onde].gente.find(n); i != quadros[onde].gente.end()) aqui = &i->second;
        int tomou = aqui && claro ? (int)mapa.pega(aqui->first, alvo->lado, de_pe) : -1, v0 = -1, v1 = -1;
        for (auto &k : quadros) if (auto i = k.gente.find(n); i != k.gente.end() && i->second.second >= 0) { if (k.t < alvo->t - .1) v0 = i->second.second; else if (k.t < alvo->t + 1) v1 = v1 < 0 ? i->second.second : std::min(v1, i->second.second); }
        f.errou |= tomou >= 0 && tomou != ultimo;
        std::string casa = "null"; if (aqui) snprintf(b, sizeof b, "[%d,%d]", aqui->first[0] - (*eu)[0], aqui->first[1] - (*eu)[1]), casa = b;
        snprintf(b, sizeof b, "\"hit\":%s,\"hp\":[%d,%d]}", tomou < 0 ? "null" : tomou ? "1" : "0", v0, v1);
        // por onde andou e como a vida mexeu, em ms da onda: so quando muda
        std::string andou, vida; std::optional<Casa> pisou; int tinha = -1;
        for (auto &k : quadros) if (auto i = k.gente.find(n); i != k.gente.end()) {
            const int ms = (int)std::lround((k.t - alvo->t) * 1000); auto &[c, h] = i->second; char m[48];
            if ((!pisou || *pisou != c) && andou.size() < 400) snprintf(m, sizeof m, "%s[%d,%d,%d]", andou.empty() ? "" : ",", ms, c[0] - (*eu)[0], c[1] - (*eu)[1]), andou += m, pisou = c;
            if (h >= 0 && h != tinha && vida.size() < 300) snprintf(m, sizeof m, "%s[%d,%d]", vida.empty() ? "" : ",", ms, h), vida += m, tinha = h;
        }
        b[strlen(b) - 1] = 0;                        // tira o }
        g += (g.empty() ? "" : ",") + ("{\"n\":\"" + n.substr(0, 30)) + "\",\"at\":" + casa + ",\"said\":[" + disse + "]," + b + ",\"path\":[" + andou + "],\"life\":[" + vida + "]}";
    }
    for (auto &[c, m] : muros) if (w.size() < 1500) {        // onde; na hora da onda, ha quanto tempo de pe (-1: ja estava la) e visto; se contei com ela; e se segurou
        const bool mede = claro && std::count(paredes.begin(), paredes.end(), c);
        snprintf(b, sizeof b, "%s[%d,%d,%.2f,%.2f,%d,%s]", w.empty() ? "" : ",", c[0] - (*eu)[0], c[1] - (*eu)[1], m.nasceu < 0 ? -1. : alvo->t - m.nasceu, alvo->t - m.visto, (int)p.muro_vale(c, alvo->t), mede ? de_pe.count(c) ? "1" : "0" : "null"); w += b;
    }
    const int lidos = (int)gastos.v.size();
    snprintf(b, sizeof b, ",\"side\":%d,\"cone\":[%d,%d],\"fit\":%.2f,\"delay\":%.2f,\"ms\":%s,\"reads\":%d,", alvo->lado, cone, (int)s.size(), explica, onde < quadros.size() ? quadros[onde].t - alvo->t : -9., gastos.resumo().c_str(), lidos);
    f.dados = b + ("\"people\":[" + g + "],\"walls\":[" + w + "]"); if (f.errou) f.fotos = std::move(fotos);
    feito = std::move(f);
}

std::optional<Registro> Diario::pronto() { auto f = std::move(feito); feito.reset(); return f; }
