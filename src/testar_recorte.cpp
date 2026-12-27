// Testa recorte.h sem o OBS. Compilar com o detector de memoria do MSVC, que para o programa se uma copia sair do lugar:
//   cl /nologo /std:c++20 /EHsc /MT /Zi /fsanitize=address testar_recorte.cpp
// Sai com 0 se tudo estiver certo.
#include "recorte.h"
#include <cstdio>

static int falhas = 0;
static void confere(bool certo, const char *o_que) { if (!certo) { printf("ERRADO: %s\n", o_que); falhas++; } }

int main() {
    // um quadro de 40 x 30, com passo maior que a linha, como a placa de video costuma entregar
    const uint32_t W = 40, H = 30, PASSO = W * 4 + 32;
    std::vector<uint8_t> de((size_t)PASSO * H), para((size_t)W * H * 4, 0);
    for (uint32_t y = 0; y < H; y++) for (uint32_t x = 0; x < W * 4; x++) de[(size_t)y * PASSO + x] = (uint8_t)(1 + (y * 7 + x) % 250);
    auto igual = [&](LONG x, LONG y) { return !memcmp(&para[((size_t)y * W + x) * 4], &de[(size_t)y * PASSO + x * 4], 4); };
    auto vazio = [&](LONG x, LONG y) { const uint8_t z[4] = {}; return !memcmp(&para[((size_t)y * W + x) * 4], z, 4); };

    // 1. dois pedacos que cabem: so eles sao copiados
    copiar_partes(para.data(), de.data(), PASSO, W, H, {{2, 3, 10, 8}, {30, 20, 40, 30}});
    confere(igual(2, 3) && igual(9, 7) && igual(30, 20) && igual(39, 29), "os pedacos pedidos foram copiados");
    confere(vazio(1, 3) && vazio(10, 3) && vazio(2, 8) && vazio(29, 20) && vazio(0, 0), "nada fora deles foi tocado");

    // 2. a captura encolheu no meio de uma leitura: os pedacos ainda sao os do quadro grande (1920 x 1080), e nao cabem mais.
    //    O que sobra para fora nao e copiado. Sem o corte, a copia passava do fim da memoria e o OBS caia.
    std::fill(para.begin(), para.end(), (uint8_t)0);
    copiar_partes(para.data(), de.data(), PASSO, W, H, {{1800, 20, 1910, 132}, {300, 100, 1500, 980}, {35, 25, 60, 50}, {-5, -5, 3, 2}, {20, 10, 12, 14}});
    confere(igual(35, 25) && igual(39, 29), "a parte que ainda cabe e copiada");
    confere(igual(0, 0) && igual(2, 1) && vazio(3, 0) && vazio(0, 2), "um pedaco que comeca antes do quadro comeca no canto");
    confere(vazio(34, 25) && vazio(35, 24) && vazio(12, 10) && vazio(20, 10), "o resto fica como estava, tambem com o pedaco ao contrario");

    // 3. um quadro de uma linha so, e nenhum pedaco
    copiar_partes(para.data(), de.data(), PASSO, W, 1, {{0, 0, 40, 1}});
    copiar_partes(para.data(), de.data(), PASSO, W, H, {});
    confere(igual(39, 0), "uma linha inteira");

    printf(falhas ? "%d falhas\n" : "recorte: pedacos copiados, e o que nao cabe fica de fora OK\n", falhas);
    return falhas;
}
