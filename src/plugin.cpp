// Filtro do OBS: le a captura do jogo e manda para o site quem vai tomar o dano da onda do totem. So olha a imagem que o OBS
// ja tem; nao abre o jogo, nao guarda nem manda video.
#define NOMINMAX
#include <windows.h>
#include <winhttp.h>
#include <sapi.h>
#include <atomic>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <random>
#include <set>
#include <thread>
#include "nucleo.h"
#include "versao.h"
#include "avisos.h"
#include "onda.h"

static const char *SITE = "https://totem.marcelod.com.br/publish";
static const uint64_t CADA_NS = 50'000'000;          // um quadro a cada 50 ms
static const double RITMO = .25, BATIDA = 1, VELHA = 2, PRONTO = 1.5;      // segundos: olha, repete sem mudanca, leitura velha nao sai, e parou de digitar
static double agora() { return os_gettime_ns() / 1e9; }

// ------------------------------------------------------------------ correio: um pedido por vez, sem pressa e sem travar ninguem
struct Correio {
    HINTERNET sessao = nullptr, ligacao = nullptr; std::string endereco; std::wstring caminho; bool seguro = true;
    struct Amostra { double t, volta, dif; }; std::deque<Amostra> amostras;
    std::set<std::string> nomes;                     // como o site escreve o nome de cada um

    ~Correio() { fechar(); }
    void fechar() { if (ligacao) WinHttpCloseHandle(ligacao); if (sessao) WinHttpCloseHandle(sessao); ligacao = sessao = nullptr; }
    bool abrir(const std::string &url) {
        if (ligacao && url == endereco) return true;
        fechar(); endereco = url; amostras.clear();
        std::wstring u(url.begin(), url.end()); wchar_t host[256] = {}, cam[512] = {};
        URL_COMPONENTS c{}; c.dwStructSize = sizeof c; c.lpszHostName = host; c.dwHostNameLength = 255; c.lpszUrlPath = cam; c.dwUrlPathLength = 511;
        if (!WinHttpCrackUrl(u.c_str(), 0, 0, &c)) return false;
        seguro = c.nScheme == INTERNET_SCHEME_HTTPS; caminho = cam;
        sessao = WinHttpOpen(L"onda-totem-obs/" VERSAO_TEXTO, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
        if (sessao) WinHttpSetTimeouts(sessao, 2000, 2000, 2000, 2000), ligacao = WinHttpConnect(sessao, host, c.nPort, 0);
        return ligacao != nullptr;
    }
    // o status da resposta, ou 0 sem rede. Toda resposta tambem acerta o relogio
    int mandar(const std::string &codigo, const std::string &corpo) {
        HINTERNET r = WinHttpOpenRequest(ligacao, L"POST", caminho.c_str(), nullptr, nullptr, nullptr, seguro ? WINHTTP_FLAG_SECURE : 0);
        if (!r) return 0;
        std::wstring cab = L"Content-Type: application/json\r\nAuthorization: Bearer " + std::wstring(codigo.begin(), codigo.end());
        double saiu = agora() * 1000; DWORD st = 0, n = sizeof st; std::string texto; int status = 0;
        if (WinHttpSendRequest(r, cab.c_str(), (DWORD)-1, (void *)corpo.data(), (DWORD)corpo.size(), (DWORD)corpo.size(), 0) && WinHttpReceiveResponse(r, nullptr)) {
            double voltou = agora() * 1000;
            WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &st, &n, nullptr); status = (int)st;
            char b[512]; DWORD lido = 0; while (texto.size() < 4096 && WinHttpReadData(r, b, sizeof b, &lido) && lido) texto.append(b, lido);
            double recebido = numero(texto, "\"received\""), respondido = numero(texto, "\"time\"");
            if (recebido > 0 && respondido > 0) {
                amostras.push_back({voltou, std::max(0., voltou - saiu - (respondido - recebido)), (recebido - saiu + respondido - voltou) / 2});
                if (amostras.size() > 60) amostras.pop_front();
            }
        }
        if (status == 200) if (size_t i = texto.find("\"names\""); i != std::string::npos && (i = texto.find('[', i)) != std::string::npos) {
            nomes.clear();
            for (size_t f = texto.find(']', i), a; (a = texto.find('"', i)) < f && nomes.size() < 12; ) {
                size_t b = texto.find('"', a + 1); if (b == std::string::npos) break;
                std::string n = texto.substr(a + 1, b - a - 1); if (n.size() < 31 && n.find('\\') == std::string::npos) nomes.insert(n);
                i = b + 1;
            }
        }
        WinHttpCloseHandle(r); return status;
    }
    static double numero(const std::string &s, const char *k) { size_t i = s.find(k); return i == std::string::npos || (i = s.find(':', i)) == std::string::npos ? 0 : atof(s.c_str() + i + 1); }
    // quanto o relogio do site esta a frente do nosso (ms) e o erro possivel: a mediana das tres idas e voltas mais curtas
    std::optional<std::pair<double, double>> relogio() const {
        std::vector<std::pair<double, double>> v; double t = agora() * 1000;
        for (auto &a : amostras) if (t - a.t < 45000) v.push_back({a.volta, a.dif});
        if (v.size() < 4) return std::nullopt;       // a primeira paga a abertura da conexao
        std::sort(v.begin(), v.end()); double d[3] = {v[0].second, v[1].second, v[2].second}; std::sort(d, d + 3);
        return std::pair{d[1], v[2].first / 2};
    }
};

