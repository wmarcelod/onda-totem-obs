#include "onda.h"
#include <algorithm>
#include <cmath>

static const double PERIODO = 6, VOLTA = 24;
static const double MURO = 16, MURO_MAX = 24, FOLGA = 1.2, VISTO_CERTO = 3, VISTO_DEVE = 8;    // segundos: quanto dura uma magic wall e quanto vale te-la visto. FOLGA: a onda chega ate .45 s depois da conta, e quem anda nota a parede ate .7 s depois
static const double NA_TELA = .6, LEMBRA = 120;      // sem ver a pessoa por isto, a casa dela nao vale mais; e ela sai da lista
static const int VX = 8, VY = 6;                     // o desenho: 17 x 13 casas em volta de mim

static double em_volta(double v) { return v - VOLTA * std::floor(v / VOLTA + .5); }

void Painel::somar(const Leitura &r, const Mapa &mapa) {
    if (!r.eu) return;
    t_leitura = r.t; eu = r.eu;
    for (auto &p : r.gente) {
        if (p.nome.empty() && !p.eu) continue;
        auto igual = std::find_if(gente.begin(), gente.end(), [&](const Membro &m) {
            return p.eu ? m.eu : !m.eu && parecidos(m.nome, p.nome); });
        if (igual == gente.end()) igual = gente.insert(p.eu ? gente.begin() : gente.end(), Membro{});
        *igual = {p.nome, p.casa, r.t, p.eu, p.vida};
    }
    // um nome lido torto antes nao fica como outra pessoa
    for (auto &p : r.gente) if (!p.nome.empty()) gente.erase(std::remove_if(gente.begin(), gente.end(), [&](const Membro &m) {
        return !m.eu && m.visto < r.t && parecidos(m.nome, p.nome); }), gente.end());
    gente.erase(std::remove_if(gente.begin(), gente.end(), [&](const Membro &m) { return r.t - m.visto > LEMBRA; }), gente.end());
    muros.clear(); for (auto &m : r.muros) muros[m.casa] = m;
    if (r.onda) { vistas.push_back({r.onda->t, r.onda->lado, r.onda->casas}); if (vistas.size() > 7) vistas.pop_front(); }
}

std::optional<Proxima> Painel::proxima(double agora) const {
    // cada onda vista diz quando a do norte sai; vale a hora em que mais ondas recentes concordam
    int melhor = 0; const Vista *base = nullptr;
    for (auto &a : vistas) {
        int n = 0; for (auto &b : vistas) n += std::abs(em_volta((a.t - a.lado * PERIODO) - (b.t - b.lado * PERIODO))) < .35;
        if (n >= melhor) melhor = n, base = &a;
    }
    if (melhor < 2) return std::nullopt;                                  // uma sozinha pode ser um clarao da luta
    std::vector<double> d; double norte = base->t - base->lado * PERIODO, ultima = 0;
    for (auto &b : vistas) if (double v = em_volta((b.t - b.lado * PERIODO) - norte); std::abs(v) < .35) d.push_back(v), ultima = b.t;
    std::sort(d.begin(), d.end()); norte += d[d.size() / 2];
    double k = std::ceil((agora - norte) / PERIODO);
    double espalha = d.size() > 1 ? (d.back() - d.front()) / 2 * 1000 : 60;
    return Proxima{norte + k * PERIODO, (int)(((long long)k % 4 + 4) % 4), std::max(30., espalha) + .02 * (agora - ultima)};
}

bool Painel::muro_deve(const Casa &c, double t) const {
    auto m = muros.find(c); if (m == muros.end()) return false;
    double n = m->second.nasceu, v = m->second.visto;
    return t < (n < 0 ? v + VISTO_DEVE : n + (std::max(MURO, v - n) + MURO_MAX) / 2);
}
bool Painel::muro_certo(const Casa &c, double t) const {
    auto m = muros.find(c); if (m == muros.end()) return false;
    double n = m->second.nasceu, v = m->second.visto; return t < (n < 0 ? v + VISTO_CERTO : n + MURO - FOLGA) && t_leitura - v < VISTO_CERTO;
}

// Se da para contar com ela na onda: na duvida a pessoa e avisada. Ela so conta enquanto continua a ser vista: em mundo Optional PvP cai se
// alguem pisa nela (26/12: vista nos ultimos 2 s, segurou 67 de 73; fora da tela ha mais tempo, 11 de 19).
bool Painel::muro_vale(const Casa &c, double t) const {
    auto m = muros.find(c); if (m == muros.end()) return false;
    double n = m->second.nasceu, v = m->second.visto;
    return t_leitura - v < VISTO_CERTO && t < (n < 0 ? v + PERIODO + .5 : n + MURO - FOLGA);
}

int Painel::lados(const Casa &c, const Mapa &mapa, const Proxima &o) const {
    int r = 0;
    for (int k = 0; k < 4; k++) {
        std::set<Casa> de_pe; for (auto &[p, m] : muros) if (muro_vale(p, o.t + k * PERIODO)) de_pe.insert(p);
        int l = (o.lado + k) % 4; if (mapa.pega(c, l, de_pe)) r |= 1 << l;
    }
    return r;
}

