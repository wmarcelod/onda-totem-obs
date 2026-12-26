// Junta as leituras: a hora da proxima onda, quem ela pega e a mensagem para o site.
#pragma once
#include "lista.h"
#include "visao.h"

struct Proxima { double t; int lado; double incerteza_ms; };

class Painel {
public:
    struct Membro { std::string nome; Casa casa; double visto; bool eu; int vida = -1; };
    void somar(const Leitura &r, const Mapa &mapa);
    void somar(const Lista &l, double t) { lista = l.gente; minha = t - l.t_eu < 3 ? l.eu : Vida{}; }
    std::optional<Proxima> proxima(double agora) const;                             // nada enquanto a onda nao foi vista
    bool muro_deve(const Casa &c, double t) const;                                  // o mais provavel: ela dura de 16 a 24 s
    bool muro_vale(const Casa &c, double t) const;          // da para contar com ela na onda
    bool muro_certo(const Casa &c, double t) const;
    int lados(const Casa &c, const Mapa &mapa, const Proxima &o) const;             // bit 0 norte, 1 leste, 2 sul, 3 oeste
    int protegido(const Casa &c, const Mapa &mapa, const Proxima &o) const;         // os lados que so nao pegam por uma magic wall que estou vendo
    bool perto(const Mapa &mapa) const;                                             // ha totem por aqui
    std::string corpo(double agora, const Mapa &mapa, double diferenca_ms, double erro_ms, const std::string &id) const;

    std::vector<Membro> gente;                       // eu primeiro
    std::map<Casa, Muro> muros;
    std::vector<Lista::Membro> lista; Vida minha;     // a vida e a mana, do painel da party e das minhas barras
    double t_leitura = -1e9; std::optional<Casa> eu;
private:
    struct Vista { double t; int lado, casas; }; std::deque<Vista> vistas;
};

size_t distancia(const std::string &a, const std::string &b);                       // letras trocadas entre dois nomes
bool parecidos(const std::string &a, const std::string &b);