// ------------------------------------------------------------------ voz: a do Windows, na saida de som padrao deste computador
struct AvisoDito { const char *chave, *opcao; const wchar_t *fala; };
static const AvisoDito DITOS[AVISOS] = {{"sem_amuleto", "Avisar quando acabar o amuleto", L"Acabou o amuleto"}, {"sem_anel", "Avisar quando acabar o anel", L"Acabou o anel"},
                                        {"sem_boost", "Avisar quando estiver sem boost de XP", L"Sem boost de X P"}};
struct Voz {
    std::mutex tranca; std::condition_variable chegou; std::deque<std::wstring> fila; bool sair = false; std::thread quem{[this] { falar(); }};
    ~Voz() { { std::lock_guard l(tranca); sair = true; } chegou.notify_all(); quem.join(); }
    void diga(const wchar_t *f) { { std::lock_guard l(tranca); if (fila.size() < 4) fila.push_back(f); } chegou.notify_all(); }
    void falar() {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED); ISpVoice *v = nullptr;
        for (std::unique_lock l(tranca);;) {
            chegou.wait(l, [&] { return sair || !fila.empty(); }); if (sair) break;
            std::wstring f = L"<lang langid=\"416\">" + fila.front() + L"</lang>"; fila.pop_front(); l.unlock();      // em portugues, se houver essa voz
            HRESULT e = v ? S_OK : CoCreateInstance(__uuidof(SpVoice), nullptr, CLSCTX_ALL, __uuidof(ISpVoice), (void **)&v);
            if (SUCCEEDED(e)) e = v->Speak(f.c_str(), SPF_ASYNC | SPF_IS_XML, nullptr);
            if (FAILED(e)) blog(LOG_AVISO, "[onda-totem] a voz do Windows falhou: %08lx", (unsigned long)e);
            else while (v->WaitUntilDone(100) == S_FALSE && !sair) ;
            l.lock();
        }
        if (v) v->Speak(nullptr, SPF_PURGEBEFORESPEAK, nullptr), v->Release();
        CoUninitialize();
    }
};

// ------------------------------------------------------------------ o filtro
struct Filtro {
    obs_source_t *fonte;
    gs_texrender_t *desenho = nullptr; gs_stagesurf_t *copia = nullptr; uint32_t w = 0, h = 0; bool esperando = false; uint64_t ultimo = 0, t_copia = 0;
    std::mutex tranca; std::condition_variable chegou; std::vector<uint8_t> novo; int nw = 0, nh = 0; double nt = 0; bool tem = false; std::atomic<bool> sair{false};
    std::vector<RECT> partes;                        // depois de achadas, so a janela do jogo, o minimapa e o que os avisos olham sao copiados
    bool quer_tudo = false, veio_tudo = false; std::atomic<bool> diz[AVISOS]; Voz voz;
    std::mutex t_foto; std::optional<Painel> foto; std::set<std::string> nomes; std::string estado_leitura = "aguardando a imagem", estado_avisos, estado_site, codigo, endereco, pagina; double mudou = -1e9;      // `mudou`: a hora da ultima tecla no nome ou no codigo
    std::atomic<double> perto_em{-1e9};              // quando leu um totem por perto pela ultima vez
    Mapa mapa; std::thread leitor, carteiro;

