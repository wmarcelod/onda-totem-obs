// Mede a leitura em um video, sem o OBS: uma linha JSON por quadro.
// ffmpeg -i VIDEO -vf fps=20 -f rawvideo -pix_fmt bgra - | testar LARGURA ALTURA 20 [INICIO]
// Entra pela entrada padrao o video cru em BGRA; os argumentos dizem o tamanho, os quadros por segundo e, se quiser, a hora do primeiro
// quadro (s). Sai uma linha JSON por quadro na saida padrao; no erro padrao, o relato da leitura e, no fim, a mensagem que iria para o
// site e os tempos.
#include "diario.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <io.h>

// Em cada linha: t, a hora; diario, o registro de uma onda, quando fica pronto; eu, a minha casa [x, y, andar]; g, a gente [nome, x, y,
// andando, vida]; m, as magic walls [x, y, andar]; onda [lado, casas], no quadro em que ela aparece; prox [hora, lado], a proxima onda;
// h, os lados que pegam cada pessoa vista neste quadro;
// tambem a vida e a mana (v), do painel da party e das minhas barras
int main(int argc, char **argv) {
    if (argc < 4) return 1;
    int w = atoi(argv[1]), h = atoi(argv[2]); double fps = atof(argv[3]), t0 = argc > 4 ? atof(argv[4]) : 0;
    _setmode(0, _O_BINARY);                          // a entrada padrao em modo binario, para os bytes do video chegarem como sao
    std::vector<uint8_t> b((size_t)w * h * 4); Visao v; Painel painel; Avisos avisos; Lista lista; Diario diario; long n = 0; double gasto = 0, pior = 0;
    for (; fread(b.data(), 1, b.size(), stdin) == b.size(); n++) {
        auto a = std::chrono::steady_clock::now();
        // na mesma ordem do filtro: a leitura, a soma, os avisos (em luta com mais de um bicho na tela) e a vida. Aqui todo quadro vem inteiro
        double t = t0 + n / fps; Leitura r = v.ler({b.data(), w, h, w * 4}, t); painel.somar(r, v.mapa);
        const Quadro q{b.data(), w, h, w * 4}; avisos.ver(q, t, true, r.bichos > 1); lista.ver(q, t, true, avisos.inventario, v.fonte, v.sabidos); painel.somar(lista, t); v.sabidos = lista.nomes();
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count(); gasto += ms;
        if (r.eu) pior = std::max(pior, ms);         // o pior so conta com o lugar achado
        if (!v.relato.empty()) { fprintf(stderr, "%.2f %s", t, v.relato.c_str()); v.relato.clear(); }
        diario.ver(q, t, r, v, painel, false, ms);   // sem guardar imagens
        printf("{\"t\":%.3f", t);
        if (auto f = diario.pronto()) printf(",\"diario\":{\"t\":%.3f%s}", f->t, f->dados.c_str());
        if (r.eu) printf(",\"eu\":[%d,%d,%d]", (*r.eu)[0], (*r.eu)[1], (*r.eu)[2]);
        if (r.eu && !painel.confirmado()) printf(",\"duvida\":1");             // o lugar veio so do minimapa, e nada o confirmou ainda
        if (!r.gente.empty()) {
            printf(",\"g\":["); bool k = false;
            for (auto &p : r.gente) { printf("%s[\"%s\",%d,%d,%d,%d]", k ? "," : "", p.nome.c_str(), p.casa[0], p.casa[1], (int)p.andando, p.vida); k = true; }
            printf("]");
        }
        if (!r.muros.empty()) {
            printf(",\"m\":["); bool k = false;
            for (auto &m : r.muros) { printf("%s[%d,%d,%d]", k ? "," : "", m.casa[0], m.casa[1], m.casa[2]); k = true; }
            printf("]");
        }
        if (r.onda) printf(",\"onda\":[%d,%d]", r.onda->lado, r.onda->casas);
        if (auto o = painel.proxima(t)) {
            printf(",\"prox\":[%.3f,%d],\"h\":{", o->t, o->lado); bool k = false;
            for (auto &p : painel.gente) if (p.visto == t) { printf("%s\"%s\":%d", k ? "," : "", p.nome.c_str(), painel.lados(p.casa, v.mapa, *o)); k = true; }
            printf("}");
        }
        if (!lista.gente.empty() || painel.minha.vida >= 0) {
            printf(",\"v\":{\"\":[%d,%d]", painel.minha.vida, painel.minha.mana);
            for (auto &p : lista.gente) printf(",\"%s%s\":[%d,%d]", p.nome.c_str(), p.cortado ? "..." : "", p.v.vida, p.v.mana);
            printf("}");
        }
        printf("}\n");
    }
    // no fim: a mensagem que iria para o site, com o relogio do site igual ao daqui e 5 ms de erro
    if (auto o = painel.proxima(t0 + n / fps)) fprintf(stderr, "%s\n", painel.corpo(t0 + n / fps, v.mapa, 0, 5, "teste").c_str());
    fprintf(stderr, "%ld quadros, %.1f ms por quadro, pior %.0f ms; estado: %s\n", n, gasto / (n ? n : 1), pior, v.estado.c_str());
}
