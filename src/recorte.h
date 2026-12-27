// A copia dos pedacos do quadro que a leitura usa, da imagem do OBS para a memoria dela. Fica aqui, fora do filtro, para ser
// testada sem o OBS (testar_recorte.cpp).
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <vector>

#include <algorithm>

// para: w x h pontos BGRA, uma linha logo depois da outra. de: a mesma imagem, com `passo` bytes por linha.
// Os pedacos foram medidos num quadro anterior. Se a captura mudou de tamanho no meio de uma leitura demorada, um pedaco pode nao
// caber mais no quadro novo: o que sobra para fora nao e copiado. (Ate a 1.5.0 a copia passava do fim da memoria e o OBS podia cair.)
inline void copiar_partes(uint8_t *para, const uint8_t *de, uint32_t passo, uint32_t w, uint32_t h, const std::vector<RECT> &partes) {
    for (auto &r : partes) {
        const LONG x0 = std::clamp<LONG>(r.left, 0, (LONG)w), x1 = std::clamp<LONG>(r.right, 0, (LONG)w), y0 = std::clamp<LONG>(r.top, 0, (LONG)h), y1 = std::clamp<LONG>(r.bottom, 0, (LONG)h);
        if (x1 <= x0) continue;
        for (LONG y = y0; y < y1; y++) memcpy(para + ((size_t)y * w + x0) * 4, de + (size_t)y * passo + (size_t)x0 * 4, (size_t)(x1 - x0) * 4);
    }
}