    explicit Filtro(obs_source_t *f) : fonte(f), leitor([this] { ler(); }), carteiro([this] { entregar(); }) {}
    ~Filtro() {
        { std::lock_guard l(tranca); sair = true; } chegou.notify_all(); leitor.join(); carteiro.join();
        obs_enter_graphics(); gs_texrender_destroy(desenho); gs_stagesurface_destroy(copia); obs_leave_graphics();
    }

    // na thread de video do OBS: pede a copia num quadro e pega no seguinte, para nao esperar a placa
    void quadro() {
        obs_source_t *alvo = obs_filter_get_target(fonte);
        if (!alvo) return;
        if (esperando && os_gettime_ns() - t_copia > 8'000'000) { esperando = false; pegar(); }
        uint64_t t = os_gettime_ns(); if (esperando || t - ultimo < CADA_NS - 4'000'000) return;
        ultimo = t;
        uint32_t aw = obs_source_get_base_width(alvo), ah = obs_source_get_base_height(alvo);
        if (aw < 600 || ah < 400 || aw > 7680 || ah > 4320) return;
        if (aw != w || ah != h || !copia) {
            gs_stagesurface_destroy(copia); copia = gs_stagesurface_create(aw, ah, COR_BGRA); w = aw; h = ah;
            if (!desenho) desenho = gs_texrender_create(COR_BGRA, SEM_PROFUNDIDADE);
        }
        if (!copia || !desenho) return;
        gs_texrender_reset(desenho); gs_blend_state_push(); gs_blend_function(MISTURA_UM, MISTURA_ZERO);
        if (gs_texrender_begin(desenho, w, h)) {
            vec4 preto{}; gs_clear(LIMPA_COR, &preto, 0, 0); gs_ortho(0, (float)w, 0, (float)h, -100, 100);
            obs_source_video_render(alvo); gs_texrender_end(desenho);
            gs_stage_texture(copia, gs_texrender_get_texture(desenho)); esperando = true; t_copia = t;
        }
        gs_blend_state_pop();
    }
    void pegar() {
        std::unique_lock l(tranca, std::try_to_lock); if (!l) return;     // a leitura esta trocando de quadro: fica para o proximo
        uint8_t *p; uint32_t passo; if (!gs_stagesurface_map(copia, &p, &passo)) return;
        size_t cabe = (size_t)w * h * 4; bool tudo = quer_tudo || partes.empty() || novo.size() != cabe || nw != (int)w; if (novo.size() != cabe) novo.resize(cabe);
        std::vector<RECT> v = tudo ? std::vector<RECT>{{0, 0, (LONG)w, (LONG)h}} : partes;
        for (auto &r : v) for (LONG y = r.top; y < r.bottom; y++) memcpy(&novo[((size_t)y * w + r.left) * 4], p + (size_t)y * passo + r.left * 4, (size_t)(r.right - r.left) * 4);
        gs_stagesurface_unmap(copia); nw = w; nh = h; nt = t_copia / 1e9; veio_tudo = tudo; tem = true; l.unlock(); chegou.notify_one();
    }

