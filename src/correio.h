// O envio ao site. `Correio` e uma conexao: um pedido por vez, e espera a resposta. `Acerto` tira o relogio do site das respostas.
// `Vias` sao tres conexoes para as leituras: quando uma resposta passa do normal, a leitura seguinte sai por outra conexao, sem
// esperar. Um pacote perdido no TCP segura tudo o que vem atras dele naquela conexao por 0,3 s, 0,6 s, 1,2 s..., e o aviso so
// vale ate a onda.
// O WinHTTP e usado no modo assincrono, com o prazo contado aqui: no outro modo o Windows so confere o prazo a cada 4 s, e um limite
// de 2 s prende o envio por ate 4 s em cada fase. Entra: o codigo (ou o nome da sala) e o corpo JSON. Sai: o status de cada envio e a diferenca dos relogios.
#pragma once
#include <windows.h>
#include <winhttp.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#include "versao.h"

static double agora();                               // segundos, de um relogio que nunca anda para tras
static void nucleo_rapido();

// O que o Windows avisa de um pedido, da linha dele para a nossa. Vive ate o aviso de que o pedido fechou: antes disso ele ainda pode ler o corpo
struct Andamento {
    std::mutex tranca; std::condition_variable mudou; int passo = 0; DWORD valor = 0; bool fechado = false;      // passo: 1 terminou, -1 deu erro (`valor`)
    static void CALLBACK aviso(HINTERNET, DWORD_PTR eu, DWORD que, void *info, DWORD n) {
        auto a = (Andamento *)eu; if (!a) return;
        const bool erro = que == WINHTTP_CALLBACK_STATUS_REQUEST_ERROR, fim = que == WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING, leu = que == WINHTTP_CALLBACK_STATUS_READ_COMPLETE;
        if (!erro && !fim && !leu && que != WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE && que != WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE && que != WINHTTP_CALLBACK_STATUS_WRITE_COMPLETE) return;
        std::lock_guard l(a->tranca); if (fim) a->fechado = true; else a->passo = erro ? -1 : 1, a->valor = erro ? ((WINHTTP_ASYNC_RESULT *)info)->dwError : leu ? n : 0;
        a->mudou.notify_all();                       // com a tranca: depois de `fechado`, quem espera destroi isto
    }
    // Espera o passo que `foi` comecou, ate o instante `ate` (agora()). O erro do Windows, ou 0
    DWORD espera(BOOL foi, double ate) {
        if (!foi) return GetLastError();
        std::unique_lock l(tranca); mudou.wait_for(l, std::chrono::microseconds((long long)(std::max(0., ate - agora()) * 1e6)), [&] { return passo != 0; });
        const int p = std::exchange(passo, 0); return !p ? ERROR_WINHTTP_TIMEOUT : p < 0 ? valor : 0;
    }
};

struct Correio {
    struct Amostra { double t, volta, dif; };        // quando chegou (ms daqui), ida e volta sem o tempo do site, e quanto o relogio dele esta a frente
    HINTERNET sessao = nullptr, ligacao = nullptr; std::string endereco; std::wstring caminho; bool seguro = true;
    std::set<std::string> nomes;                     // como o site escreve o nome de cada um
    const std::atomic<bool> *pare = nullptr;         // o filtro esta fechando: larga o envio devagar no meio
    double limite = 1.5;                             // segundos ate a resposta inteira; no registro, que e grande, em cada pedaco
    double volta = 0;                                // ms do ultimo envio, inteiro
    DWORD falha = 0;                                 // o erro do Windows do ultimo envio sem resposta
    std::optional<Amostra> amostra;                  // a do ultimo envio, se a resposta trouxe as horas
    bool nova = true;                                // a conexao ainda vai ser aberta: a ida dela nao mede nada

