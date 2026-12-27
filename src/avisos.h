// O que acaba no meio da hunt e ninguem percebe: amuleto, anel e o boost de XP. So olha a imagem; o site mostra por escrito a quem pedir.
// Quem chama: a thread de leitura do filtro (plugin.cpp) e o teste (testar.cpp), com cada quadro. Sai faltas(), que vai no campo `lacks`
// da mensagem para o site. Modelo, abrir() e procurar() servem tambem a lista.cpp, para achar o titulo do painel da party.
#pragma once
#include "visao.h"

enum Falta { FALTA_AMULETO = 1, FALTA_ANEL = 2, FALTA_BOOST = 4 };       // somados no campo `lacks`

class Avisos {
public:
    Avisos();
    // inteiro: o quadro veio todo; senao so valem as areas pedidas por areas(). lutando: ha bichos na tela
    void ver(const Quadro &q, double t, bool inteiro, bool lutando);
    int faltas(double t) const;                      // soma de Falta, do momento em que faltou na luta ate voltar
    bool quer_inteiro(double t) const;               // precisa de um quadro inteiro para procurar o inventario e o botao
    std::vector<std::array<int, 4>> areas() const;   // x, y, largura e altura do que precisa vir em todo quadro
    std::string estado() const;                      // uma frase para a janela de opcoes do filtro
    // Uma figura pequena para achar na imagem: l x a pontos, em cinza (cores = 1) ou em BGR (3), sem a media e com norma 1. pontos: uns
    // poucos pontos de cor forte, que dizem depressa onde ela nao pode estar. nota(): o quanto a imagem com o canto em x, y parece a
    // figura; igual da 1.
    struct Modelo { int l, a, cores; std::vector<float> v; struct Ponto { int x, y; float v; }; std::vector<Ponto> pontos; double nota(const Quadro &q, int x, int y) const; };
    static Modelo abrir(const char *hexa, int l, int a, int cores);          // a figura vem escrita em hexadecimal, dois digitos por valor
    static std::vector<std::array<int, 2>> procurar(const Quadro &q, const Modelo &m, double achei);      // os cantos de todos os lugares do quadro com nota de `achei` para cima
    std::optional<std::array<int, 2>> inventario;    // o canto dele, onde esta: e o canto do icone da Store
private:
    // cheia, vazia: desde quando (s) o espaco esta com o item, ou sem ele. falta: e para avisar
    struct Vaga { double cheia = -1e9, vazia = -1e9; bool teve = false, falta = false; };      // teve: quem joga sem o item nao e avisado
    Modelo loja, botao, vazio[2];                    // o icone da Store, o botao azul "XP Boost" e o espaco vazio do amuleto e o do anel
    std::vector<std::array<int, 2>> botoes;          // onde estao; os ja vistos ficam na lista
    // vagas: 0 o amuleto, 1 o anel. Horas (s): a ultima olhada, a ultima procura no quadro inteiro, a ultima vez com o icone no lugar, o
    // ultimo quadro com luta, o comeco desta luta, desde quando o botao aparece e desde quando nao aparece. lw, lh: o tamanho da imagem
    Vaga vagas[2]; double t_olhou = -1e9, t_procura = -1e9, t_inventario = -1e9, t_luta = -1e9, t_entrou = -1e9, t_botao = -1e9, t_sem_botao = -1e9; bool tem_botao = false; int lw = 0, lh = 0;
};
