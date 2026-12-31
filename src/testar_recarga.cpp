// Testa recarga.cpp sem o OBS. Sem argumentos, com barras desenhadas aqui a partir dos icones do jogo:
//   cl /nologo /std:c++20 /O2 /EHsc /MT /utf-8 testar_recarga.cpp recarga.cpp avisos.cpp
// Sai com 0 se tudo estiver certo. Com argumentos, le um video e diz o que mudou e quando:
//   ffmpeg -i VIDEO -vf fps=10 -f rawvideo -pix_fmt bgra - | testar_recarga LARGURA ALTURA 10 ABAIXO [INICIO]
// ABAIXO: a linha onde acaba a janela do jogo. INICIO: a hora do primeiro quadro (s).
#include "recarga.h"
#include "recarga_modelos.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <io.h>

static int falhas = 0;
static void confere(bool certo, const char *o_que) { if (!certo) { printf("ERRADO: %s\n", o_que); falhas++; } }

struct Tela {
    int w = 1000, h = 700, x = 120, y = 600; std::vector<uint8_t> b; double t = 100; Recarga r; bool parcial = true;
    Tela() { limpa(); }
    void limpa() { b.assign((size_t)w * h * 4, 0); unsigned s = 7; for (size_t i = 0; i < b.size(); i++) s = s * 1103515245 + 12345, b[i] = (uint8_t)(50 + (s >> 16) % 12); }
    void icone(const char *hexa, int cx, int cy, double brilho = 1) {
        auto d = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
        for (int j = 0; j < ICONE_A; j++) for (int i = 0; i < ICONE_L; i++) for (int k = 0; k < 3; k++) { const char *p = hexa + (((size_t)j * ICONE_L + i) * 3 + k) * 2; b[((size_t)(cy + 1 + j) * w + cx + 1 + i) * 4 + k] = (uint8_t)((d(p[0]) * 16 + d(p[1])) * brilho); }
    }
    // magias: 'G' o Gran Sio, 's' o Sio, 'x' outra (aqui, um icone de grupo). falta: segundos ate o Gran Sio voltar
    // px: a largura da linha branca, em vez da que `falta` da
    void barra(const std::string &magias, double falta = 0, int px = -1) {
        limpa(); for (int k = 0; k < 10; k++) icone(GRUPOS[k], x + k * 25, y, k % 3 ? .35 : 1);
        for (size_t k = 0; k < magias.size(); k++) {
            const int cx = x + 255 + (int)k * 25; icone(magias[k] == 'G' ? GRAN_SIO : magias[k] == 's' ? SIO : GRUPOS[(k + 3) % 10], cx, y);
            const int l = magias[k] == 'G' ? px < 0 ? (int)std::lround(falta / 4.2) : px : 7; for (int i = 0; i < l; i++) for (int j = 20; j < 22; j++) for (int c = 0; c < 3; c++) b[((size_t)(y + j) * w + cx + i) * 4 + c] = 240;
        }
    }
    void olha() { const bool tudo = !parcial || r.quer_inteiro(t); r.ver({b.data(), w, h, w * 4}, t, tudo, h / 2); t += .1; }
    double falta() { auto v = r.volta(t); return v ? *v - t : NAN; }
};

