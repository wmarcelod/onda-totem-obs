// O que acaba no meio da hunt e ninguem percebe: amuleto, anel e o boost de XP. So olha a imagem; nada disto sai do computador.
#pragma once
#include "visao.h"

enum Aviso { SEM_O_AMULETO, SEM_O_ANEL, SEM_O_BOOST, AVISOS };

class Avisos {
public:
    Avisos();
    // inteiro: o quadro veio todo; senao so valem as areas pedidas por areas(). lutando: ha bichos na tela
    std::vector<Aviso> ver(const Quadro &q, double t, bool inteiro, bool lutando);
    bool quer_inteiro(double t) const;               // precisa de um quadro inteiro para procurar o inventario e o botao
    std::vector<std::array<int, 4>> areas() const;   // x, y, largura e altura do que precisa vir em todo quadro
    std::string estado() const;
private:
    struct Modelo { int l, a, cores; std::vector<float> v; struct Ponto { int x, y; float v; }; std::vector<Ponto> pontos; double nota(const Quadro &q, int x, int y) const; };
    struct Vaga { double cheia = -1e9, vazia = -1e9, disse = -1e9; bool teve = false, falta = false; int vezes = 0; };
    static Modelo abrir(const char *hexa, int l, int a, int cores);
    std::vector<std::array<int, 2>> procurar(const Quadro &q, const Modelo &m) const;
    Modelo loja, botao, vazio[2];
    std::optional<std::array<int, 2>> inventario; std::vector<std::array<int, 2>> botoes;     // onde estao; os botoes ja vistos ficam na lista
    Vaga vagas[2]; double t_olhou = -1e9, t_procura = -1e9, t_inventario = -1e9, t_luta = -1e9, t_entrou = -1e9, t_botao = -1e9, t_sem_botao = -1e9, disse_boost = -1e9; bool tem_botao = false; int lw = 0, lh = 0;
};