    Correio() = default; Correio(const Correio &) = delete;
    ~Correio() { fechar(); }
    void fechar() { if (ligacao) WinHttpCloseHandle(ligacao); if (sessao) WinHttpCloseHandle(sessao); ligacao = sessao = nullptr; nova = true; }
    static bool partir(const std::string &url, URL_COMPONENTS &c, wchar_t (&host)[256], wchar_t (&cam)[512]) {
        c = {}; c.dwStructSize = sizeof c; c.lpszHostName = host; c.dwHostNameLength = 255; c.lpszUrlPath = cam; c.dwUrlPathLength = 511;
        return WinHttpCrackUrl(std::wstring(url.begin(), url.end()).c_str(), 0, 0, &c);
    }
    static bool valido(const std::string &url) { URL_COMPONENTS c; wchar_t host[256] = {}, cam[512] = {}; return partir(url, c, host, cam); }
    bool abrir(const std::string &url) {
        if (ligacao && url == endereco) return true;
        fechar(); endereco = url; URL_COMPONENTS c; wchar_t host[256] = {}, cam[512] = {}; if (!partir(url, c, host, cam)) return false;
        seguro = c.nScheme == INTERNET_SCHEME_HTTPS; caminho = cam;
        sessao = WinHttpOpen(L"onda-totem-obs/" VERSAO_TEXTO, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, WINHTTP_FLAG_ASYNC);
        if (sessao && WinHttpSetStatusCallback(sessao, Andamento::aviso, WINHTTP_CALLBACK_FLAG_ALL_COMPLETIONS | WINHTTP_CALLBACK_FLAG_HANDLES, 0) != WINHTTP_INVALID_STATUS_CALLBACK) ligacao = WinHttpConnect(sessao, host, c.nPort, 0);
        return ligacao != nullptr;
    }
    // O status da resposta, ou 0 sem rede. Toda resposta diz quando o site recebeu e quando respondeu (ms do relogio dele): daqui sai
    // a ida e volta sem o tempo que ele gastou, e a diferenca entre os dois relogios supondo a ida igual a volta. `codigo` vai no
    // cabecalho Authorization: e o codigo de quem transmite ou o nome da sala
    int mandar(const std::string &codigo, const std::string &corpo, const wchar_t *onde = nullptr) {
        amostra.reset(); falha = 0; volta = 0;
        HINTERNET r = WinHttpOpenRequest(ligacao, L"POST", onde ? onde : caminho.c_str(), nullptr, nullptr, nullptr, seguro ? WINHTTP_FLAG_SECURE : 0);
        if (!r) return falha = GetLastError(), 0;
        Andamento a; DWORD_PTR eu = (DWORD_PTR)&a; if (!WinHttpSetOption(r, WINHTTP_OPTION_CONTEXT_VALUE, &eu, sizeof eu)) { falha = GetLastError(); WinHttpCloseHandle(r); return 0; }
        std::wstring cab = L"Content-Type: application/json\r\nAuthorization: Bearer " + std::wstring(codigo.begin(), codigo.end());
        const double comecou = agora(), saiu = comecou * 1000; DWORD st = 0, n = sizeof st; std::string texto; int status = 0; char b[512];
        auto prazo = [&] { return (onde ? agora() : comecou) + limite; };
        falha = a.espera(WinHttpSendRequest(r, cab.c_str(), (DWORD)-1, onde ? nullptr : (void *)corpo.data(), onde ? 0 : (DWORD)corpo.size(), (DWORD)corpo.size(), eu), prazo());
        // o registro vai aos poucos (uns 130 KB/s), para nao disputar com a transmissao de quem joga
        for (size_t i = 0; onde && !falha && i < corpo.size() && !(pare && *pare); i += 4096) falha = a.espera(WinHttpWriteData(r, corpo.data() + i, (DWORD)std::min<size_t>(4096, corpo.size() - i), nullptr), prazo()), Sleep(25);
        if (!falha && !(falha = a.espera(WinHttpReceiveResponse(r, nullptr), prazo()))) {
            double voltou = agora() * 1000;
            WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &st, &n, nullptr); status = (int)st;
            while (texto.size() < 4096 && !a.espera(WinHttpReadData(r, b, sizeof b, nullptr), prazo()) && a.valor) texto.append(b, a.valor);
            double recebido = numero(texto, "\"received\""), respondido = numero(texto, "\"time\"");
            if (recebido > 0 && respondido > 0 && !nova) amostra = Amostra{voltou, std::max(0., voltou - saiu - (respondido - recebido)), (recebido - saiu + respondido - voltou) / 2};
        }
        volta = agora() * 1000 - saiu; nova = !status;
        // a resposta traz os nomes como o site os escreve (ate 12, de ate 30 letras): a leitura passa a preferi-los
        if (status == 200) if (size_t i = texto.find("\"names\""); i != std::string::npos && (i = texto.find('[', i)) != std::string::npos) {
            nomes.clear();
            for (size_t f = texto.find(']', i), a; (a = texto.find('"', i)) < f && nomes.size() < 12; ) {
                size_t b = texto.find('"', a + 1); if (b == std::string::npos) break;
                std::string n = texto.substr(a + 1, b - a - 1); if (n.size() < 31 && n.find('\\') == std::string::npos) nomes.insert(n);
                i = b + 1;
            }
        }
        WinHttpCloseHandle(r); { std::unique_lock l(a.tranca); a.mudou.wait(l, [&] { return a.fechado; }); } return status;
    }
    static double numero(const std::string &s, const char *k) { size_t i = s.find(k); return i == std::string::npos || (i = s.find(':', i)) == std::string::npos ? 0 : atof(s.c_str() + i + 1); }
};

