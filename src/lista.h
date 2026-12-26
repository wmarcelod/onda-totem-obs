// A vida e a mana da party. Do painel "Party List" do jogo, onde o nome aparece sem nada por cima, e das barras de quem joga.
#pragma once
#include "avisos.h"

struct Vida { int vida = -1, mana = -1; };           // em %; -1: nao se sabe

class Lista {
public:
    // cortado: o painel termina os nomes compridos em "...", e aqui fica so o comeco
    // firme: lido do mesmo jeito varias vezes, ou ja conhecido
    // A mana so muda muito de uma vez se a leitura seguinte concorda: um numero que passa na frente da barra num quadro so nao
    // aparece no site. A vida muda mesmo de uma vez, e vale na hora.
    struct Firme { int lida = -1, dita = -1; int nova(int mana); };
    struct Membro { std::string nome; bool cortado; Vida v; double t; bool firme; int y; Firme antes; };
    Lista();
    // inteiro: o quadro veio todo; senao so valem as areas pedidas por areas()
    void ver(const Quadro &q, double t, bool inteiro, const std::optional<std::array<int, 2>> &inventario, const Fonte &fonte, const std::set<std::string> &sabidos);
    bool quer_inteiro(double t) const { return t - t_procura > (painel && minhas ? 30 : 10); }
    std::vector<std::array<int, 4>> areas() const;
    std::set<std::string> nomes() const;             // os inteiros, lidos do mesmo jeito varias vezes
    std::vector<Membro> gente;                       // quem esta no painel agora, menos eu
    Vida eu; double t_eu = -1e9; Firme minhas_antes;
    std::string estado() const;
private:
    struct Minhas { int x, y, l, fim; };             // l: largura de cada uma; fim: a ponta direita da mana, se elas sao as grandes
    static std::optional<Minhas> pequena(const Quadro &q, int x, int y);
    void procurar_minhas(const Quadro &q, const std::optional<std::array<int, 2>> &inventario);
    bool ver_minhas(const Quadro &q);
    void ver_painel(const Quadro &q, double t, const Fonte &fonte, const std::set<std::string> &sabidos);
    Avisos::Modelo titulo; std::optional<std::array<int, 2>> painel; int ate = 0;
    std::optional<Minhas> minhas; struct Voto { int n = 0; double desde = -1e9; }; std::map<std::string, Voto> votos;
    double t_procura = -1e9, t_olhou = -1e9, t_painel = -1e9; int lw = 0, lh = 0;
};
