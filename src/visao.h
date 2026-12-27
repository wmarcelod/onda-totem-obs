// Le um quadro do jogo: onde estou, quem da party esta em cada casa e quando a onda do totem sai. So olha a imagem.
// Quem chama: a thread de leitura do filtro (plugin.cpp) e o programa de teste (testar.cpp), um quadro por vez, com
// Visao::ler(quadro, hora). Sai uma Leitura, que o Painel (onda.h) junta com as anteriores. As horas sao sempre em segundos.
#pragma once
#include <array>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

// Um quadro do video na memoria. w, h: o tamanho em px; passo: quantos bytes vao de uma linha a seguinte; em(x, y): o ponto.
struct Quadro {                      // BGRA: 4 bytes por ponto, o azul primeiro
    const uint8_t *p; int w, h, passo;
    const uint8_t *em(int x, int y) const { return p + (size_t)y * passo + (size_t)x * 4; }
};

using Casa = std::array<int, 3>;     // x, y, andar: uma casa do mapa do jogo; y cresce para o sul

// Alguem da party neste quadro. eu: quem joga; andando: no meio de um passo; vida: % da barra em cima da cabeca, -1 sem barra.
struct Pessoa { std::string nome; Casa casa; bool eu, andando; int vida; };
// Uma magic wall. nasceu: a hora em que foi posta; visto: a ultima hora em que foi vista.
struct Muro { Casa casa; double nasceu, visto; };    // nasceu: -1 se ja estava de pe quando apareceu na tela
// Uma onda vista. t: a hora do quadro em que o cone acendeu; casas: quantas casas dele acenderam.
struct Onda { double t; int lado; int casas; };      // lado: 0 norte, 1 leste, 2 sul, 3 oeste

// O que um quadro disse. Sem a janela do jogo ou sem o lugar, o resto fica vazio.
struct Leitura {
    double t = 0;                    // a hora do quadro
    bool janela = false, minimapa = false;      // janela: a janela do jogo esta achada; minimapa: o lugar foi lido neste quadro, pelo chao ou pelo minimapa
    std::optional<Casa> eu;          // a casa de quem joga; vazio sem lugar lido no ultimo segundo
    bool certo = false;              // o lugar esta confirmado ha pouco: pelo chao da janela, por um bicho que so existe aqui ou pelo minimapa igual ao mapa. Se nao, pode ser outro parecido
    int achado = 0;                  // quantas vezes o minimapa ja achou o lugar do zero ou em outro andar: se mudou, o lugar pode ser outro
    std::vector<Pessoa> gente;       // eu primeiro
    int bichos = 0;                  // barras de vida de quem nao e da party, fora os totens
    std::vector<Muro> muros;         // magic walls de pe: vistas duas vezes ou uma vez bem nitida, e nao ha mais de 24 s
    std::optional<Onda> onda;        // so no quadro em que ela aparece
};

// ------------------------------------------------------------------ mapa e onda
// O desenho do minimapa em volta dos totens, andar por andar, com as paredes e as casas dos totens (dados gerados). Diz quais
// casas a onda de cada lado alcanca.
class Mapa {
public:
    Mapa();
    bool tem_totem(int z) const { for (auto &t : totens) if (t[2] == z) return true; return false; }     // ha totem no andar z
    int cor(int x, int y, int z) const {             // indice da cor, 0 = nada
        auto a = andares.find(z);
        return a == andares.end() || x < x0 || y < y0 || x >= x0 + w || y >= y0 + h ? 0 : a->second[(size_t)(y - y0) * w + x - x0];
    }
    const uint8_t *bgr(int x, int y, int z, bool suave) const;     // cor da casa; suave: como fica em video comprimido
    bool segura(const Casa &c) const;                // parede: a onda para nela
    // as casas da reta que vai do totem ate a casa `frente` casas adiante e `desvio` para o lado: o caminho da onda ate ela
    static std::vector<Casa> linha(const Casa &totem, int lado, int frente, int desvio);
    // a onda do lado `lado` chega a casa c: ela esta no cone de um totem do andar e nada a segura no caminho. muros: as magic walls de pe
    bool pega(const Casa &c, int lado, const std::set<Casa> &muros) const;
    int x0, y0, w, h;                                // o retangulo que o desenho cobre, em casas do jogo: canto e tamanho
    std::map<int, std::vector<uint8_t>> andares;     // por andar, o indice da cor de cada casa, linha a linha
    std::vector<Casa> totens;                        // a casa de cada totem
public:
    std::map<int, std::vector<uint8_t>> suaves;      // por andar, a cor (3 bytes, BGR) de cada casa misturada com as vizinhas
};

