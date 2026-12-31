// O Gran Sio (exura gran sio, Nature's Embrace) de quem joga: quando foi usado e quando volta. Le a barra de recarga do jogo, que fica
// embaixo da janela: 10 icones fixos, um por grupo de magias, um separador e depois um icone por magia em recarga, na ordem que o jogo
// quiser. So olha a imagem.
// Quem chama: a thread de leitura do filtro (plugin.cpp) e o teste (testar_recarga.cpp), com cada quadro. Sai volta(), que vai no campo
// `embrace` da mensagem para o site.
#pragma once
#include "avisos.h"

class Recarga {
public:
    Recarga();
    // inteiro: o quadro veio todo; senao so vale a area pedida por areas(). abaixo: a linha da imagem onde acaba a janela do jogo;
    // a barra e procurada dali para baixo. Vazio: a janela ainda nao foi achada, e nada e procurado
    void ver(const Quadro &q, double t, bool inteiro, std::optional<int> abaixo);
    // Precisa de um quadro inteiro para procurar a barra: a cada 10 s e, depois de 6 vezes sem achar, a cada minuto
    bool quer_inteiro(double t) const { return !barra && t - t_procura > (tentativas < 6 ? 10 : 60); }
    std::vector<std::array<int, 4>> areas() const;   // x, y, largura e altura do que precisa vir em todo quadro
    // A hora em que o Gran Sio volta, ou em que voltou. Vazio: ele ainda nao foi visto em recarga, ou a barra sumiu ha tempo demais
    std::optional<double> volta(double t) const;
    std::string estado(double t) const;              // uma frase para a janela de opcoes do filtro
    std::string relato;                              // o que mudou, uma linha por vez, para o registro; quem le esvazia
private:
    // O que ha na barra. barra: ela esta no lugar. gran: o icone do Gran Sio esta nela; largura: a da linha branca embaixo dele, em px
    struct Olhada { bool barra = false, gran = false; int largura = 0; };
    double nota_da_barra(const Quadro &q, int x, int y) const;      // a media das notas dos 10 icones fixos, com o primeiro em x, y
    void procurar(const Quadro &q, int abaixo);
    Olhada olhar(const Quadro &q) const;
    std::vector<Avisos::Modelo> grupos; Avisos::Modelo sio, gran;
    std::optional<std::array<int, 2>> barra;         // o canto do primeiro icone
    // Horas (s): a ultima procura, a ultima olhada, a ultima vez com a barra no lugar, a ultima com ela sem o icone, desde quando o icone aparece e desde quando falta
    // (-1: nao), e a hora em que volta (-1: nunca visto). tentativas: procuras seguidas sem achar. seguidas: olhadas iguais em seguida; fora: em seguida com a linha branca fora do
    // esperado. lw, lh: o tamanho da imagem
    double t_procura = -1e9, t_olhou = -1e9, t_barra = -1e9, t_sem = -1e9, t_veio = -1, t_saiu = -1, fim = -1; bool usado = false; int tentativas = 0, seguidas = 0, fora = 0, lw = 0, lh = 0;
};
