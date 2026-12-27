// Testa selo.h sem o OBS e sem rede:
//   cl /nologo /std:c++20 /EHsc /MT testar_selo.cpp bcrypt.lib
//   testar_selo ENTRADA SAIDA [CHAVE]     fecha ENTRADA em SAIDA; CHAVE: 64 bytes (X e Y) no lugar da chave do filtro
// Quem tem a chave privada abre a SAIDA e compara com a ENTRADA. O que se confere aqui: cada fechamento sai diferente, o tamanho e o que
// se anuncia, e nada do texto aberto aparece no fechado. Sai com 0 se tudo estiver certo.
#include "selo.h"
#include "chave_registro.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>

int main(int n, char **a) {
    if (n < 3) return 2;
    auto ler = [](const char *f) { std::ifstream e(f, std::ios::binary); return std::string(std::istreambuf_iterator<char>(e), {}); };
    const std::string aberto = ler(a[1]); unsigned char chave[64]; memcpy(chave, CHAVE_REGISTRO, 64);
    if (n > 3) { const std::string k = ler(a[3]); if (k.size() != 64) return 2; memcpy(chave, k.data(), 64); }
    const auto t = std::chrono::steady_clock::now(); const std::string um = selo::fechar(aberto, chave);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); const std::string dois = selo::fechar(aberto, chave);
    const bool certo = um.size() == aberto.size() + selo::SOBRA && um.substr(0, 4) == "OTR1" && um != dois && um.substr(4, 64) != dois.substr(4, 64) && (aberto.size() < 16 || um.find(aberto.substr(0, 16)) == std::string::npos);
    std::ofstream(a[2], std::ios::binary) << um; printf("selo: %zu bytes em %.1f ms %s\n", aberto.size(), ms, certo ? "OK" : "ERRADO"); return certo ? 0 : 1;
}