    void ler() {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
        Visao visao; Painel painel; Avisos avisos; std::vector<uint8_t> meu; std::vector<RECT> onde; std::string dito;
        while (true) {
            int lw, lh; double t; bool inteiro; const bool avisar = diz[SEM_O_AMULETO] || diz[SEM_O_ANEL] || diz[SEM_O_BOOST];
            {
                std::unique_lock l(tranca); partes = onde; quer_tudo = avisar && avisos.quer_inteiro(agora()); chegou.wait(l, [&] { return tem || sair; }); if (sair) return;
                meu.swap(novo); lw = nw; lh = nh; t = nt; inteiro = veio_tudo; tem = false;
            }
            { std::lock_guard l(t_foto); visao.sabidos = nomes; }
            const Quadro q{meu.data(), lw, lh, lw * 4}; Leitura r = visao.ler(q, t); painel.somar(r, visao.mapa); visao.relato.clear();
            if (r.onda) blog(LOG_NORMAL, "[onda-totem] onda vista: lado %d, %d casas, %.2f s", r.onda->lado, r.onda->casas, std::fmod(r.onda->t - r.onda->lado * 6, 24));
            if (avisar) for (Aviso a : avisos.ver(q, t, inteiro, r.bichos > 1)) if (diz[a]) voz.diga(DITOS[a].fala), blog(LOG_NORMAL, "[onda-totem] aviso: %s", DITOS[a].chave);

            onde.clear();
            if (visao.janela && (visao.canto_mapa || visao.sem_mapa())) {
                auto &j = *visao.janela; onde = {{(LONG)j.x, (LONG)j.y, (LONG)std::min<double>(lw, j.x + j.w + 1), (LONG)std::min<double>(lh, j.y + j.h + 1)}};
                if (visao.canto_mapa) { LONG mx = (*visao.canto_mapa)[0], my = (*visao.canto_mapa)[1]; onde.push_back({mx, my, std::min<LONG>(lw, mx + 110), std::min<LONG>(lh, my + 112)}); }
                if (avisar) for (auto &[x, y, l, a] : avisos.areas()) onde.push_back({std::max(0, x), std::max(0, y), std::min(lw, x + l), std::min(lh, y + a)});
            }
            std::string e = visao.estado != "lendo" ? visao.estado : !painel.perto(visao.mapa) ? "sem totem por perto"
                : !painel.proxima(t) ? "lendo; falta ver duas ondas do totem na tela" : "lendo a onda e " + std::to_string(painel.gente.size()) + " da party";
            if (visao.estado == "lendo" && painel.perto(visao.mapa)) perto_em = agora();
            if (e != dito) blog(LOG_NORMAL, "[onda-totem] %s", (dito = e).c_str());
            std::lock_guard l(t_foto); estado_leitura = e; estado_avisos = avisar ? avisos.estado() : "desligados"; if (r.eu) foto = painel;
        }
    }

    void entregar() {
        Correio c; std::string id, dito, antes; double mandado = -1e9, folga = 0, espera = 0; bool no_ar = false; std::random_device acaso;
        for (int i = 0; i < 8; i++) { char b[5]; snprintf(b, 5, "%04x", acaso() & 0xffff); id += b; }
        auto fim = [&](const std::string &cod) { if (no_ar) c.mandar(cod, "{\"id\":\"" + id + "\",\"rank\":0,\"end\":true}"); no_ar = false; };
        std::string cod, url;
        while (true) {
            { std::unique_lock l(tranca); if (chegou.wait_for(l, std::chrono::milliseconds((int)((folga > 0 ? std::min(folga, .5) : RITMO) * 1000)), [&] { return sair.load(); })) break; }
            double t = agora(); std::optional<Painel> p; std::string velho = cod;
            { std::lock_guard l(t_foto); p = foto; if (t - mudou > PRONTO) cod = codigo, url = endereco; }      // meio nome digitado nao vira sala
            if (cod != velho) fim(velho), antes.clear(), espera = 0;          // mudou de sala: sai da outra na hora
            if (t < espera) continue;
            folga = 0; std::string e;
            if (cod.empty()) e = "parado";
            else if (!c.abrir(url.empty() ? SITE : url)) e = "endereço inválido";
            else if (!p || t - p->t_leitura > VELHA || !p->perto(mapa) || !p->proxima(t)) { fim(cod); e = "esperando a leitura da imagem"; }
            else {
                int st = 200; auto rel = c.relogio();
                if (!rel) { st = c.mandar(cod, "{\"id\":\"" + id + "\",\"rank\":0,\"ping\":true}"); folga = .05; e = "acertando o relógio"; }
                else {
                    // o que mudou: tudo menos as horas, que andam sozinhas
                    std::string corpo = p->corpo(t, mapa, rel->first, rel->second, id); size_t i = corpo.find("\"people\""); std::string agora_ = corpo.substr(i == std::string::npos ? 0 : i);
                    if (agora_ == antes && t - mandado < BATIDA && no_ar) continue;
                    st = c.mandar(cod, corpo); if (st == 200) no_ar = true, antes = agora_, mandado = t; e = "enviando";
                }
                if (st == 401) e = "o site recusou o código", folga = 30; else if (st == 409) e = "este código já está em uso em outro lugar", folga = 5;
                else if (st == 410) c.amostras.clear(); else if (st == 429) folga = 1; else if (st == 423) e = "a sala já tem 12 pessoas transmitindo", folga = 10; else if (st != 200) e = st ? "o site respondeu " + std::to_string(st) : "sem resposta do site", folga = 3;
            }
            espera = folga > .5 ? t + folga : 0;
            if (e != dito) blog(LOG_NORMAL, "[onda-totem] site: %s", (dito = e).c_str());
            std::lock_guard l(t_foto); estado_site = e; nomes = c.nomes;
        }
        fim(cod);
    }
    std::string estado() { std::lock_guard l(t_foto); return "Página: " + pagina + "\nImagem: " + estado_leitura + "\nAvisos: " + estado_avisos + "\nSite: " + estado_site; }
};

