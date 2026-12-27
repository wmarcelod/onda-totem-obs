// Prova, sem video, quando o lugar vale (Painel::confirmado): o minimapa sozinho nao basta. Sai "ok", ou a linha do caso que falhou.
#include "onda.h"
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <random>

static int falhas = 0;
#define CASO(c) do { if (!(c)) printf("falhou na linha %d: %s\n", __LINE__, #c), falhas++; } while (0)

static const Casa SALA{34022, 31683, 15}, HUNT{34069, 31679, 14};
static Mapa mapa;

// uma leitura em t, no lugar c; lado: a onda que apareceu neste quadro, -1 sem onda
static Leitura leitura(double t, const Casa &c, bool certo, int achado, int lado = -1) {
    Leitura r; r.t = t; r.eu = c; r.certo = certo; r.achado = achado; if (lado >= 0) r.onda = Onda{t, lado, 8}; return r;
}

// a hunt: uma onda a cada 6 s desde 0, e a do norte nas horas multiplas de 24
static Painel hunt() { Painel p; for (int k = 0; k < 6; k++) p.somar(leitura(k * 6., HUNT, true, 1, k % 4), mapa); return p; }

int main() {
    {   // na hunt a hora sai com a segunda onda, como antes
        Painel p; p.somar(leitura(0, HUNT, true, 1, 0), mapa); CASO(!p.proxima(1)); p.somar(leitura(6, HUNT, true, 1, 1), mapa);
        auto o = p.proxima(7); CASO(o && std::abs(o->t - 12) < .01 && o->lado == 2);
    }
    {   // sala parecida, 20 minutos depois da hunt: nada sai, por mais que o tempo passe
        Painel p = hunt(); for (double t = 1230; t < 1900; t += .5) { p.somar(leitura(t, SALA, false, 2), mapa); CASO(!p.proxima(t)); CASO(p.corpo(t, mapa, 0, 5, "x").empty()); }
        // de volta a hunt o chao confirma, e a hora de antes ainda vale
        p.somar(leitura(1901, HUNT, true, 3), mapa); auto o = p.proxima(1901); CASO(o && std::abs(std::remainder(o->t - o->lado * 6, 24)) < .01);
    }
    {   // os claroes de 27/12 no boss, todos do lado norte: nao confirmam e nao estragam a hora
        Painel p = hunt(); for (double t : {1851.29, 1894.04, 1898.24, 1904.69, 1914.34, 1916.54, 1920.69, 1982.74, 1985.79}) { p.somar(leitura(t, SALA, false, 2, 0), mapa); CASO(!p.proxima(t)); }
        p.somar(leitura(2000, HUNT, true, 3), mapa); auto o = p.proxima(2000); CASO(o && std::abs(std::remainder(o->t - o->lado * 6, 24)) < .01);
    }
    {   // lugar de verdade, mas so o minimapa o mostra: duas ondas na hora conhecida confirmam
        Painel p = hunt(); p.somar(leitura(1200.1, SALA, false, 2, 2), mapa); CASO(!p.proxima(1200.2)); p.somar(leitura(1206.1, SALA, false, 2, 3), mapa); CASO(!p.proxima(1206.2));
        p.somar(leitura(1212.1, SALA, false, 2, 2), mapa); CASO(!p.proxima(1212.2));
        Painel q = hunt(); q.somar(leitura(1200.1, SALA, false, 2, 0), mapa); CASO(!q.proxima(1200.2)); q.somar(leitura(1206.1, SALA, false, 2, 1), mapa); CASO(q.proxima(1206.2).has_value());
        q.somar(leitura(1300, SALA, false, 2), mapa); CASO(q.proxima(1300).has_value());               // e continua valendo ali
        q.somar(leitura(1400, SALA, false, 3), mapa); CASO(!q.proxima(1400));                          // achado de novo do zero: em duvida outra vez
    }
    {   // sem hora conhecida: tres ondas que concordem
        Painel p; p.somar(leitura(0, SALA, false, 1, 0), mapa); p.somar(leitura(6, SALA, false, 1, 1), mapa); CASO(!p.proxima(6.1)); p.somar(leitura(12, SALA, false, 1, 2), mapa); CASO(p.proxima(12.1).has_value());
    }
    {   // a onda vista entre achar o lugar e o chao confirmar nao se perde
        Painel p; p.somar(leitura(0, HUNT, false, 1, 0), mapa); p.somar(leitura(.5, HUNT, true, 1), mapa); p.somar(leitura(6, HUNT, true, 1, 1), mapa); CASO(p.proxima(6.1).has_value());
    }
    // quantas vezes 9 claroes ao acaso, em 3 minutos, confirmam o lugar errado
    std::mt19937 g(7); std::uniform_real_distribution<double> u(0, 180); int com = 0, sem = 0; const int N = 4000;
    for (int k = 0; k < N; k++) {
        std::vector<double> v(9); for (auto &t : v) t = 1800 + u(g); std::sort(v.begin(), v.end());
        Painel p = hunt(), q; double antes = 0;
        for (double t : v) if (t - antes > 2) antes = t, p.somar(leitura(t, SALA, false, 2, 0), mapa), q.somar(leitura(t, SALA, false, 2, 0), mapa);
        com += p.confirmado(); sem += q.confirmado();
    }
    printf("9 claroes ao acaso confirmam o lugar errado: %.1f%% com a hora conhecida, %.1f%% sem ela\n", 100. * com / N, 100. * sem / N);
    if (!falhas) puts("ok");
    return falhas;
}
