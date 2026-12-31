// Junta as leituras: a hora da proxima onda, quem ela pega e a mensagem para o site.
// Quem chama: a thread de leitura do filtro (plugin.cpp) e o teste (testar.cpp), a cada quadro lido. Entram a Leitura (visao.cpp) e a
// Lista (lista.cpp); saem a Proxima onda e o JSON de corpo(). As horas sao em segundos, no relogio de quem le.
#pragma once
#include "lista.h"
#include "visao.h"

struct Proxima { double t; int lado; double incerteza_ms; };       // a hora da proxima onda (s), o lado (0 norte, 1 leste, 2 sul, 3 oeste) e quanto a hora pode errar

class Painel {
public:
    // visto: a hora da ultima leitura em que a pessoa apareceu. vida: em %, da barra em cima da cabeca; -1: nao se sabe
    struct Membro { std::string nome; Casa casa; double visto; bool eu; int vida = -1; };
    void somar(const Leitura &r, const Mapa &mapa);                                 // uma leitura nova: a gente, as magic walls e a onda, se apareceu
    // a vida e a mana do painel da party; as minhas barras so valem se foram lidas nos ultimos 3 s
    void somar(const Lista &l, double t) { lista = l.gente; minha = t - l.t_eu < 3 ? l.eu : Vida{}; }
    std::optional<Proxima> proxima(double agora) const;                             // nada enquanto duas ondas vistas nao concordam, nem com o lugar em duvida
    bool confirmado() const { return certo || por_ondas; }                          // o lugar e mesmo este: o chao ou as ondas vistas nele dizem
    // Tres perguntas sobre a magic wall da casa c na hora t. deve: o mais provavel e que esteja de pe (a letra `m` do desenho). vale: conta
    // para dizer quem a onda pega. certo: esta de pe com certeza (a letra `M`, e os lados em que so ela protege).
    bool muro_deve(const Casa &c, double t) const;                                  // o mais provavel: ela dura de 16 a 24 s
    bool muro_vale(const Casa &c, double t) const;          // da para contar com ela na onda
    bool muro_certo(const Casa &c, double t) const;
    int lados(const Casa &c, const Mapa &mapa, const Proxima &o) const;             // os lados cuja onda pega a casa c: bit 0 norte, 1 leste, 2 sul, 3 oeste
    int protegido(const Casa &c, const Mapa &mapa, const Proxima &o) const;         // os lados que so nao pegam por uma magic wall que estou vendo
    bool perto(const Mapa &mapa) const;                                             // ha totem por aqui
    // A mensagem para o site (JSON), ou "" sem a hora da onda. diferenca_ms: quanto o relogio do site esta a frente do nosso; erro_ms: quanto
    // essa diferenca pode errar; id: o de quem envia.
    std::string corpo(double agora, const Mapa &mapa, double diferenca_ms, double erro_ms, const std::string &id) const;

    std::vector<Membro> gente;                       // eu primeiro
    std::map<Casa, Muro> muros;                      // as magic walls de pe na ultima leitura
    std::vector<Lista::Membro> lista; Vida minha;     // a vida e a mana, do painel da party e das minhas barras
    // A troca (swap) de lugar com uma criatura, marcada em cada um: a hora do efeito e quantas criaturas havia na tela. Quem chama a poe, de troca.h
    struct Marcada { double t; int bichos; }; std::map<std::string, Marcada> trocas;
    double t_leitura = -1e9; std::optional<Casa> eu; // a hora da ultima leitura que disse onde estou, e a minha casa nela
private:
    struct Vista { double t; int lado, casas; }; std::deque<Vista> vistas;          // as ultimas ondas vistas na tela: a hora, o lado e quantas casas acenderam
    // O lugar em duvida (Leitura::certo). soltas: as ondas vistas nele, que ainda nao contam para a hora; por_ondas: elas confirmaram o lugar;
    // achado: o Leitura::achado a que as duas se referem
    std::deque<Vista> soltas; bool certo = false, por_ondas = false; int achado = 0;
    static std::pair<int, const Vista *> de_acordo(const std::deque<Vista> &v);     // quantas ondas de v concordam entre si, e uma delas
    void conferir_soltas();                                                         // ve se as ondas soltas ja confirmam o lugar
};

size_t distancia(const std::string &a, const std::string &b);                       // letras trocadas entre dois nomes
bool parecidos(const std::string &a, const std::string &b);                         // duas leituras do mesmo nome. As duas funcoes estao em visao.cpp
