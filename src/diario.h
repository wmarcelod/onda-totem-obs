// O registro para conferir o aviso depois: a cada onda, o que este filtro disse de cada pessoa na tela e se a casa dela acendeu mesmo.
// Vai na hora calma, por outra ligacao, e so para a sala que pede. Se os dois nao batem, vao junto cinco imagens da janela do jogo; e tambem
// uma vez a cada dez ondas que bateram, para conferir se bateram mesmo. Sem imagem nenhuma se a pessoa desmarcou a opcao.
// Quem chama: a thread de leitura do filtro (plugin.cpp) e o teste (testar.cpp), com cada quadro lido. Sai o Registro de cada onda, que
// plugin.cpp poe na fila de envio.
#pragma once
#include "onda.h"

// t: a hora prevista da onda (s) e lado: o dela. errou: o ultimo aviso dado a alguem nao bateu com o que a onda fez.
// tomei: a onda pegou quem joga nesta tela. surpresa: pegou alguem que o ultimo aviso dava como livre
struct Registro {
    double t = 0; int lado = 0; bool errou = false, tomei = false, surpresa = false; std::string dados;                       // dados: o miolo do JSON, sem as horas do site
    struct Foto { double t; int l, a; std::vector<uint8_t> bgr; }; std::vector<Foto> fotos;    // l x a pontos, sem comprimir
    bool em_partes = false;                                                                   // uma sequencia: muitas imagens, em varios envios
    static constexpr int LARGURA = 480, ALTURA = 352;                                         // 32 por casa: o tamanho natural do desenho do jogo
};

// Um pedaco do quadro (canto e tamanho em pontos) reduzido a l x a.
Registro::Foto tirar(const Quadro &q, const Visao::Ret &j, double t, int l, int a);

// Uma porcao de medidas em ms: a do meio, a que so 10% passam e a pior.
struct Tempos {
    std::vector<float> v;
    void por(double x) { if (v.size() < 4000) v.push_back((float)x); }      // ate 4000 medidas entre dois resumos
    std::string resumo();                            // "[meio,90%,pior]" e recomeca
};

class Diario {
public:
    // q: o quadro de onde saiu a leitura r. imagens: guardar as da janela. gasto: ms desta leitura
    void ver(const Quadro &q, double t, const Leitura &r, const Visao &v, const Painel &p, bool imagens, double gasto);
    std::optional<Registro> pronto();                // o da ultima onda, uma vez so
private:
    struct Dito { double falta; std::map<std::string, std::pair<Casa, int>> gente; };        // quanto faltava; a casa e 1 vai tomar, 0 livre
    // um quadro perto da onda. rosa: quanto cada casa esta rosa, que e a cor da onda
    struct Quadrinho { double t; std::map<Casa, float> rosa; std::map<std::string, std::pair<Casa, int>> gente; };      // a casa e a vida
    void fechar(const Mapa &mapa, const Painel &p);  // a onda passou: monta o Registro dela
    // alvo: a onda acompanhada agora. ditos, quadros e fotos: o que foi guardado dela. muros, eu: as magic walls e a minha casa no ultimo dito; meu: o nome de quem joga
    std::optional<Proxima> alvo; std::vector<Dito> ditos; std::deque<Quadrinho> quadros; std::vector<Registro::Foto> fotos; std::map<Casa, Muro> muros; std::optional<Casa> eu; std::string meu;
    std::optional<Registro> feito; Tempos gastos; int certas = 0, caladas = 0;    // feito: o registro a entregar. gastos: os ms de cada leitura desde o registro anterior. certas: ondas que bateram. caladas: as que nao vi na tela
};