static void sinteticos() {
    { // o caso comum, com o Sio indo e vindo e o Gran Sio mudando de casa
        Tela a; for (int i = 0; i < 100; i++) a.barra(i % 10 < 6 ? "xs" : "x"), a.olha();
        confere(std::isnan(a.falta()), "so com o Sio, nada e dito");
        const double usou = a.t; const char *ordem[] = {"xsG", "Gx", "sG", "xxG", "sxGx", "G"};
        a.barra("xsG", 60); a.olha(); confere(std::isnan(a.falta()), "um quadro so nao basta");
        for (int i = 1; i < 598; i++) {
            a.barra(ordem[i / 7 % 6], usou + 60 - a.t); a.olha();
            if (i > 1 && std::abs(a.r.volta(a.t).value_or(0) - usou - 60) > .15) { confere(false, "a conta e de 60 s desde o uso"); break; }
        }
        confere(a.falta() > 0, "antes da hora, ainda em recarga");
        for (int i = 0; i < 12; i++) a.barra(i % 2 ? "xs" : "s"), a.olha();
        confere(a.falta() <= 0 && std::abs(*a.r.volta(a.t) - usou - 60) < .4, "voltou quando o icone saiu");
        for (int i = 0; i < 300; i++) a.barra(i % 10 < 6 ? "sx" : "x"), a.olha();
        confere(a.falta() < -20, "continua pronto, e o Sio nao muda isso");
        const double outro = a.t; for (int i = 0; i < 5; i++) a.barra("sG", 60), a.olha();
        confere(std::abs(*a.r.volta(a.t) - outro - 60) < .15, "o uso seguinte");
    }
    { // comecou a olhar no meio da recarga
        Tela a; for (int i = 0; i < 20; i++) a.barra("Gx", 25), a.olha();
        confere(std::abs(a.falta() - 25) < 6, "no meio da recarga vale a linha branca");
        for (int i = 0; i < 10; i++) a.barra("x"), a.olha();
        confere(a.falta() > 10, "o icone sumiu longe da hora: vale a conta");
    }
    { // tampada por outra janela no fim de uma recarga e no comeco de outra
        Tela a; const double usou = a.t; for (int i = 0; i < 500; i++) a.barra("xG", usou + 60 - a.t), a.olha();
        for (int i = 0; i < 250; i++) a.limpa(), a.olha();
        confere(a.falta() < 0, "tampada, a conta segue pelo relogio");
        for (int i = 0; i < 150; i++) a.barra("G", 40), a.olha();
        confere(std::abs(a.falta() - 40) < 7, "outro uso, visto so no meio");
        for (int i = 0; i < 1000; i++) a.limpa(), a.olha();
        confere(std::isnan(a.falta()), "tempo demais sem a barra: nada e dito");
    }
    { // a recarga adiantada: o icone sai 4 s antes
        Tela a; const double usou = a.t; for (int i = 0; i < 560; i++) a.barra("xG", std::max(0., usou + 56 - a.t)), a.olha();
        for (int i = 0; i < 8; i++) a.barra("x"), a.olha();
        confere(a.falta() <= 0 && std::abs(*a.r.volta(a.t) - usou - 56) < .3, "adiantada: voltou quando o icone saiu");
    }
    { // a linha branca 1 px mais curta que o normal, como em 31/12/2026, e o icone 0,4 s a mais na barra: a hora do uso nao muda
        Tela a; for (int i = 0; i < 20; i++) a.barra("s"), a.olha();
        const double usou = a.t; int mudou = 0; double antes = 0;
        for (int i = 0; i < 604; i++) {
            a.barra(i % 10 < 6 ? "sG" : "G", 0, std::max(0, (int)std::lround((usou + 58 - a.t) / 4.2) - 1)); a.olha();
            const double v = a.r.volta(a.t).value_or(0); if (v != antes) mudou++, antes = v;
        }
        confere(mudou == 1 && std::abs(antes - usou - 60) < .15, "a linha curta por 1 px nao mexe na hora");
        for (int i = 0; i < 8; i++) a.barra("s"), a.olha();
        confere(std::abs(*a.r.volta(a.t) - usou - 60) < .5, "voltou uma vez so");
    }
    { // comecou a olhar no meio, e a linha diz menos do que falta: a hora vai para a frente em saltos, sem alternar entre pronto e 1 s
        Tela a; const double fim = a.t + 30; int mudou = 0, passou = 0; double antes = 0;
        for (int i = 0; i < 300; i++) {
            a.barra("Gx", 0, std::max(0, (int)((fim - a.t) / 4.2) - 1)); a.olha();
            const double v = a.r.volta(a.t).value_or(0); if (v != antes) mudou++, antes = v;
            passou += v && a.t - v > 1.2;
        }
        confere(mudou <= 5 && !passou && std::abs(antes - fim) < 3, "a hora anda em saltos");
        for (int i = 0; i < 8; i++) a.barra("x"), a.olha();
        confere(a.falta() <= 0 && std::abs(*a.r.volta(a.t) - fim) < 1.3, "voltou quando o icone saiu, vindo do meio");
    }
    { // comecou a olhar 10 s depois do uso: 60 s contados de agora passariam da hora
        Tela a; const double usou = a.t - 10; for (int i = 0; i < 30; i++) a.barra("Gx", 0, (int)((usou + 60 - a.t) / 4.2)), a.olha();
        confere(std::abs(*a.r.volta(a.t) - usou - 60) < 4.5, "sem ver o uso, vale a linha desde o comeco");
    }
    { // a captura muda de tamanho, e a barra de lugar
        Tela a; for (int i = 0; i < 20; i++) a.barra("G", 60), a.olha();
        a.w = 900; a.h = 640; a.x = 40; a.y = 560; for (int i = 0; i < 20; i++) a.barra("G", 58), a.olha();
        confere(std::abs(a.falta() - 56) < 2 && (a.r.areas()[0] == std::array<int, 4>{40, 560, 655, 23}), "achou a barra no lugar novo");
        a.w = 640; a.h = 420; a.x = 20; a.y = 390; for (int i = 0; i < 20; i++) a.barra("G", 54), a.olha();
        confere(a.r.areas()[0][1] == 390, "a barra perto do fim da imagem");
    }
    { // sem barra: procura cada vez menos
        Tela a; int n = 0; for (int i = 0; i < 6000; i++) n += a.r.quer_inteiro(a.t), a.olha();
        confere(n >= 13 && n <= 17 && a.r.areas().empty() && std::isnan(a.falta()), "sem a barra, 6 procuras em um minuto e depois uma por minuto");
    }
}

int main(int c, char **v) {
    if (c < 5) { sinteticos(); printf(falhas ? "%d erros\n" : "recarga: tudo certo\n", falhas); return falhas != 0; }
    const int w = atoi(v[1]), h = atoi(v[2]), abaixo = atoi(v[4]); const double fps = atof(v[3]), t0 = c > 5 ? atof(v[5]) : 0; _setmode(0, _O_BINARY);
    std::vector<uint8_t> b((size_t)w * h * 4); Recarga r; long n = 0; double gasto = 0, pior = 0;
    for (; fread(b.data(), 1, b.size(), stdin) == b.size(); n++) {
        const auto a = std::chrono::steady_clock::now(); const double t = t0 + n / fps; r.ver({b.data(), w, h, w * 4}, t, true, abaixo);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count(); gasto += ms; pior = std::max(pior, ms);
        if (!r.relato.empty()) { printf("%.2f %s", t, r.relato.c_str()); r.relato.clear(); fflush(stdout); }
    }
    auto a = r.areas(); printf("%ld quadros, %.2f ms por quadro, pior %.0f ms; %s; barra em %d,%d\n", n, gasto / (n ? n : 1), pior, r.estado(t0 + n / fps).c_str(), a.empty() ? -1 : a[0][0], a.empty() ? -1 : a[0][1]);
}