// ------------------------------------------------------------------ chao
// A janela do jogo, reduzida a 4 x 4 pontos por casa, contra a cor do chao de cada casa dos andares 14 e 15. Diz a casa exata
// sem olhar o minimapa, quanto a tela ja andou no meio de um passo e se a pessoa esta mesmo aqui.
class Chao {
public:
    static constexpr int L = 60, A = 44;             // 15 x 11 casas, 4 pontos por casa: o tamanho da tela reduzida
    struct Lugar { double nota = -1, x = 0, y = 0; int z = 0; };      // a casa do meio da tela, com fracao; nota: correlacao ate 1, -1 sem resposta; z: o andar do desenho
    Chao();
    // guarda a janela do jogo (canto e tamanho em px da imagem) reduzida, sem a luz e sem o que os efeitos cobrem
    void olhar(const Quadro &q, double jx, double jy, double jw, double jh);
    // o melhor encaixe da ultima tela olhada perto da casa (x, y), no andar z
    Lugar perto(double x, double y, int alcance, float freio = 0) const;    // alcance em quartos de casa; freio: quanto custa cada casa de distancia
    Lugar procurar(double &segunda) const;           // os andares todos, so casas inteiras; segunda: a melhor nota longe dali
    bool tem(int andar) const { for (auto &a : andares) if (a.z == andar) return true; return false; }      // ha desenho deste andar
    static std::array<uint8_t, 3> cor(int x, int y, int i, int j, int andar);       // a cor do desenho (BGR) na meia casa (i, j) da casa (x, y); so para os testes
    int z = 0;                                       // o andar em que perto() procura
    bool tem(int x, int y, int andar) const {        // ha desenho desta casa
        for (auto &a : andares) if (a.z == andar) { const int i = x - a.x0, j = y - a.y0; return i >= 0 && j >= 0 && i * 4 < a.rl && j * 4 < a.ra && a.sabe[(size_t)(j * 4) * a.rl + i * 4] > 0; }
        return false;
    }
private:
    // a correlacao da tela com o chao conhecido (-1: nao da para dizer); salto: olha uma linha a cada tantas
    // Um andar desenhado. x0, y0: a casa do canto; rl, ra: o tamanho em quartos de casa; ref: o chao, um vetor por canal de cor;
    // sabe: 1 onde ha desenho; casas: as casas em que procurar() tenta
    struct Andar { int z, x0, y0, rl, ra; std::vector<float> ref[3], sabe; std::vector<std::array<int, 2>> casas; };
    std::vector<Andar> andares;
    float nota(const Andar &d, int cx, int cy, int salto) const;      // cx, cy: o canto da tela no desenho, em quartos de casa
    std::vector<float> tela[3], vale;                // tela: a janela do jogo reduzida, por canal; vale: 0 onde um efeito cobre o chao
};

// ------------------------------------------------------------------ letras do jogo
// Uma letra. avanco: px ate a letra seguinte; tinta: 1 nos pontos da letra; borda: 1 nos pontos em volta dela, o contorno.
struct Letra { int avanco = 0, larg = 0; std::vector<uint8_t> tinta, borda; };      // larg x 13, a caneta na coluna 1

// As letras do jogo, desenhadas uma vez. largura: quantos px um texto ocupa; ok: o desenho deu certo.
class Fonte {
public:
    Fonte();
    std::array<Letra, 128> letras;
    int largura(const std::string &s) const;
    bool ok = false;
};

// Uma barra de vida achada na janela do jogo. x, y: o canto de cima a esquerda, em px da imagem; vida: % cheia; escudo: tem o
// escudo da party ao lado; firme: quantos pontos da moldura sao escuros (ate 62), para escolher entre duas no mesmo lugar.
struct Barra { int x, y, vida; char cor; bool escudo; float firme; };      // cor: V verde, A amarelo, R vermelho, ? nao se sabe

