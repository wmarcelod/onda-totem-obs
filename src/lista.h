// A vida e a mana da party. Do painel "Party List" do jogo, onde o nome aparece sem nada por cima, e das barras de quem joga.
// Quem chama: a thread de leitura do filtro (plugin.cpp) e o teste (testar.cpp), com cada quadro. Entra o quadro e o canto do inventario
// achado por avisos.cpp; saem `gente` (quem esta no painel) e `eu`, que onda.cpp poe na mensagem para o site.
#pragma once
#include "avisos.h"

struct Vida { int vida = -1, mana = -1; };           // em %; -1: nao se sabe

class Lista {
public:
    // cortado: o painel termina os nomes compridos em "...", e aqui fica so o comeco
    // firme: lido do mesmo jeito varias vezes, ou ja conhecido
    // A mana so muda muito de uma vez se a leitura seguinte concorda: um numero que passa na frente da barra num quadro so nao
    // aparece no site. A vida muda mesmo de uma vez, e vale na hora.
    struct Firme { int lida = -1, dita = -1; int nova(int mana); };       // lida: a mana da ultima leitura; dita: a que vale. nova() recebe a lida agora e devolve a que vale
    struct Membro { std::string nome; bool cortado; Vida v; double t; bool firme; int y; Firme antes; };      // t: a hora da ultima leitura; y: a linha do nome na imagem
    Lista();
    // inteiro: o quadro veio todo; senao so valem as areas pedidas por areas()
    // inventario: o canto achado por avisos.cpp, para conferir as barras pequenas; fonte: as letras do jogo; sabidos: os nomes que ja se conhecem
    void ver(const Quadro &q, double t, bool inteiro, const std::optional<std::array<int, 2>> &inventario, const Fonte &fonte, const std::set<std::string> &sabidos);
    // precisa de um quadro inteiro para procurar: a cada 10 s enquanto falta o painel ou as minhas barras; com os dois achados, a cada 30 s
    bool quer_inteiro(double t) const { return t - t_procura > (painel && minhas ? 30 : 10); }
    std::vector<std::array<int, 4>> areas() const;   // x, y, largura e altura do que precisa vir em todo quadro
    std::set<std::string> nomes() const;             // os inteiros, lidos do mesmo jeito varias vezes
    std::vector<Membro> gente;                       // quem esta no painel agora, menos eu
    Vida eu; double t_eu = -1e9; Firme minhas_antes; // das minhas barras; t_eu: a hora da ultima leitura delas
    std::string estado() const;                      // uma frase para a janela de opcoes do filtro
private:
    struct Minhas { int x, y, l, fim; };             // l: largura de cada uma; fim: a ponta direita da mana, se elas sao as grandes
    static std::optional<Minhas> pequena(const Quadro &q, int x, int y);
    void procurar_minhas(const Quadro &q, const std::optional<std::array<int, 2>> &inventario);
    bool ver_minhas(const Quadro &q);
    void ver_painel(const Quadro &q, double t, const Fonte &fonte, const std::set<std::string> &sabidos);
    // titulo: a figura do titulo do painel, para acha-lo; painel: o canto dele na imagem; ate: a linha da imagem ate onde o painel e lido
    Avisos::Modelo titulo; std::optional<std::array<int, 2>> painel; int ate = 0;
    // votos: quantas vezes cada nome soletrado ja foi lido, e desde quando
    std::optional<Minhas> minhas; struct Voto { int n = 0; double desde = -1e9; }; std::map<std::string, Voto> votos;
    // horas (s): a ultima procura no quadro inteiro, a ultima olhada e a ultima vez em que o titulo estava no lugar. lw, lh: o tamanho da imagem
    double t_procura = -1e9, t_olhou = -1e9, t_painel = -1e9; int lw = 0, lh = 0;
};
