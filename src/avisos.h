// O que acaba no meio da hunt e ninguem percebe: amuleto, anel e o boost de XP. So olha a imagem; o site mostra por escrito a quem pedir.
#pragma once
#include "visao.h"

enum Falta { FALTA_AMULETO = 1, FALTA_ANEL = 2, FALTA_BOOST = 4 };

class Avisos {
public:
    Avisos();
    // inteiro: o quadro veio todo; senao so valem as areas pedidas por areas(). lutando: ha bichos na tela
    void ver(const Quadro &q, double t, bool inteiro, bool lutando);
    int faltas(double t) const;                      // soma de Falta, do momento em que faltou na luta ate voltar
    bool quer_inteiro(double t) const;               // precisa de um quadro inteiro para procurar o inventario e o botao
    std::vector<std::array<int, 4>> areas() const;   // x, y, largura e altura do que precisa vir em todo quadro
    std::string estado() const;
    struct Modelo { int l, a, cores; std::vector<float> v; struct Ponto { int x, y; float v; }; std::vector<Ponto> pontos; double nota(const Quadro &q, int x, int y) const; };
    static Modelo abrir(const char *hexa, int l, int a, int cores);
    static std::vector<std::array<int, 2>> procurar(const Quadro &q, const Modelo &m, double achei);
    std::optional<std::array<int, 2>> inventario;    // o canto dele, onde esta
private:
    struct Vaga { double cheia = -1e9, vazia = -1e9; bool teve = false, falta = false; };      // teve: quem joga sem o item nao e avisado
    Modelo loja, botao, vazio[2];
    std::vector<std::array<int, 2>> botoes;          // onde estao; os ja vistos ficam na lista
    Vaga vagas[2]; double t_olhou = -1e9, t_procura = -1e9, t_inventario = -1e9, t_luta = -1e9, t_entrou = -1e9, t_botao = -1e9, t_sem_botao = -1e9; bool tem_botao = false; int lw = 0, lh = 0;
};