int Painel::protegido(const Casa &c, const Mapa &mapa, const Proxima &o) const {
    int r = 0; if (muros.empty()) return 0;
    for (int k = 0; k < 4; k++) {
        std::set<Casa> de_pe; for (auto &[p, m] : muros) if (muro_certo(p, o.t + k * PERIODO)) de_pe.insert(p);
        int l = (o.lado + k) % 4; if (!de_pe.empty() && mapa.pega(c, l, {}) && !mapa.pega(c, l, de_pe)) r |= 1 << l;
    }
    return r;
}

bool Painel::perto(const Mapa &mapa) const {
    return eu && std::any_of(mapa.totens.begin(), mapa.totens.end(), [&](const Casa &t) {
        return std::abs(t[2] - (*eu)[2]) <= 1 && std::abs(t[0] - (*eu)[0]) <= 40 && std::abs(t[1] - (*eu)[1]) <= 40; });
}

std::string Painel::corpo(double agora, const Mapa &mapa, double dif, double erro, const std::string &id) const {
    auto o = proxima(agora); if (!o || !eu) return "";
    auto no_site = [&](double t) { return std::to_string((long long)std::llround(t * 1000 + dif)); };
    std::string t, r, p; const bool desenha = mapa.tem_totem((*eu)[2]);          // sem totem no andar nao ha onda, nem desenho
    if (desenha) for (int y = -VY; y <= VY; y++) for (int x = -VX; x <= VX; x++) {
        Casa c{(*eu)[0] + x, (*eu)[1] + y, (*eu)[2]};
        bool totem = std::find(mapa.totens.begin(), mapa.totens.end(), c) != mapa.totens.end();
        t += totem ? 'T' : muro_certo(c, o->t) ? 'M' : muro_deve(c, agora) ? 'm' : mapa.segura(c) ? '#' : '.';
        r += "0123456789abcdef"[lados(c, mapa, *o)];
    }
    std::vector<bool> usado(lista.size());
    auto na_lista = [&](const std::string &n) {
        for (int k = 0; k < 2; k++) for (size_t i = 0; i < lista.size(); i++) if (auto &l = lista[i]; !usado[i] && (k ? l.cortado ? n.compare(0, l.nome.size(), l.nome) == 0 : parecidos(l.nome, n) : l.nome == n)) return (int)i;
        return -1;
    };
    auto barras = [](const Vida &v) { return (v.vida < 0 ? "" : ",\"hp\":" + std::to_string(v.vida)) + (v.mana < 0 ? "" : ",\"mp\":" + std::to_string(v.mana)); };
    for (auto &m : gente) {
        if (m.nome.empty() || std::count(p.begin(), p.end(), '{') >= 12) continue;
        int x = m.casa[0] - (*eu)[0] + VX, y = m.casa[1] - (*eu)[1] + VY; bool vejo = agora - m.visto < NA_TELA + (m.eu ? 2 : 0);
        bool cabe = vejo && x >= 0 && y >= 0 && x <= 2 * VX && y <= 2 * VY;
        Vida v{agora - m.visto < 2 ? m.vida : -1, -1};       // sem o painel, a barra em cima da cabeca ainda diz a vida
        if (m.eu) { if (minha.vida >= 0) v = minha; } else if (int i = na_lista(m.nome); i >= 0) v = lista[i].v, usado[i] = true;
        p += std::string(p.empty() ? "" : ",") + "{\"v\":\"?\",\"n\":\"" + m.nome.substr(0, 30) + "\",\"h\":" + (vejo ? std::to_string(lados(m.casa, mapa, *o)) : "null")
            + (vejo ? ",\"w\":" + std::to_string(protegido(m.casa, mapa, *o)) : "")
            + (desenha ? ",\"p\":" + (cabe ? std::to_string(y * (2 * VX + 1) + x) : "null") : "") + barras(v) + "}";
    }
    // quem esta na party e fora da tela: so o painel sabe
    for (size_t i = 0; i < lista.size(); i++) if (auto &l = lista[i]; !usado[i] && l.firme && std::count(p.begin(), p.end(), '{') < 12)
        p += std::string(p.empty() ? "" : ",") + "{\"v\":\"?\",\"n\":\"" + l.nome.substr(0, 27) + (l.cortado ? "..." : "") + "\",\"h\":null" + (desenha ? ",\"p\":null" : "") + barras(l.v) + "}";
    return "{\"id\":\"" + id + "\",\"rank\":0,\"at\":" + no_site(o->t) + ",\"side\":" + std::to_string(o->lado) + ",\"seen\":" + no_site(t_leitura)
        + ",\"error\":" + std::to_string(std::min(2900, (int)std::lround(o->incerteza_ms + erro + 40))) + ",\"people\":[" + p + "],\"map\":"
        + (desenha ? "{\"w\":" + std::to_string(2 * VX + 1) + ",\"t\":\"" + t + "\",\"r\":\"" + r + "\"}" : "null") + ",\"others\":null}";
}