// A leitura inteira. Guarda de um quadro para o outro o que ja achou na imagem: use a mesma para todos os quadros de um video.
class Visao {
public:
    Leitura ler(const Quadro &q, double t);          // le um quadro; t: a hora dele, em segundos
    struct Ret { double x = 0, y = 0, w = 0, h = 0; };       // um retangulo, em px da imagem
    std::optional<Ret> janela;                       // a janela do jogo dentro da imagem; vazia, e procurada
    std::optional<std::array<int, 2>> canto_mapa;    // canto do minimapa na imagem, em px; vazio enquanto nao foi achado
    bool sem_mapa() const { return no_chao && procuras > 3; }        // o chao da janela basta, e o minimapa nao foi achado
    std::set<std::string> nomes, sabidos;            // lidos ate agora; e os que o site ja conhece, mais os do painel da party (quem chama os poe)
    std::string meu_nome, estado;                    // o nome de quem joga; e o passo em que a leitura esta, em palavras
    Mapa mapa;
    std::string relato;                              // para os testes: uma linha para cada coisa achada ou perdida
    float partes[4] = {};                            // ms desta leitura: o lugar, a gente, a onda e as magic walls

    std::vector<Barra> barras(const Quadro &q) const;                                          // as barras de vida na janela do jogo
    std::pair<std::string, double> ler_nome(const Quadro &q, const Barra &b) const;            // le letra a letra o nome em cima da barra: o texto e a nota (ate 1)
    double nota_nome(const Quadro &q, const Barra &b, const std::string &nome) const;          // quanto o que esta em cima da barra parece este nome (ate 1)

public:
    void recomecar();                                // esquece onde as coisas estao na imagem
    void procurar_janela(const Quadro &q, double t);                     // acha a janela do jogo pelo que mexe na imagem
    std::vector<std::array<int, 2>> molduras(const Quadro &q) const;     // os cantos da imagem onde pode estar o minimapa
    bool procurar_mapa(const Quadro &q, double t);                       // acha o minimapa e o lugar, sem saber nada antes; true: achou
    void conferir_mapa(const Quadro &q, double t);                       // ve se o minimapa mostra o lugar que o chao deu
    bool achar_lugar(const Quadro &q, double t);                         // o lugar pelo minimapa; true: lido neste quadro
    bool pelo_chao(const Quadro &q, double t);                           // o lugar pelo chao da janela do jogo; true: lido neste quadro
    int desenho_de(int z) const { return chao.tem(z) ? z : chao.tem(z + 1) ? z + 1 : 0; }      // o andar cujo chao aparece na tela de quem esta no andar z; 0: sem desenho
    Casa andar_de(int x, int y) const;                                   // da casa lida pelo chao a casa de verdade: no andar do desenho ou no de cima
    enum Como { COR, SUAVE, LUZ };                                       // comparar com as cores do mapa, com as cores suaves ou so com o brilho
    // quanto o minimapa da imagem (canto em mx, my; z px por casa) difere do mapa em volta da casa c: 0 igual, 1 nada a ver
    double comparar(const Quadro &q, int mx, int my, double z, Como como, const Casa &c, int salto) const;
    // a parte dos pontos explorados do minimapa que cai onde o mapa nao tem nada, com quem joga na casa c: perto de 0 aqui, alta em outro lugar
    double fora(const Quadro &q, int mx, int my, double z, const Casa &c) const;
    double bicho_daqui(const Quadro &q, const std::vector<Barra> &bs, int quantas) const;       // o nome em cima das barras sem escudo e de um bicho que so existe aqui: a melhor nota (ate 1)
    bool outro_andar(const Quadro &q, double t, const Casa &daqui);      // a pessoa passou pela escada? true: o lugar mudou de andar
    std::string votar(const std::string &nome, int minimo);              // conta uma leitura de nome e devolve o nome que vale; um novo, so com `minimo` iguais
    void ler_gente(const Quadro &q, double t, Leitura &r);               // quem da party esta em cada casa
    void ver_muros(const Quadro &q, double t);                           // as magic walls da tela
    void ver_onda(const Quadro &q, double t, Leitura &r);                // a onda, no quadro em que o cone acende

