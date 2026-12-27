// A trilha: tudo o que o filtro leu num minuto, para refazer a cena depois. So anota o que mudou desde o quadro anterior, e a cada
// minuto comeca de novo com a cena inteira, para um minuto que se perca nao estragar os outros.
// Quem chama: a thread de leitura (plugin.cpp), com cada quadro lido, so para a sala que pede o registro.
#pragma once
#include <cmath>
#include <cstdio>
#include "onda.h"

class Trilha {
public:
    void recomecar() { eu.reset(); gente.clear(); muros.clear(); onda.reset(); minha = {-9, -9}; bichos = -9; }
    // Os acontecimentos deste quadro, separados por virgula, ou "" se nada mudou. Casas em x, y do mapa do jogo:
    //   ["me",x,y,andar,0 pelo chao ou 1 pelo minimapa]  ["p",nome,x,y,vida]  ["gone",nome]  ["w",x,y,segundos de pe ou -1]  ["x",x,y] a magic wall saiu
    //   ["o",lado,casas] onda vista  ["n",ms ate a proxima onda,lado,erro em ms]  ["v",vida,mana] as minhas  ["b",bichos na tela]
    std::string ver(double t, const Leitura &r, const Visao &v, const Painel &p) {
        saida.clear(); if (!r.eu) return saida;
        if (!eu || *eu != *r.eu) eu = r.eu, por("[\"me\",%d,%d,%d,%d]", (*eu)[0], (*eu)[1], (*eu)[2], (int)!v.no_chao);
        for (auto &g : r.gente) if (!g.nome.empty()) {
            const int vida = g.eu && p.minha.vida >= 0 ? p.minha.vida : g.vida; auto i = gente.find(g.nome);
            if (i == gente.end() || i->second.casa != g.casa || std::abs(i->second.vida - vida) >= 5) por("[\"p\",\"%.30s\",%d,%d,%d]", g.nome.c_str(), g.casa[0], g.casa[1], vida), gente[g.nome] = {g.casa, vida, t};
            else i->second.t = t;
        }
        for (auto i = gente.begin(); i != gente.end();) if (t - i->second.t > 1) por("[\"gone\",\"%.30s\"]", i->first.c_str()), i = gente.erase(i); else ++i;
        for (auto &[c, m] : p.muros) if (muros.insert(c).second) por("[\"w\",%d,%d,%.1f]", c[0], c[1], m.nasceu < 0 ? -1. : t - m.nasceu);
        for (auto i = muros.begin(); i != muros.end();) if (!p.muros.count(*i)) por("[\"x\",%d,%d]", (*i)[0], (*i)[1]), i = muros.erase(i); else ++i;
        if (r.onda) por("[\"o\",%d,%d]", r.onda->lado, r.onda->casas);
        // a volta dos quatro lados tem 24 s: so conta como mudanca se a hora da onda andou mais de 40 ms dentro dela
        if (auto o = p.proxima(t)) if (double q = o->t - o->lado * 6; !onda || std::abs(std::remainder(q - *onda, 24)) > .04) onda = q, por("[\"n\",%d,%d,%d]", (int)std::lround((o->t - t) * 1000), o->lado, (int)std::min(o->incerteza_ms, 9999.));
        if (std::abs(p.minha.vida - minha.vida) >= 8 || std::abs(p.minha.mana - minha.mana) >= 8) minha = {p.minha.vida, p.minha.mana}, por("[\"v\",%d,%d]", minha.vida, minha.mana);
        if (std::abs(r.bichos - bichos) >= 3) bichos = r.bichos, por("[\"b\",%d]", bichos);
        return saida;
    }
private:
    template <class... A> void por(const char *f, A... a) { char b[120]; if (snprintf(b, sizeof b, f, a...) < (int)sizeof b) saida += (saida.empty() ? "" : ",") + std::string(b); }
    struct Alguem { Casa casa; int vida; double t; };          // t: a ultima vez que apareceu
    std::string saida; std::optional<Casa> eu; std::map<std::string, Alguem> gente; std::set<Casa> muros; std::optional<double> onda;
    struct { int vida, mana; } minha{-9, -9}; int bichos = -9;
};
