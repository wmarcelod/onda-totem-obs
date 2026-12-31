// A conta da onda: das ondas vistas na tela tira a hora e o lado da proxima, ve quem ela pega (com as paredes e as magic walls no caminho)
// e monta a mensagem para o site. Quem chama: plugin.cpp (a leitura soma, o envio pede o corpo), diario.cpp e testar.cpp.
// Entram as leituras de visao.cpp e de lista.cpp; sai o JSON de Painel::corpo().
#include "onda.h"
#include <algorithm>
#include <cmath>

static const double PERIODO = 6, VOLTA = 24;         // segundos: de uma onda a seguinte, que sai do lado seguinte no sentido do relogio; e ate o mesmo lado voltar
// MURO a MURO_MAX: de quanto a quanto dura uma magic wall. VISTO_CERTO: so se conta com a que foi vista ha menos que isto, porque em mundo
// Optional PvP ela cai quando alguem pisa. VISTO_DEVE: a que ja estava de pe quando apareceu na tela deve durar isto depois de vista.
static const double MURO = 16, MURO_MAX = 24, FOLGA = 1.2, VISTO_CERTO = 3, VISTO_DEVE = 8;    // segundos: quanto dura uma magic wall e quanto vale te-la visto. FOLGA: a onda chega ate .45 s depois da conta, e quem anda nota a parede ate .7 s depois
static const double TROCA = 2.8;                     // segundos: por quanto tempo a marca da troca vai na mensagem; a troca vem de 2,1 a 2,5 s depois dela
static const double NA_TELA = .6, LEMBRA = 120;      // segundos: sem ver a pessoa por isto, a casa dela nao vale mais; e ela sai da lista
static const int VX = 8, VY = 6;                     // o desenho: 17 x 13 casas em volta de mim, uma a mais de cada lado que a janela do jogo (15 x 11)

// a diferenca entre duas horas sem as voltas inteiras: de -12 a +12 s
static double em_volta(double v) { return v - VOLTA * std::floor(v / VOLTA + .5); }

// Uma leitura nova. Cada pessoa lida fica no lugar da que tem o mesmo nome, ou um parecido; eu fico sempre no comeco da lista.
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
    if (r.achado != achado) achado = r.achado, por_ondas = false, soltas.clear();
    certo = r.certo;
    if (r.onda) { soltas.push_back({r.onda->t, r.onda->lado, r.onda->casas}); if (soltas.size() > 7) soltas.pop_front(); }
    if (r.onda && !confirmado()) conferir_soltas();
    if (confirmado()) for (; !soltas.empty(); soltas.pop_front()) { vistas.push_back(soltas.front()); if (vistas.size() > 7) vistas.pop_front(); }      // ficam as 7 ultimas ondas vistas
}

// Quantas ondas de v concordam entre si, no maior grupo, e uma delas. Cada onda vista diz quando a do norte sai; concordam as que dao a mesma
// hora do norte, a menos de .35 s, descontadas as voltas de 24 s. No empate, a mais recente.
std::pair<int, const Painel::Vista *> Painel::de_acordo(const std::deque<Vista> &v) {
    int melhor = 0; const Vista *base = nullptr;
    for (auto &a : v) {
        int n = 0; for (auto &b : v) n += std::abs(em_volta((a.t - a.lado * PERIODO) - (b.t - b.lado * PERIODO))) < .35;
        if (n >= melhor) melhor = n, base = &a;
    }
    return {melhor, base};
}

// O lugar veio so do minimapa e o chao nao o confirmou: pode ser uma sala parecida, e as luzes de um boss as vezes passam por onda. Confirmam o
// lugar duas ondas na hora ja conhecida ou, sem essa hora, tres que concordem entre si. As que nao concordam sao esquecidas.
void Painel::conferir_soltas() {
    auto [sei, hora] = de_acordo(vistas); if (sei < 2) hora = nullptr;
    const auto [n, solta] = de_acordo(soltas); const Vista base = hora ? *hora : *solta;
    std::deque<Vista> boas; for (auto &b : soltas) if (std::abs(em_volta((base.t - base.lado * PERIODO) - (b.t - b.lado * PERIODO))) < .35) boas.push_back(b);
    if (boas.size() >= (hora ? 2u : 3u)) por_ondas = true, soltas = std::move(boas);
}

// A hora e o lado da proxima onda depois de `agora`, e quanto essa hora pode errar, em ms. Nada sem duas ondas vistas que concordem.
std::optional<Proxima> Painel::proxima(double agora) const {
    if (!confirmado()) return std::nullopt;                               // sala parecida com esta: a hora continua certa, o lugar nao
    const auto [melhor, base] = de_acordo(vistas);                        // vale a hora em que mais ondas recentes concordam
    if (melhor < 2) return std::nullopt;                                  // uma sozinha pode ser um clarao da luta
    std::vector<double> d; double norte = base->t - base->lado * PERIODO, ultima = 0;
    for (auto &b : vistas) if (double v = em_volta((b.t - b.lado * PERIODO) - norte); std::abs(v) < .35) d.push_back(v), ultima = b.t;
    std::sort(d.begin(), d.end()); norte += d[d.size() / 2];              // a do meio das que concordam
    // k: quantas ondas depois da do norte; o lado e o resto de k por 4. A incerteza: metade da distancia entre a mais adiantada e a mais
    // atrasada das que concordam, no minimo 30 ms, e mais .02 ms a cada segundo desde a ultima onda vista.
    double k = std::ceil((agora - norte) / PERIODO);
    double espalha = d.size() > 1 ? (d.back() - d.front()) / 2 * 1000 : 60;
    return Proxima{norte + k * PERIODO, (int)(((long long)k % 4 + 4) % 4), std::max(30., espalha) + .02 * (agora - ultima)};
}