// Quanto o relogio do site esta a frente do nosso (ms), e o erro possivel. Uma amostra erra no maximo meia ida e volta, e os dois
// relogios se afastam menos de 0,1 ms por segundo: uma ida e volta de 30 ms medida ha um minuto (erro de 21 ms) vale mais que uma
// de 900 ms medida agora (450 ms). Guarda as de menor erro, e nao as ultimas: com a rede ruim, a hora continua certa.
struct Acerto {
    static constexpr double AFASTA = 1e-4, VALE = 600'000; static constexpr size_t CABEM = 30;
    std::vector<Correio::Amostra> v;
    static double erro(const Correio::Amostra &a, double ms) { return a.volta / 2 + std::max(0., ms - a.t) * AFASTA; }
    void por(const Correio::Amostra &a) {
        std::erase_if(v, [&](auto &k) { return a.t - k.t > VALE; });
        if (auto c = conta(a.t); c && std::abs(a.dif - c->first) > a.volta / 2 + c->second + 20) v.clear();      // alguem mudou a hora de um dos dois
        v.push_back(a);
        if (v.size() > CABEM) v.erase(std::max_element(v.begin(), v.end(), [&](auto &x, auto &y) { return erro(x, a.t) < erro(y, a.t); }));
    }
    // a mediana das tres melhores, e o erro da terceira. Sem tres amostras, nada
    std::optional<std::pair<double, double>> conta(double ms) const {
        std::vector<std::pair<double, double>> m; for (auto &a : v) if (ms - a.t <= VALE) m.push_back({erro(a, ms), a.dif});
        if (m.size() < 3) return std::nullopt;
        std::sort(m.begin(), m.end()); double d[3] = {m[0].second, m[1].second, m[2].second}; std::sort(d, d + 3); return std::pair{d[1], m[2].first};
    }
    double melhor() const { double m = 1e9; for (auto &a : v) m = std::min(m, a.volta); return m; }      // a menor ida e volta que se conhece
};

struct Vias {
    static constexpr int QUANTAS = 3;
    struct Ida { std::string codigo, url, corpo; double saiu = 0, velha = 0; bool leitura = false, reserva = false; };      // `reserva`: saiu com outra atrasada
    struct Volta { Ida ida; int status = 0; double ms = 0; DWORD falha = 0; int via = 0; };

    explicit Vias(std::function<void()> avisar) : avisa(std::move(avisar)) { for (int i = 0; i < QUANTAS; i++) vias[i].linha = std::thread([this, i] { correr(i); }); }
    ~Vias() { { std::lock_guard l(tranca); parar = true; } mudou.notify_all(); for (auto &v : vias) v.linha.join(); }      // o que ja foi entregue a uma via ainda sai

