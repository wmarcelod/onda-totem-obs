// O aviso de troca (swap): uma criatura marca alguem com um efeito azul na casa da pessoa e, 2,1 a 2,5 s depois, os dois trocam de lugar.
// Aqui se acha o efeito na janela do jogo. So olha a imagem.
// Quem chama: a thread de leitura do filtro (plugin.cpp) e o teste (testar_troca.cpp), com cada quadro em que o lugar foi lido. Sai
// `marcas`, que vai nos campos `s` e `c` de cada pessoa da mensagem para o site.
#pragma once
#include "visao.h"

class Troca {
public:
    static constexpr int P = 32, L = 15 * P, A = 11 * P;             // a janela reduzida: 15 x 11 casas de 32 pontos
    static constexpr double FASE = .05; static constexpr int FASES = 10;      // o efeito: 10 desenhos de 50 ms
    Troca();
    struct Alguem { std::string nome; Casa casa; double visto; };             // alguem da party, onde foi lido pela ultima vez e quando
    // Um quadro novo. janela: a do jogo, em px da imagem; eu: a casa do meio da tela; fx, fy: quanto a tela ainda deve ao passo, em casas.
    // gente: a party (Painel::gente, ja com este quadro). bichos: quantas criaturas ha na tela
    void ver(const Quadro &q, double t, const Visao::Ret &janela, const Casa &eu, double fx, double fy, const std::vector<Alguem> &gente, int bichos);
    // Quantos px em volta da janela precisam vir na imagem: so enquanto ela e medida
    int sobra() const;
    // Quanto a casa c mostra o efeito nascido perto de `t0` (ate MEIA para cada lado): a melhor hora e a nota nela, que e a opacidade dele nos pontos
    // que cada quadro devia mostrar, menos a dos outros pontos do desenho. 1: o efeito inteiro; perto de 0: nada. -1: nao da para dizer.
    // antes, depois: a nota se ele tivesse nascido um desenho antes e um depois. fases: em quantos quadros ele aparece
    struct Nota { float v = -1, antes = 0, depois = 0; double t0 = 0; int fases = 0; bool firme() const; };       // firme: e o efeito mesmo
    Nota nota(const Casa &c, double t0) const;
    struct Marca { double t; float nota; int bichos; };                       // t: a hora em que o efeito nasceu; bichos: quantas criaturas havia na tela
    std::map<std::string, Marca> marcas;             // por pessoa, a ultima
    std::string relato;                              // o que achou, uma linha por vez, para o registro; quem le esvazia
    std::optional<Visao::Ret> exata;                 // a janela do jogo acertada na grade dos pontos dele; vazia enquanto nao foi medida
private:
    // A janela que a Visao acha pode errar uns px, e as linhas do efeito tem a grossura de um ponto do jogo. Aqui ela e acertada, com 12 quadros
    // tirados a cada 0,4 s: a borda e onde a imagem passa a mudar, e a grade e onde uma coluna difere da anterior
    void acertar(const Quadro &q, double t, const Visao::Ret &j);
    // Medidas ao longo de um eixo, da imagem inteira: muda, quanto cada coluna (ou linha) mudou no tempo; difere, quanto ela difere da anterior no espaco
    struct Eixo { std::vector<float> muda, difere; }; Eixo ex, ey; std::vector<uint8_t> cinza; std::optional<Visao::Ret> base; int medidas = 0; bool medida = false; double t_medida = -1e9;
    struct Foto { double t; Casa eu; double fx, fy; std::vector<uint8_t> bgr; }; std::deque<Foto> fotos;      // os ultimos quadros, reduzidos
    // Os pontos que o efeito pinta em algum desenho, contados do canto da casa: media, a cor media deles. E, por desenho, quais e de que cor
    struct Ponto { int x, y; float media[3] = {}; }; std::vector<Ponto> pontos; struct Pinta { int qual; float cor[3]; }; std::vector<Pinta> desenhos[FASES];
    struct Meio { int onde = 0, fases = 0; float cor[3][3] = {}, media[3] = {}; }; std::vector<Meio> meio;      // os da peneira: onde, na memoria, a partir do canto da casa
    std::map<std::string, std::deque<std::pair<double, Casa>>> onde;          // por onde cada pessoa andou no ultimo segundo e meio; de quem sumiu, o ultimo lugar
    struct Achada { double t; Casa casa; }; std::deque<Achada> achadas, quase;       // as marcas dos ultimos segundos, para a mesma nao contar duas vezes; e as que ficaram na duvida
    // A peneira: a mesma pergunta da nota, grosseira e muito mais barata. So os tres desenhos do meio, num quadro cada um, contra um fundo de FUNDO quadros.
    // escolher: que quadros sao esses, para um efeito nascido em t0; serve para todas as casas
    static constexpr int FUNDO = 5; const Foto *vez[FUNDO + 3] = {}; bool escolher(double t0); bool peneira(const Casa &c) const;
    void marcar(const Casa &c, double nasceu, const Nota &n, int bichos);     // de quem e a marca da casa c
};