// O nome da sala como o site entende: 3 a 24 letras sem acento, numeros ou hifen. Serve tambem o endereco inteiro, colado.
static std::string sala_de(std::string s) {
    while (!s.empty() && (unsigned char)s.back() <= 32) s.pop_back();
    if (size_t i = s.find('?'); i != std::string::npos) s.resize(i);
    if (size_t i = s.rfind('/'); i != std::string::npos) s.erase(0, i + 1);
    size_t i = 0; while (i < s.size() && (unsigned char)s[i] <= 32) i++;
    s.erase(0, i); for (char &k : s) if (k >= 'A' && k <= 'Z') k += 32;
    return s;
}
static bool nome_de_sala(const std::string &s) { return s.size() >= 3 && s.size() <= 24 && s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") == std::string::npos; }

static void configurar(void *d, obs_data_t *s) {
    auto f = (Filtro *)d; std::string c = obs_data_get_string(s, "codigo"), limpo; for (char k : c) if (k > 32 && k < 127) limpo += k;
    std::string sala = sala_de(obs_data_get_string(s, "sala")), site = obs_data_get_string(s, "endereco"), pagina;
    if (site.empty()) site = SITE;
    if (size_t i = site.find("://"); i != std::string::npos) site.erase(0, i + 3);
    site.resize(std::min(site.size(), site.find('/')));
    if (!sala.empty()) limpo = nome_de_sala(sala) ? sala : "", pagina = limpo.empty() ? "o nome da sala tem de 3 a 24 letras sem acento, números ou hífen" : site + "/" + sala;
    else if (limpo.empty()) pagina = "falta o nome da sala ou o código";
    else pagina = nome_de_sala(sala_de(limpo)) ? site + "/" + sala_de(limpo) : site + ", com o código";
    for (int i = 0; i < AVISOS; i++) f->diz[i] = obs_data_get_bool(s, DITOS[i].chave);
    std::lock_guard l(f->t_foto); if (f->codigo != limpo) f->codigo = limpo, f->mudou = agora(); f->pagina = pagina; f->endereco = obs_data_get_string(s, "endereco");
}
static const Nucleo NUCLEO = {
    sizeof(Nucleo), VERSAO_NUMERO,
    [](obs_data_t *s, obs_source_t *f) -> void * { auto n = new Filtro(f); configurar(n, s); return n; },
    [](void *d) { delete (Filtro *)d; },
    configurar,
    [](obs_data_t *s) { obs_data_set_default_string(s, "endereco", SITE); for (auto &a : DITOS) obs_data_set_default_bool(s, a.chave, true); },
    [](void *d, Toque toque) {
        auto p = obs_properties_create();
        obs_properties_add_text(p, "sala", "Nome da sala", TEXTO_COMUM);      // o nome vale mais: quem tem codigo e escreve uma sala vai para a sala
        obs_properties_add_text(p, "codigo", "ou código da party", TEXTO_SENHA);
        for (auto &a : DITOS) obs_properties_add_bool(p, a.chave, a.opcao);
        obs_properties_add_button(p, "ouvir", "Ouvir a voz dos avisos", toque);
        obs_properties_add_text(p, "estado", d ? ((Filtro *)d)->estado().c_str() : "", TEXTO_AVISO);
        obs_properties_add_button(p, "atualizar", "Atualizar o estado", toque);
        return p;
    },
    [](void *d, obs_properties_t *p, const char *qual) {
        if (!strcmp(qual, "ouvir")) return ((Filtro *)d)->voz.diga(L"Os avisos saem assim"), false;
        obs_property_set_description(obs_properties_get(p, "estado"), ((Filtro *)d)->estado().c_str()); return true;
    },
    [](void *d) { ((Filtro *)d)->quadro(); },
    [](void *d) { return agora() - ((Filtro *)d)->perto_em < 60; },
};
extern "C" __declspec(dllexport) const Nucleo *onda_totem_nucleo() { return &NUCLEO; }