    // Quando passa do normal: duas vezes a menor ida e volta conhecida e mais 100 ms. Numa rede de 25 ms, 150 ms
    double demora() { std::lock_guard l(tranca); return demora_(); }
    // Pode sair outra agora: ha via livre, e o que esta no ar ja passou do normal
    bool cabe(double t) { std::lock_guard l(tranca); int livres = 0; for (auto &v : vias) if (!v.ida) livres++; else if (t - v.ida->saiu < demora_()) return false; return livres > 0; }
    // Segundos ate `cabe` poder mudar sozinho
    double falta(double t) { std::lock_guard l(tranca); double f = 1; for (auto &v : vias) if (v.ida) if (double d = v.ida->saiu + demora_() - t; d > 0) f = std::min(f, d + .001); return f; }
    // Entrega a via livre que tem respondido mais depressa. A que esta parada ha 10 s passa na frente: a conexao dela nao pode esfriar
    void mandar(Ida ida) {
        std::lock_guard l(tranca); Via *q = nullptr; auto conta = [&](const Via &v) { return ida.saiu - v.usada > 10 ? -1. : v.media; };
        for (auto &v : vias) if (v.ida) ida.reserva = true; else if (!q || conta(v) < conta(*q)) q = &v;
        if (q) q->usada = ida.saiu, q->ida = std::move(ida), mudou.notify_all();
    }
    std::vector<Volta> voltaram() { std::lock_guard l(tranca); return std::exchange(prontas, {}); }
    // Espera o que esta no ar, ate `s` segundos, e esquece as respostas: a sala mudou, ou a leitura acabou
    void esvaziar(double s) { std::unique_lock l(tranca); mudou.wait_for(l, std::chrono::milliseconds((int)(s * 1000)), [&] { for (auto &v : vias) if (v.ida) return false; return true; }); prontas.clear(); }
    std::optional<std::pair<double, double>> relogio(double t) { std::lock_guard l(tranca); return acerto.conta(t * 1000); }
    std::set<std::string> nomes() { std::lock_guard l(tranca); return sabidos; }

private:
    struct Via { Correio c; std::thread linha; std::optional<Ida> ida; double usada = -1e9, media = 0; int feitas = 0; };
    double demora_() const { return std::clamp(.1 + 2 * acerto.melhor() / 1000, .12, .5); }
    void correr(int i) {
        nucleo_rapido(); Via &v = vias[i]; std::unique_lock l(tranca);
        while (true) {
            mudou.wait(l, [&] { return parar || v.ida; }); if (!v.ida) return;
            Volta r; r.ida = *v.ida; r.via = i; l.unlock();
            r.status = v.c.abrir(r.ida.url) ? v.c.mandar(r.ida.codigo, r.ida.corpo) : 0; r.falha = v.c.falha; r.ms = (agora() - r.ida.saiu) * 1000; l.lock();
            if (v.c.amostra) acerto.por(*v.c.amostra);
            if (r.status == 200) sabidos = v.c.nomes;
            v.media = v.feitas++ ? v.media * .7 + r.ms * .3 : r.ms; double outra = 1e9; for (auto &k : vias) if (&k != &v && k.feitas) outra = std::min(outra, k.media);
            // So esta conexao vai mal: abre outra, que sai por outra porta e pode ir por outro caminho
            if (v.feitas > 3 && v.media > 3 * outra + 200) v.c.fechar(), v.feitas = 0, v.media = outra;
            v.ida.reset(); prontas.push_back(std::move(r)); l.unlock(); mudou.notify_all(); avisa(); l.lock();
        }
    }
    std::function<void()> avisa; std::mutex tranca; std::condition_variable mudou; std::vector<Volta> prontas; std::set<std::string> sabidos; Acerto acerto; bool parar = false; Via vias[QUANTAS];
};