// O mais provavel e que a magic wall da casa c esteja de pe na hora t. Com a hora em que nasceu: ate o meio entre o minimo (MURO, ou a
// idade com que ja foi vista) e MURO_MAX. Sem essa hora: ate VISTO_DEVE depois da ultima vez em que foi vista.
bool Painel::muro_deve(const Casa &c, double t) const {
    auto m = muros.find(c); if (m == muros.end()) return false;
    double n = m->second.nasceu, v = m->second.visto;
    return t < (n < 0 ? v + VISTO_DEVE : n + (std::max(MURO, v - n) + MURO_MAX) / 2);
}
// De pe com certeza na hora t: vista ha menos de VISTO_CERTO e ainda dentro do minimo que ela dura, menos a FOLGA. Sem a hora em que
// nasceu, so ate VISTO_CERTO depois de vista.
bool Painel::muro_certo(const Casa &c, double t) const {
    auto m = muros.find(c); if (m == muros.end()) return false;
    double n = m->second.nasceu, v = m->second.visto; return t < (n < 0 ? v + VISTO_CERTO : n + MURO - FOLGA) && t_leitura - v < VISTO_CERTO;
}

// Se da para contar com ela na onda: na duvida a pessoa e avisada. Ela so conta enquanto continua a ser vista: em mundo Optional PvP cai se
// alguem pisa nela (26/12: vista nos ultimos 2 s, segurou 67 de 73; fora da tela ha mais tempo, 11 de 19).
// Com a hora em que nasceu, vale ate MURO - FOLGA depois dela. Sem essa hora, ate PERIODO + .5 s depois de vista.
bool Painel::muro_vale(const Casa &c, double t) const {
    auto m = muros.find(c); if (m == muros.end()) return false;
    double n = m->second.nasceu, v = m->second.visto;
    return t_leitura - v < VISTO_CERTO && t < (n < 0 ? v + PERIODO + .5 : n + MURO - FOLGA);
}

// As quatro proximas ondas, uma de cada lado: para cada uma, as magic walls que valem na hora dela, e se o cone pega a casa c.
int Painel::lados(const Casa &c, const Mapa &mapa, const Proxima &o) const {
    int r = 0;
    for (int k = 0; k < 4; k++) {
        std::set<Casa> de_pe; for (auto &[p, m] : muros) if (muro_vale(p, o.t + k * PERIODO)) de_pe.insert(p);
        int l = (o.lado + k) % 4; if (mapa.pega(c, l, de_pe)) r |= 1 << l;
    }
    return r;
}

// Os lados em que a onda pegaria a casa c sem magic wall nenhuma, e nao pega com as que estao de pe com certeza.
int Painel::protegido(const Casa &c, const Mapa &mapa, const Proxima &o) const {
    int r = 0; if (muros.empty()) return 0;
    for (int k = 0; k < 4; k++) {
        std::set<Casa> de_pe; for (auto &[p, m] : muros) if (muro_certo(p, o.t + k * PERIODO)) de_pe.insert(p);
        int l = (o.lado + k) % 4; if (!de_pe.empty() && mapa.pega(c, l, {}) && !mapa.pega(c, l, de_pe)) r |= 1 << l;
    }
    return r;
}

// Ha um totem a ate 40 casas daqui, no meu andar ou a um andar de distancia. No andar sem totem a mensagem sai sem o desenho (ver corpo).
bool Painel::perto(const Mapa &mapa) const {
    return eu && std::any_of(mapa.totens.begin(), mapa.totens.end(), [&](const Casa &t) {
        return std::abs(t[2] - (*eu)[2]) <= 1 && std::abs(t[0] - (*eu)[0]) <= 40 && std::abs(t[1] - (*eu)[1]) <= 40; });
}