    Fonte fonte;
    // procura da janela. antes_cinza: o quadro anterior, em cinza; mexeu: em quantas amostras cada ponto mudou; mw, mh: o tamanho
    // da imagem em px; amostras: quantas ja contaram; t_amostra: a hora da ultima
    std::vector<uint8_t> antes_cinza; std::vector<uint16_t> mexeu; int mw = 0, mh = 0, amostras = 0; double t_amostra = -1e9;
    // lugar: a casa de quem joga, e `de` a casa anterior. zoom: px do minimapa por casa (1, 2 ou 4); erros: leituras ruins seguidas
    // do minimapa. As horas: t_mapa da ultima procura do minimapa, t_lugar da ultima leitura do lugar, t_moveu da ultima troca de
    // casa, t_andar da ultima conferencia do andar, t_mal da ultima vez em que o lugar pareceu certo
    bool suave = false; double zoom = 1, t_mapa = -1e9, t_lugar = -1e9, t_moveu = -1e9, t_andar = -1e9, t_mal = -1e9; std::optional<Casa> lugar; int erros = 0; Casa de{};
    double t_certo = -1e9; int achado = 0;           // a ultima hora em que o lugar foi confirmado (Leitura::certo); achado: como na Leitura
    double t_bicho = -1e9, t_nomes = -1e9;           // a ultima hora em que um bicho que so existe aqui foi visto, e a da ultima procura
    int bichos = 0; double t_bichos = -1e9;          // sem lugar: as barras de quem nao e da party, contadas a cada 0,5 s
    double fx = 0, fy = 0; bool ancora = false;      // quanto a tela ainda deve ao passo, em casas; ancora: medido pelo nome do totem
    // pelo chao. no_chao: o lugar esta vindo do chao; cam: o meio da tela no mapa, em casas com fracao; pe: a casa em que a pessoa
    // esta (as duas na conta do andar do desenho do chao); passo: a velocidade da tela, em casas por segundo; nota_chao: a nota da
    // ultima leitura; palpite: o lugar da busca anterior no mapa todo, a espera de se repetir; t_chao: a hora da ultima leitura
    // boa; t_busca: a da ultima busca sem lugar. O minimapa de reserva: mapa_bom: ele mostra este mesmo lugar; t_confere: a hora da
    // ultima conferencia; procuras: quantas vezes ja foi procurado; negou: quanto o chao ja negou o lugar dele
    Chao chao; bool no_chao = false; int pe[2] = {}, procuras = 0, negou = 0; bool mapa_bom = false; double t_confere = -1e9; double cam[2] = {}, passo[2] = {}, t_chao = -1e9, t_busca = -1e9, nota_chao = 0; std::optional<std::array<double, 3>> palpite;
    // nomes. votos: quantas vezes cada nome foi lido; lido_em: a hora da ultima leitura letra a letra de cada um; t_meu: a hora da
    // ultima procura do meu nome; ajuste: quantos px o meu nome fica fora do lugar de costume; sem_nome: conferencias seguidas sem
    // ele; lw, lh: o tamanho da imagem do quadro anterior, em px
    std::map<std::string, int> votos; std::map<std::string, double> lido_em; double t_meu = -1e9; std::array<int, 2> ajuste{}; int sem_nome = 0, lw = 0, lh = 0;
    // onde cada um da party foi visto por ultimo: x, y em casas, com fracao; t: a hora; dx, dy: para que lado anda (-1, 0 ou 1)
    struct Visto { double x = 0, y = 0, t = -1e9; int dx = 0, dy = 0; }; std::map<std::string, Visto> vistos;
    // magic walls. muros: as vistas nos ultimos 24 s. vezes: quantas leituras a viram (vale com 2); vazias: leituras seguidas da casa
    // vazia; falta: desde quando a casa e olhada sem ela aparecer; olhei: a ultima hora em que a casa foi olhada. sumiu: as que
    // sairam ha pouco, com a hora em que sairam e a em que nasceram, para o caso de so terem sido tampadas. sem_muro: a ultima hora
    // em que cada casa foi vista vazia. t_muros: a hora da ultima leitura
    struct MuroVisto { double nasceu, visto; int vezes, vazias = 0; double falta = 0, olhei = -1e9; }; std::map<Casa, MuroVisto> muros; struct Sumiu { double t, nasceu; }; std::map<Casa, Sumiu> sumiu; double t_muros = -1e9; std::map<Casa, double> sem_muro;
    // onda. Rosa: quanto rosa havia em cada casa da tela num quadro; rosas: os ultimos 12 quadros; t_onda: a hora da ultima onda
    struct Rosa { double t; std::map<Casa, float> v; }; std::deque<Rosa> rosas; double t_onda = -1e9;
};
