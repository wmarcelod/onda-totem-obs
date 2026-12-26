// Le um quadro do jogo: onde estou, quem da party esta em cada casa e quando a onda do totem sai. So olha a imagem.
#pragma once
#include <array>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

struct Quadro {                      // BGRA
    const uint8_t *p; int w, h, passo;
    const uint8_t *em(int x, int y) const { return p + (size_t)y * passo + (size_t)x * 4; }
};

using Casa = std::array<int, 3>;     // x, y, andar

struct Pessoa { std::string nome; Casa casa; bool eu, andando; int vida; };
struct Muro { Casa casa; double nasceu, visto; };    // nasceu: -1 se ja estava de pe quando apareceu na tela
struct Onda { double t; int lado; int casas; };      // lado: 0 norte, 1 leste, 2 sul, 3 oeste

struct Leitura {
    double t = 0;
    bool janela = false, minimapa = false;
    std::optional<Casa> eu;
    std::vector<Pessoa> gente;       // eu primeiro
    int bichos = 0;                  // barras de vida de quem nao e da party, fora os totens
    std::vector<Muro> muros;         // magic walls de pe
    std::optional<Onda> onda;        // so no quadro em que ela aparece
};

// ------------------------------------------------------------------ mapa e onda
class Mapa {
public:
    Mapa();
    bool tem_totem(int z) const { for (auto &t : totens) if (t[2] == z) return true; return false; }
    int cor(int x, int y, int z) const {             // indice da cor, 0 = nada
        auto a = andares.find(z);
        return a == andares.end() || x < x0 || y < y0 || x >= x0 + w || y >= y0 + h ? 0 : a->second[(size_t)(y - y0) * w + x - x0];
    }
    const uint8_t *bgr(int x, int y, int z, bool suave) const;     // cor da casa; suave: como fica em video comprimido
    bool segura(const Casa &c) const;                // parede
    static std::vector<Casa> linha(const Casa &totem, int lado, int frente, int desvio);
    bool pega(const Casa &c, int lado, const std::set<Casa> &muros) const;
    int x0, y0, w, h;
    std::map<int, std::vector<uint8_t>> andares;
    std::vector<Casa> totens;
public:
    std::map<int, std::vector<uint8_t>> suaves;
};

// ------------------------------------------------------------------ chao
// A janela do jogo, reduzida a 4 x 4 pontos por casa, contra a cor do chao de cada casa do mapa. Diz a casa exata sem olhar o
// minimapa, e tambem quanto a tela ja andou no meio de um passo.
class Chao {
public:
    static constexpr int L = 60, A = 44;             // 15 x 11 casas
    struct Lugar { double nota = -1, x = 0, y = 0; };      // a casa do meio da tela, com fracao
    Chao();
    void olhar(const Quadro &q, double jx, double jy, double jw, double jh);
    Lugar perto(double x, double y, int alcance, float freio = 0) const;    // alcance em quartos de casa; freio: quanto custa cada casa de distancia
    Lugar procurar(double &segunda) const;           // o mapa todo, so casas inteiras; segunda: a melhor nota longe dali
    int z = 0;
private:
    float nota(int cx, int cy, int salto) const;     // canto da tela no mapa, em quartos de casa
    int rl = 0, ra = 0;                              // o mapa em quartos de casa
    std::vector<float> ref[3], sabe; std::vector<std::array<int, 2>> casas;
    std::vector<float> tela[3], vale;                // vale: 0 onde um efeito cobre o chao
};

// ------------------------------------------------------------------ letras do jogo
struct Letra { int avanco = 0, larg = 0; std::vector<uint8_t> tinta, borda; };      // larg x 13, a caneta na coluna 1

class Fonte {
public:
    Fonte();
    std::array<Letra, 128> letras;
    int largura(const std::string &s) const;
    bool ok = false;
};