// A mensagem para o site. As horas saem no relogio do site, em ms: a nossa, em s, mais `dif`. As casas vao contadas do canto do desenho,
// de 17 x 13 em volta de mim: nenhuma coordenada do jogo sai daqui.
std::string Painel::corpo(double agora, const Mapa &mapa, double dif, double erro, const std::string &id) const {
    auto o = proxima(agora); if (!o || !eu) return "";
    // t: uma letra por casa do desenho, linha a linha (T totem, M magic wall, m magic wall que pode acabar antes da onda, # parede, . livre).
    // r: os lados que alcancam cada casa, um digito em hexa. p: as pessoas.
    auto no_site = [&](double t) { return std::to_string((long long)std::llround(t * 1000 + dif)); };
    std::string t, r, p; const bool desenha = mapa.tem_totem((*eu)[2]);          // sem totem no andar nao ha onda, nem desenho
    if (desenha) for (int y = -VY; y <= VY; y++) for (int x = -VX; x <= VX; x++) {
        Casa c{(*eu)[0] + x, (*eu)[1] + y, (*eu)[2]};
        bool totem = std::find(mapa.totens.begin(), mapa.totens.end(), c) != mapa.totens.end();
        t += totem ? 'T' : muro_certo(c, o->t) ? 'M' : muro_deve(c, agora) ? 'm' : mapa.segura(c) ? '#' : '.';
        r += "0123456789abcdef"[lados(c, mapa, *o)];
    }
    // a linha do painel da party que e desta pessoa: primeiro o nome igual, depois um parecido (no nome cortado, o comeco). Cada linha serve uma vez
    std::vector<bool> usado(lista.size());
    auto na_lista = [&](const std::string &n) {
        for (int k = 0; k < 2; k++) for (size_t i = 0; i < lista.size(); i++) if (auto &l = lista[i]; !usado[i] && (k ? l.cortado ? n.compare(0, l.nome.size(), l.nome) == 0 : parecidos(l.nome, n) : l.nome == n)) return (int)i;
        return -1;
    };
    auto barras = [](const Vida &v) { return (v.vida < 0 ? "" : ",\"hp\":" + std::to_string(v.vida)) + (v.mana < 0 ? "" : ",\"mp\":" + std::to_string(v.mana)); };
    for (auto &m : gente) {
        if (m.nome.empty() || std::count(p.begin(), p.end(), '{') >= 12) continue;      // ate 12 pessoas na mensagem
        // vejo: a pessoa foi lida ha menos de NA_TELA (eu, mais 2 s). cabe: a casa dela esta dentro do desenho
        int x = m.casa[0] - (*eu)[0] + VX, y = m.casa[1] - (*eu)[1] + VY; bool vejo = agora - m.visto < NA_TELA + (m.eu ? 2 : 0);
        bool cabe = vejo && x >= 0 && y >= 0 && x <= 2 * VX && y <= 2 * VY;
        Vida v{agora - m.visto < 2 ? m.vida : -1, -1};       // sem o painel, a barra em cima da cabeca ainda diz a vida
        if (m.eu) { if (minha.vida >= 0) v = minha; } else if (int i = na_lista(m.nome); i >= 0) v = lista[i].v, usado[i] = true;
        // s: a hora em que o jogo marcou a pessoa para a troca, por TROCA segundos; c: quantas criaturas havia na tela
        std::string marca; if (auto k = std::find_if(trocas.begin(), trocas.end(), [&](auto &k) { return parecidos(k.first, m.nome); }); k != trocas.end() && agora - k->second.t < TROCA) marca = ",\"s\":" + no_site(k->second.t) + ",\"c\":" + std::to_string(std::clamp(k->second.bichos, 0, 99));
        // v: a vocacao, que este filtro nao le. n: o nome, ate 30 letras. h: os lados que pegam a pessoa, ou null se nao a vejo.
        // w: os lados em que so uma magic wall a protege. p: a casa dela no desenho, contada linha a linha, ou null se nao cabe
        p += std::string(p.empty() ? "" : ",") + "{\"v\":\"?\",\"n\":\"" + m.nome.substr(0, 30) + "\",\"h\":" + (vejo ? std::to_string(lados(m.casa, mapa, *o)) : "null")
            + (vejo ? ",\"w\":" + std::to_string(protegido(m.casa, mapa, *o)) : "")
            + (desenha ? ",\"p\":" + (cabe ? std::to_string(y * (2 * VX + 1) + x) : "null") : "") + barras(v) + marca + "}";
    }
    // quem esta na party e fora da tela: so o painel sabe
    for (size_t i = 0; i < lista.size(); i++) if (auto &l = lista[i]; !usado[i] && l.firme && std::count(p.begin(), p.end(), '{') < 12)
        p += std::string(p.empty() ? "" : ",") + "{\"v\":\"?\",\"n\":\"" + l.nome.substr(0, 27) + (l.cortado ? "..." : "") + "\",\"h\":null" + (desenha ? ",\"p\":null" : "") + barras(l.v) + "}";
    // at: a hora da onda; seen: a da leitura; error: a incerteza da onda, mais a do relogio, mais 40 ms, no maximo 2900
    return "{\"id\":\"" + id + "\",\"rank\":0,\"at\":" + no_site(o->t) + ",\"side\":" + std::to_string(o->lado) + ",\"seen\":" + no_site(t_leitura)
        + ",\"error\":" + std::to_string(std::min(2900, (int)std::lround(o->incerteza_ms + erro + 40))) + ",\"people\":[" + p + "],\"map\":"
        + (desenha ? "{\"w\":" + std::to_string(2 * VX + 1) + ",\"t\":\"" + t + "\",\"r\":\"" + r + "\"}" : "null") + ",\"others\":null}";
}
