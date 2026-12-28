// Confere o envio (correio.h) contra um servidor local que atrasa ou engole os pedidos de uma conexao.
//   g++ -std=c++20 -O2 -Wall -static testar_correio.cpp -lwinhttp -lws2_32 -lwinmm -o testar_correio.exe
#include <winsock2.h>
#include <windows.h>
#include <mmsystem.h>
#include "correio.h"
#include <cstdio>
#include <map>
static double agora() { static LARGE_INTEGER f = [] { LARGE_INTEGER x; QueryPerformanceFrequency(&x); return x; }(); LARGE_INTEGER c; QueryPerformanceCounter(&c); return double(c.QuadPart) / f.QuadPart; }
static void nucleo_rapido() {}
static int erros = 0;
static void confere(bool ok, const char *o, double v = 0) { printf("%s  %s (%.1f)\n", ok ? "ok   " : "FALHA", o, v); if (!ok) erros++; }

// Responde 200 com as horas `frente` ms adiante. `atraso(conexao, pedido)`: ms ate responder, ou -1 para nunca
struct Servidor {
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0); int porta = 0; std::function<int(int, int)> atraso = [](int, int) { return 5; }; double frente = 7000;
    std::mutex t; std::vector<std::pair<double, int>> chegou; std::atomic<int> conexoes{0}, abertas{0};
    Servidor() {
        sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); int n = sizeof a; bind(s, (sockaddr *)&a, n); listen(s, 20); getsockname(s, (sockaddr *)&a, &n); porta = ntohs(a.sin_port);
        std::thread([this] { for (SOCKET c; (c = accept(s, nullptr, nullptr)) != INVALID_SOCKET;) std::thread([this, c, k = conexoes++] { atende(c, k); }).detach(); }).detach();
    }
    void atende(SOCKET c, int k) {
        std::string b; char q[4096]; int pedido = 0;
        while (true) {
            size_t f; while ((f = b.find("\r\n\r\n")) == std::string::npos || b.size() < f + 4 + (size_t)atoi(b.c_str() + b.find("Length:") + 7)) { int n = recv(c, q, sizeof q, 0); if (n <= 0) { closesocket(c); return; } b.append(q, n); }
            const double r = agora() * 1000 + frente; { std::lock_guard l(t); chegou.push_back({agora(), k}); } b.clear(); const int d = atraso(k, pedido++); if (d < 0) { while (recv(c, q, sizeof q, 0) > 0); closesocket(c); return; } Sleep(d);
            char j[200], o[400]; snprintf(j, sizeof j, "{\"received\":%.1f,\"time\":%.1f,\"names\":[\"Ana\"]}", r + d / 2., r + d / 2.); send(c, o, snprintf(o, sizeof o, "HTTP/1.1 200 OK\r\nContent-Length: %d\r\n\r\n%s", (int)strlen(j), j), 0);
        }
    }
};
// `s` segundos mandando uma leitura a cada 90 ms, como o carteiro. Volta: envios, perdidos, reservas e o maior intervalo entre duas chegadas ao servidor
struct Conta { int idas = 0, perdidos = 0, reservas = 0; double vao = 0; };
static Conta rodar(Vias &v, Servidor &s, double quanto) {
    Conta c; std::string url = "http://127.0.0.1:" + std::to_string(s.porta) + "/publish"; { std::lock_guard l(s.t); s.chegou.clear(); } double fim = agora() + quanto, ultima = -1;
    for (double t; (t = agora()) < fim; Sleep(3)) {
        for (auto &r : v.voltaram()) c.perdidos += !r.status, c.reservas += r.ida.reserva;
        if (t - ultima >= .09 && v.cabe(t)) v.mandar({"sala", url, "{\"a\":1}", t, 0, true}), ultima = t, c.idas++;
    }
    std::lock_guard l(s.t); for (size_t i = 1; i < s.chegou.size(); i++) c.vao = std::max(c.vao, s.chegou[i].first - s.chegou[i - 1].first);
    return c;
}
int main() {
    WSADATA w; WSAStartup(MAKEWORD(2, 2), &w); timeBeginPeriod(1);
    {   // o relogio
        Acerto a; a.por({1000, 30, 500}); a.por({1100, 34, 502}); confere(!a.conta(1200), "duas amostras nao bastam"); a.por({1200, 32, 499}); confere(a.conta(1200) && std::abs(a.conta(1200)->first - 500) < 1, "tres amostras: 500 ms na frente", a.conta(1200)->first);
        for (int i = 0; i < 200; i++) a.por({2000. + i * 400, 900. + i % 7 * 300, 500 + (i % 2 ? 400. : -380.)});
        auto k = a.conta(82000); confere(k && std::abs(k->first - 500) < 3 && k->second < 30, "80 s de idas e voltas de 0,9 a 2,7 s nao mudam a hora", k->first);
        a.por({83000, 40, 5500}); confere(!a.conta(83000), "a hora do site mudou 5 s: recomeca"); a.por({83100, 40, 5501}); a.por({83200, 40, 5499}); confere(a.conta(83200) && std::abs(a.conta(83200)->first - 5500) < 1, "e acerta de novo", a.conta(83200)->first);
        confere(!a.conta(83200 + 601000), "dez minutos sem resposta: nada");
    }
    {   // rede boa: uma ida por vez, sem reserva
        Servidor s; s.atraso = [](int, int) { return 20; }; Vias v([] {}); rodar(v, s, 1.5); auto c = rodar(v, s, 4);
        confere(c.reservas <= 2 && !c.perdidos, "20 ms por resposta: quase nada sai como reserva", c.reservas); confere(c.vao < .16, "maior intervalo no servidor, ms", c.vao * 1000); confere(v.nomes().count("Ana"), "os nomes chegam"); auto k = v.relogio(agora()); confere(k && std::abs(k->first - 7000) < 12, "o relogio do site", k ? k->first : -1);
    }
    {   // uma conexao para de responder de repente
        Servidor s; std::atomic<bool> ruim{false}; s.atraso = [&](int k, int) { return ruim && k == 0 ? -1 : 20; }; Vias v([] {}); rodar(v, s, 2); ruim = true; auto c = rodar(v, s, 6);
        confere(c.vao < .3, "uma conexao morta: maior intervalo no servidor, ms", c.vao * 1000); confere(c.perdidos <= 2, "envios perdidos", c.perdidos); confere(c.idas > 50, "envios em 6 s", c.idas);
    }
    {   // todas seguram uma resposta em cada seis por 0,3 a 1,2 s, como a retransmissao do TCP
        Servidor s; std::mutex m; int n = 0; s.atraso = [&](int, int) { std::lock_guard l(m); n++; return n % 6 ? 20 : n % 12 ? 300 : 1200; }; Vias v([] {}); rodar(v, s, 2); auto c = rodar(v, s, 8);
        confere(c.vao < .35, "uma em seis atrasada: maior intervalo no servidor, ms", c.vao * 1000); confere(!c.perdidos, "nada perdido", c.perdidos); confere(c.reservas > 3, "reservas usadas", c.reservas);
    }
    {   // ninguem responde, e volta
        Servidor s; std::atomic<bool> ruim{false}; s.atraso = [&](int, int) { return ruim ? -1 : 20; }; Vias v([] {}); rodar(v, s, 1); ruim = true; auto c = rodar(v, s, 3); confere(c.perdidos >= 3, "sem resposta nenhuma: os tres se perdem", c.perdidos); ruim = false; Sleep(1600); v.voltaram(); double t = agora(); c = rodar(v, s, 1.5);
        std::lock_guard l(s.t); confere(!s.chegou.empty() && s.chegou[0].first - t < .1 && !c.perdidos, "a rede volta: a leitura seguinte sai na hora, ms", s.chegou.empty() ? -1 : (s.chegou[0].first - t) * 1000);
    }
    {   // fechar com um envio preso nao demora mais que o limite
        Servidor s; s.atraso = [](int, int) { return -1; }; double t; { Vias v([] {}); v.mandar({"sala", "http://127.0.0.1:" + std::to_string(s.porta) + "/publish", "{}", agora()}); Sleep(50); t = agora(); } confere(agora() - t < 2, "fechar com um envio preso, s", agora() - t);
    }
    printf(erros ? "%d falhas\n" : "tudo certo\n", erros); return erros != 0;
}