struct Barra { int x, y, vida; char cor; bool escudo; float firme; };      // cor: V verde, A amarelo, R vermelho, ? nao se sabe

class Visao {
public:
    Leitura ler(const Quadro &q, double t);
    struct Ret { double x = 0, y = 0, w = 0, h = 0; };
    std::optional<Ret> janela;                       // a janela do jogo dentro da imagem; vazia, e procurada
    std::optional<std::array<int, 2>> canto_mapa;    // canto do minimapa
    bool sem_mapa() const { return no_chao && procuras > 3; }        // o chao da janela basta, e o minimapa nao foi achado
    std::set<std::string> nomes, sabidos;            // lidos ate agora; e os que o site ja conhece
    std::string meu_nome, estado;
    Mapa mapa;
    std::string relato;                              // para os testes
    float partes[4] = {};                            // ms desta leitura: o lugar, a gente, a onda e as magic walls

    std::vector<Barra> barras(const Quadro &q) const;
    std::pair<std::string, double> ler_nome(const Quadro &q, const Barra &b) const;
    double nota_nome(const Quadro &q, const Barra &b, const std::string &nome) const;

public:
    void recomecar();                                // esquece onde as coisas estao na imagem
    void procurar_janela(const Quadro &q, double t);
    std::vector<std::array<int, 2>> molduras(const Quadro &q) const;
    bool procurar_mapa(const Quadro &q, double t);
    void conferir_mapa(const Quadro &q, double t);
    bool achar_lugar(const Quadro &q, double t);
    bool pelo_chao(const Quadro &q, double t);
    Casa andar_de(int x, int y) const;
    enum Como { COR, SUAVE, LUZ };
    double comparar(const Quadro &q, int mx, int my, double z, Como como, const Casa &c, int salto) const;
    bool outro_andar(const Quadro &q, double t, const Casa &daqui);
    std::string votar(const std::string &nome, int minimo);
    void ler_gente(const Quadro &q, double t, Leitura &r);
    void ver_muros(const Quadro &q, double t);
    void ver_onda(const Quadro &q, double t, Leitura &r);

    Fonte fonte;
    // procura da janela
    std::vector<uint8_t> antes_cinza; std::vector<uint16_t> mexeu; int mw = 0, mh = 0, amostras = 0; double t_amostra = -1e9;
    // lugar
    bool suave = false; double zoom = 1, t_mapa = -1e9, t_lugar = -1e9, t_moveu = -1e9, t_andar = -1e9, t_mal = -1e9; std::optional<Casa> lugar; int erros = 0; Casa de{};
    int bichos = 0; double t_bichos = -1e9;
    double fx = 0, fy = 0; bool ancora = false;      // quanto a tela ainda deve ao passo, em casas; ancora: medido pelo nome do totem
    Chao chao; bool no_chao = false; int pe[2] = {}, procuras = 0, negou = 0; bool mapa_bom = false; double t_confere = -1e9; double cam[2] = {}, passo[2] = {}, t_chao = -1e9, t_busca = -1e9, nota_chao = 0; std::optional<std::array<double, 2>> palpite;
    // nomes
    std::map<std::string, int> votos; std::map<std::string, double> lido_em; double t_meu = -1e9; std::array<int, 2> ajuste{}; int sem_nome = 0, lw = 0, lh = 0;
    struct Visto { double x = 0, y = 0, t = -1e9; int dx = 0, dy = 0; }; std::map<std::string, Visto> vistos;
    // magic walls
    struct MuroVisto { double nasceu, visto; int vezes, vazias = 0; double falta = 0, olhei = -1e9; }; std::map<Casa, MuroVisto> muros; struct Sumiu { double t, nasceu; }; std::map<Casa, Sumiu> sumiu; double t_muros = -1e9; std::map<Casa, double> sem_muro;
    // onda
    struct Rosa { double t; std::map<Casa, float> v; }; std::deque<Rosa> rosas; double t_onda = -1e9;
};
