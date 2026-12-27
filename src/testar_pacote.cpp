// Testa pacote.h sem o OBS e sem rede, com bytes quaisquer no lugar dos JPEG:
//   cl /nologo /std:c++20 /EHsc /MT testar_pacote.cpp
// O que se confere: quem desmarca a opcao das imagens nao tem mais imagem enviada, nem as que ja estavam na fila a espera da hora
// calma; e marcar de novo nao libera as que foram tiradas antes. Sai com 0 se tudo estiver certo.
#include "pacote.h"
#include <cstdio>
#include <deque>

static int falhas = 0;
static void confere(bool certo, const char *o_que) { if (!certo) { printf("ERRADO: %s\n", o_que); falhas++; } }

int main() {
    const std::string quem = "{\"id\":\"x\"";
    Imagens imagens;                                 // comeca ligada, como a opcao do filtro
    Pacote onda{10, ",\"wave\":10000"};
    onda.anexar(9.5, "abc"); onda.anexar(10.1, "de");
    const std::string com = quem + ",\"wave\":10000,\"shots\":[[-500,3],[100,2]]}\nabcde", sem = quem + ",\"wave\":10000,\"shots\":[]}\n";

    // 1. com a opcao ligada, o registro da onda leva as duas imagens, e o peso e o do corpo sem o comeco
    confere(onda.corpo(quem, imagens) == com, "com a opcao ligada as imagens vao");
    confere(quem.size() + onda.peso() == com.size(), "o peso e o tamanho do corpo");

    // 2. a pessoa desmarca a opcao com esse envio ainda na fila: ele vai sem imagem nenhuma
    imagens.permitir(false, 11);
    confere(!imagens.ativas() && onda.corpo(quem, imagens) == sem, "depois de desmarcar, o que estava na fila vai sem imagens");

    // 3. marca de novo: o que foi tirado antes continua de fora, e o que for tirado depois vai
    imagens.permitir(true, 12);
    imagens.permitir(true, 14);                      // outra opcao do filtro mudou: a hora em que as imagens foram ligadas nao muda
    confere(onda.corpo(quem, imagens) == sem, "marcar de novo nao libera as imagens de antes");
    confere(!imagens.permite(10.1) && !imagens.permite(11.9) && imagens.permite(12) && imagens.permite(13), "so vale o que foi tirado depois de ligar");
    onda.anexar(12.1, "f");
    confere(onda.corpo(quem, imagens) == sem, "um envio com imagem de antes e de depois vai sem nenhuma");
    Pacote nova{14, ",\"wave\":14000"};
    nova.anexar(13.5, "xy");
    confere(nova.corpo(quem, imagens) == quem + ",\"wave\":14000,\"shots\":[[-500,2]]}\nxy", "a onda seguinte leva as imagens dela");

    // 4. o resumo de um minuto nao tem imagens, e sai igual com a opcao ligada ou desligada
    Pacote minuto{15, ",\"at\":15000", false};
    const std::string resumo = quem + ",\"at\":15000}\n";
    confere(minuto.corpo(quem, imagens) == resumo && quem.size() + minuto.peso() == resumo.size(), "o resumo do minuto, com a opcao ligada");
    imagens.permitir(false, 16);
    confere(minuto.corpo(quem, imagens) == resumo, "e com ela desligada");
    confere(nova.corpo(quem, imagens) == quem + ",\"wave\":14000,\"shots\":[]}\n", "desligada de novo, nada vai");

    // 5. a ordem: o que cabe na calma de agora, do mais antigo para o mais novo, com as sequencias por ultimo
    std::deque<Pacote> f{{1, std::string(500, 's'), true, {}, {}, 0, true}, {2, std::string(400, 'g')}, {3, "m"}, {4, "s", true, {}, {}, 0, true}};
    auto qual = [&](size_t cabe) { auto k = proximo(f, [&](const Pacote &p) { return p.peso() <= cabe; }); return k == f.end() ? 0. : k->t; };
    confere(qual(1000) == 2 && qual(100) == 3 && qual(0) == 0, "o envio pequeno nao espera o grande");
    confere(sobra(f)->t == 1, "com a fila cheia, sai a sequencia mais antiga"); f.erase(f.begin() + 1, f.begin() + 3);
    confere(qual(1000) == 1 && qual(100) == 4, "sem mais nada, vao as sequencias"); f.clear(); f.push_back({5, "m"}); confere(sobra(f)->t == 5, "sem sequencia, sai o mais antigo");

    printf(falhas ? "%d falhas\n" : "pacote: sem a opcao das imagens, nenhuma imagem sai, nem as da fila OK\n", falhas);
    return falhas;
}
