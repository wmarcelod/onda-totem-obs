// Filtro do OBS: le a captura do jogo e manda para o site quem vai tomar o dano da onda do totem. So olha a imagem que o OBS
// ja tem; nao abre o jogo e nao guarda video. Para a sala que pede, manda depois, na hora calma, o registro: os tempos, tudo o que leu (trilha.h),
// o que disse de cada onda (diario.h), como esta o computador (maquina.h) e imagens quando o aviso errou ou quando perdeu a leitura.
//
// Quem chama: a casca (casca.cpp), pela tabela NUCLEO do fim deste arquivo. Cada filtro tem tres threads, alem da de video do OBS:
//   video do OBS (`quadro`, `pegar`)  copia o quadro, ou so os pedacos dele que a leitura usa, a cada 50 ms
//   leitor (`ler`)                    le o quadro (visao.cpp), junta com as leituras de antes (onda.cpp) e deixa a foto pronta
//   carteiro (`entregar`)             acerta o relogio com o site e manda a leitura por HTTPS
//   arquivista (`arquivar`)           manda o registro (diario.cpp), devagar e so na hora calma
// O que sai do computador: a mensagem JSON de onda.cpp para /publish e, se a sala pede, o registro para /debug, criptografado (selo.h).
#define NOMINMAX
#include <windows.h>
#include <winhttp.h>
#include <wincodec.h>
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
#include "chave_registro.h"
#include "diario.h"
#include "maquina.h"
#include "pacote.h"
#include "recorte.h"
#include "selo.h"
#include "sequencia.h"
#include "trilha.h"

static const char *SITE = "https://totem.marcelod.com.br/publish";
static const uint64_t CADA_NS = 50'000'000;          // um quadro a cada 50 ms
static const size_t PARTE = 260'000;                 // bytes de imagens num envio de uma sequencia
static const double RITMO = .25, ENTRE = .09, BATIDA = 1, VELHA = 2, PRONTO = 1.5;      // segundos: olha sem leitura nova, entre dois envios (o site aceita 12 por segundo), repete sem mudanca, leitura velha nao sai, e parou de digitar
static double agora() { return os_gettime_ns() / 1e9; }
static double hora_do_windows() { FILETIME f; GetSystemTimeAsFileTime(&f); return ((uint64_t)f.dwHighDateTime << 32 | f.dwLowDateTime) / 1e4 - 11644473600000.; }      // ms desde 1970

// Com o jogo na frente, o Windows poe o OBS nos nucleos lentos: cada leitura levava dez vezes mais e metade dos quadros se perdia.
static void nucleo_rapido() {
    THREAD_POWER_THROTTLING_STATE s{THREAD_POWER_THROTTLING_CURRENT_VERSION, THREAD_POWER_THROTTLING_EXECUTION_SPEED, 0};
    SetThreadInformation(GetCurrentThread(), ThreadPowerThrottling, &s, sizeof s);
}

// ------------------------------------------------------------------ correio: um pedido por vez, sem pressa e sem travar ninguem
struct Correio {
    HINTERNET sessao = nullptr, ligacao = nullptr; std::string endereco; std::wstring caminho; bool seguro = true;
    struct Amostra { double t, volta, dif; }; std::deque<Amostra> amostras;
    std::set<std::string> nomes;                     // como o site escreve o nome de cada um
    const std::atomic<bool> *pare = nullptr;         // o filtro esta fechando: larga o envio devagar no meio
    double volta = 0;                                // ms da ultima ida e volta
    DWORD falha = 0;                                 // o erro do Windows do ultimo envio sem resposta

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
    // o status da resposta, ou 0 sem rede. Toda resposta tambem acerta o relogio: o site diz quando recebeu e quando respondeu
    // (ms do relogio dele), e daqui sai a ida e volta sem o tempo que ele gastou, e a diferenca entre os dois relogios supondo
    // a ida igual a volta. `codigo` vai no cabecalho Authorization: e o codigo de quem transmite ou o nome da sala
    int mandar(const std::string &codigo, const std::string &corpo, const wchar_t *onde = nullptr) {
        HINTERNET r = WinHttpOpenRequest(ligacao, L"POST", onde ? onde : caminho.c_str(), nullptr, nullptr, nullptr, seguro ? WINHTTP_FLAG_SECURE : 0);
        if (!r) return 0;
        std::wstring cab = L"Content-Type: application/json\r\nAuthorization: Bearer " + std::wstring(codigo.begin(), codigo.end());
        double saiu = agora() * 1000; DWORD st = 0, n = sizeof st; std::string texto; int status = 0;
        // o registro vai aos poucos (uns 130 KB/s), para nao disputar com a transmissao de quem joga
        BOOL foi = WinHttpSendRequest(r, cab.c_str(), (DWORD)-1, onde ? nullptr : (void *)corpo.data(), onde ? 0 : (DWORD)corpo.size(), (DWORD)corpo.size(), 0);
        for (size_t i = 0; onde && foi && i < corpo.size() && !(pare && *pare); i += 4096) { DWORD n = 0; foi = WinHttpWriteData(r, corpo.data() + i, (DWORD)std::min<size_t>(4096, corpo.size() - i), &n); Sleep(25); }
        falha = 0; if (!foi || !WinHttpReceiveResponse(r, nullptr)) falha = GetLastError(); else {
            double voltou = agora() * 1000;
            WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &st, &n, nullptr); status = (int)st;
            char b[512]; DWORD lido = 0; while (texto.size() < 4096 && WinHttpReadData(r, b, sizeof b, &lido) && lido) texto.append(b, lido);
            double recebido = numero(texto, "\"received\""), respondido = numero(texto, "\"time\"");
            if (recebido > 0 && respondido > 0) {
                amostras.push_back({voltou, std::max(0., voltou - saiu - (respondido - recebido)), (recebido - saiu + respondido - voltou) / 2});
                if (amostras.size() > 60) amostras.pop_front();
            }
        }
        volta = agora() * 1000 - saiu;
        // a resposta traz os nomes como o site os escreve (ate 12, de ate 30 letras): a leitura passa a preferi-los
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

// Quanto levou algo que se repete na thread de video do OBS, que nao pode esperar por tranca nenhuma.
struct Relogio {
    std::atomic<uint32_t> n{0}, soma{0}, pior{0};    // em microssegundos
    void por(uint64_t ns) { const uint32_t us = (uint32_t)(ns / 1000); n++; soma += us; if (us > pior) pior = us; }
    std::string resumo() { const uint32_t k = n.exchange(0), t = soma.exchange(0), p = pior.exchange(0); char b[64]; snprintf(b, sizeof b, "[%u,%.2f,%.2f]", k, k ? t / 1000. / k : 0, p / 1000.); return b; }      // [vezes, ms em media, ms no pior]
};

// O que se passou no ultimo minuto: quanto cada coisa levou, os estados por que passou, tudo o que leu e o que o site respondeu.
struct Contas {
    static constexpr size_t DITO = 12'000, CENAS = 48'000;       // letras de estados e de trilha num minuto; o que passar disso so e contado
    struct Minuto {
        Tempos leitura, parte[5], fila, passo, idade, volta; std::map<int, int> status; std::string dito, cenas; int cortes = 0; double desde = 0, ate = 0; int w = 0, h = 0;
        std::string texto(double dif, double erro) {
            const char *nome[] = {"place", "people", "wave", "walls", "panel"}; std::string p, s; for (int i = 0; i < 5; i++) p += (i ? ",\"" : "\"") + std::string(nome[i]) + "\":" + parte[i].resumo();
            for (auto &[k, n] : status) s += (s.empty() ? "\"" : ",\"") + std::to_string(k) + "\":" + std::to_string(n);
            SYSTEM_INFO i; GetSystemInfo(&i); const size_t lidas = leitura.v.size();
            return ",\"at\":" + std::to_string((long long)std::llround(desde * 1000 + dif)) + ",\"span\":" + std::to_string((int)(ate - desde)) + ",\"clock\":" + std::to_string((int)std::min(erro, 9999.)) + ",\"size\":[" + std::to_string(w) + "," + std::to_string(h) + "],\"cores\":" + std::to_string(i.dwNumberOfProcessors)
                + ",\"reads\":" + std::to_string(lidas) + ",\"ms\":" + leitura.resumo() + ",\"wait\":" + fila.resumo() + ",\"gap\":" + passo.resumo() + ",\"parts\":{" + p + "},\"age\":" + idade.resumo() + ",\"trip\":" + volta.resumo() + ",\"status\":{" + s + "},\"log\":[" + dito + "],\"trail\":[" + cenas + "],\"cut\":" + std::to_string(cortes);
        }
    };
    void leu(double t, double comecou, double ms, const float *p, double painel, int lw, int lh) {
        std::lock_guard l(tranca); if (ultima > 0) m.passo.por((t - ultima) * 1000);
        ultima = t; m.fila.por((comecou - t) * 1000); m.leitura.por(ms); for (int i = 0; i < 4; i++) if (p[i] > 0) m.parte[i].por(p[i]); m.parte[4].por(painel); m.w = lw; m.h = lh;
    }
    void foi(double saiu, double velha, double ms, int st) {
        std::lock_guard l(tranca); m.idade.por(velha); m.volta.por(ms); m.status[st]++; idas.push_back({saiu, velha, ms, (double)st}); if (idas.size() > 40) idas.pop_front();
    }
    void anota(const std::string &s) {
        const double t = agora(); std::lock_guard l(tranca); if (m.desde <= 0) return;
        if (m.dito.size() > DITO) m.cortes++; else m.dito += (m.dito.empty() ? "[" : ",[") + std::to_string((int)((t - m.desde) * 1000)) + ",\"" + so_texto(s) + "\"]";
    }
    // o que mudou neste quadro, como a Trilha escreve. A cada minuto novo ela recomeca com a cena inteira (`minutos`)
    void mudou(double t, const std::string &s) {
        std::lock_guard l(tranca); if (s.empty() || m.desde <= 0) return;
        if (m.cenas.size() > CENAS) m.cortes++; else m.cenas += (m.cenas.empty() ? "[" : ",[") + std::to_string((int)((t - m.desde) * 1000)) + "," + s + "]";
    }
    std::atomic<int> minutos{0};
    // os envios em volta de uma onda: [ms da onda, idade da leitura, ida e volta, resposta]
    std::string em_volta(double onda) {
        std::string s; char b[64]; std::lock_guard l(tranca);
        for (auto &[saiu, velha, ms, st] : idas) if (double d = saiu - onda; d > -1.6 && d < .4) snprintf(b, sizeof b, "%s[%d,%d,%d,%d]", s.empty() ? "" : ",", (int)(d * 1000), (int)velha, (int)ms, (int)st), s += b;
        return ",\"sends\":[" + s + "]";
    }
    std::optional<Minuto> fechou(double t) {         // so troca: resumir fica para quem recebe, fora da tranca
        Minuto novo; novo.desde = t; std::lock_guard l(tranca); if (m.desde > 0 && t - m.desde < 60) return std::nullopt;
        const bool vale = m.desde > 0; std::swap(m, novo); novo.ate = t; minutos++; if (!vale) return std::nullopt; return novo;
    }
private:
    std::mutex tranca; Minuto m; std::deque<std::array<double, 4>> idas; double ultima = 0;
};
// So o que demora vai na prioridade mais baixa. As trancas, nao: quem as segura parado, sem vez no processador, atrasa o aviso.
struct Fundo { Fundo() { SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN); } ~Fundo() { SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_END); } };

static std::string jpeg(const Registro::Foto &f, float qualidade) {
    IWICImagingFactory *w = nullptr; IStream *s = nullptr; IWICBitmapEncoder *e = nullptr; IWICBitmapFrameEncode *q = nullptr; IPropertyBag2 *o = nullptr; std::string r;
    WICPixelFormatGUID cor = GUID_WICPixelFormat24bppBGR; PROPBAG2 nome{}; nome.pstrName = const_cast<LPOLESTR>(L"ImageQuality"); VARIANT v{}; v.vt = VT_R4; v.fltVal = qualidade;
    const UINT L = f.l, A = f.a; HGLOBAL m = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&w))) && SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &s))
        && SUCCEEDED(w->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &e)) && SUCCEEDED(e->Initialize(s, WICBitmapEncoderNoCache)) && SUCCEEDED(e->CreateNewFrame(&q, &o))
        && SUCCEEDED(o->Write(1, &nome, &v)) && SUCCEEDED(q->Initialize(o)) && SUCCEEDED(q->SetSize(L, A)) && SUCCEEDED(q->SetPixelFormat(&cor)) && cor == GUID_WICPixelFormat24bppBGR
        && SUCCEEDED(q->WritePixels(A, L * 3, (UINT)f.bgr.size(), const_cast<BYTE *>(f.bgr.data()))) && SUCCEEDED(q->Commit()) && SUCCEEDED(e->Commit()) && SUCCEEDED(GetHGlobalFromStream(s, &m))) {
        STATSTG t{}; s->Stat(&t, STATFLAG_NONAME); if (void *p = GlobalLock(m)) r.assign((const char *)p, (size_t)t.cbSize.QuadPart), GlobalUnlock(m);
    }
    for (IUnknown *u : std::initializer_list<IUnknown *>{o, q, e, s, w}) if (u) u->Release();
    return r;
}

// ------------------------------------------------------------------ o filtro
struct Filtro {
    obs_source_t *fonte;
    gs_texrender_t *desenho = nullptr; gs_stagesurf_t *copia = nullptr; uint32_t w = 0, h = 0; bool esperando = false; uint64_t ultimo = 0, t_copia = 0;
    std::mutex tranca; std::condition_variable chegou; std::vector<uint8_t> novo; int nw = 0, nh = 0; double nt = 0; bool tem = false; std::atomic<bool> sair{false};
    std::vector<RECT> partes;                        // depois de achadas, so a janela do jogo, o minimapa e o que os avisos olham sao copiados
    bool quer_tudo = false, veio_tudo = false; std::atomic<bool> avisar{true};
    std::mutex t_foto; std::condition_variable leu; bool nova = false; std::optional<Painel> foto; std::set<std::string> nomes; std::string estado_leitura = "aguardando a imagem", estado_vida, estado_avisos, estado_site, codigo, endereco, pagina; int faltas = 0; double mudou = -1e9;      // `mudou`: a hora da ultima tecla no nome ou no codigo
    Relogio desenhar, copiar, fotografar; std::atomic<uint32_t> ocupado{0};      // desenhar a fonte e pedir a copia; trazer a copia; guardar uma imagem da sequencia; copias que esperaram o quadro seguinte
    Sequencia sequencia; std::atomic<double> pausada{0};      // as imagens em volta da onda, e ate quando elas param porque o OBS atrasou
    std::atomic<double> perto_em{-1e9};              // quando leu um totem por perto pela ultima vez
    std::atomic<const char *> tipo{""};               // o tipo da captura, como o OBS o chama: game_capture, window_capture, monitor_capture...
    std::mutex t_fila; std::condition_variable tem_registro; std::deque<Registro> fila; Imagens imagens; std::atomic<bool> registra{true}, pede{false}; std::atomic<double> dif{hora_do_windows() - agora() * 1000}, erro{9999}, calmo{0}, brecha{0}, lido_em{0}; Contas contas;      // dif: ms que o relogio do site esta a frente do de `agora`, e ate acertar com ele, a hora do Windows; erro: quanto isso pode errar. calmo, brecha: ate quando da para mandar o registro
    const std::string id = [] { std::random_device a; std::string s; char b[5]; for (int i = 0; i < 8; i++) snprintf(b, 5, "%04x", a() & 0xffff), s += b; return s; }();      // quem manda, para o site
    Mapa mapa; std::thread leitor, carteiro, arquivista;

    explicit Filtro(obs_source_t *f) : fonte(f), leitor([this] { ler(); }), carteiro([this] { entregar(); }), arquivista([this] { arquivar(); }) {}
    ~Filtro() {
        { std::scoped_lock l(tranca, t_foto, t_fila); sair = true; } chegou.notify_all(); leu.notify_all(); tem_registro.notify_all(); leitor.join(); carteiro.join(); arquivista.join();
        obs_enter_graphics(); gs_texrender_destroy(desenho); gs_stagesurface_destroy(copia); obs_leave_graphics();
    }

    // na thread de video do OBS: pede a copia num quadro e pega no seguinte, para nao esperar a placa. So fontes de 600 x 400
    // a 7680 x 4320 pontos sao lidas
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
            obs_source_t *dona = obs_filter_get_parent(fonte); tipo = obs_source_get_id(dona ? dona : alvo);      // o alvo pode ser outro filtro da mesma fonte
        }
        if (!copia || !desenho) return;
        gs_texrender_reset(desenho); gs_blend_state_push(); gs_blend_function(MISTURA_UM, MISTURA_ZERO);
        if (gs_texrender_begin(desenho, w, h)) {
            vec4 preto{}; gs_clear(LIMPA_COR, &preto, 0, 0); gs_ortho(0, (float)w, 0, (float)h, -100, 100);
            obs_source_video_render(alvo); gs_texrender_end(desenho);
            gs_stage_texture(copia, gs_texrender_get_texture(desenho)); esperando = true; t_copia = t;
        }
        gs_blend_state_pop(); desenhar.por(os_gettime_ns() - t);
    }
    // a copia que a placa terminou vai para a memoria da leitura: o quadro inteiro, ou so os pedacos pedidos (recorte.h)
    void pegar() {
        const uint64_t entrou = os_gettime_ns(); std::unique_lock l(tranca, std::try_to_lock); if (!l) { ocupado++; return; }     // a leitura esta trocando de quadro: fica para o proximo
        uint8_t *p; uint32_t passo; if (!gs_stagesurface_map(copia, &p, &passo)) { ocupado++; return; }
        const size_t cabe = (size_t)w * h * 4; const double t = t_copia / 1e9; const bool tudo = quer_tudo || partes.empty() || novo.size() != cabe || nw != (int)w; if (novo.size() != cabe) novo.resize(cabe);
        copiar_partes(novo.data(), p, passo, w, h, tudo ? std::vector<RECT>{{0, 0, (LONG)w, (LONG)h}} : partes);
        nw = w; nh = h; nt = t; veio_tudo = tudo; tem = true; l.unlock(); chegou.notify_one(); const uint64_t foi = os_gettime_ns();
        if (sequencia.ver(p, passo, w, h, t)) fotografar.por(os_gettime_ns() - foi);      // com a leitura ja avisada, para nao atrasar o aviso
        gs_stagesurface_unmap(copia); copiar.por(foi - entrou);
    }

    // a thread do leitor: espera um quadro, le, e diz ao carteiro. Tambem decide quais pedacos do proximo quadro quer, e
    // ate quando ha calma para mandar o registro
    void ler() {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); nucleo_rapido();
        Visao visao; Painel painel; Avisos avisos; Lista lista; Diario diario; Trilha trilha; std::vector<uint8_t> meu; std::vector<RECT> onde; std::string dito, dita_vida; int falta = 0, minuto = -1; double perdi = 0, tirei = -1e9;
        while (true) {
            int lw, lh; double t; bool inteiro; const bool avisa = avisar;
            {
                std::unique_lock l(tranca); partes = onde; quer_tudo = avisos.quer_inteiro(agora()) || lista.quer_inteiro(agora()); chegou.wait(l, [&] { return tem || sair; }); if (sair) return;
                meu.swap(novo); lw = nw; lh = nh; t = nt; inteiro = veio_tudo; tem = false;
            }
            { std::lock_guard l(t_foto); visao.sabidos = nomes; }
            visao.sabidos.merge(lista.nomes());      // no painel nada cobre o nome
            const double comecou = agora(); const Quadro q{meu.data(), lw, lh, lw * 4}; Leitura r = visao.ler(q, t); painel.somar(r, visao.mapa);
            for (size_t i = 0, f; (f = visao.relato.find('\n', i)) != std::string::npos; i = f + 1) contas.anota(visao.relato.substr(i, f - i));
            visao.relato.clear();
            if (r.onda) blog(LOG_NORMAL, "[onda-totem] onda vista: lado %d, %d casas, %.2f s", r.onda->lado, r.onda->casas, std::fmod(r.onda->t - r.onda->lado * 6, 24));
            const double leu_em = agora(); avisos.ver(q, t, inteiro, r.bichos > 1);
            lista.ver(q, t, inteiro, avisos.inventario, visao.fonte, visao.sabidos); painel.somar(lista, t);
            const int f = avisa ? avisos.faltas(t) : 0;
            if (f != falta) falta = f, blog(LOG_NORMAL, "[onda-totem] acabou:%s%s%s", f & FALTA_AMULETO ? " amuleto" : "", f & FALTA_ANEL ? " anel" : "", f & FALTA_BOOST ? " boost" : ""), contas.anota("faltas: " + std::to_string(f));
            if (std::string v = lista.estado(); v != dita_vida) contas.anota("vida e mana: " + (dita_vida = v));

            onde.clear();
            if (visao.janela && (visao.canto_mapa || visao.sem_mapa())) {
                auto &j = *visao.janela; onde = {{(LONG)j.x, (LONG)j.y, (LONG)std::min<double>(lw, j.x + j.w + 1), (LONG)std::min<double>(lh, j.y + j.h + 1)}};
                if (visao.canto_mapa) { LONG mx = (*visao.canto_mapa)[0], my = (*visao.canto_mapa)[1]; onde.push_back({mx, my, std::min<LONG>(lw, mx + 110), std::min<LONG>(lh, my + 112)}); }
                auto mais = avisos.areas(); for (auto &k : lista.areas()) mais.push_back(k);
                for (auto &[x, y, l, a] : mais) onde.push_back({std::max(0, x), std::max(0, y), std::min(lw, x + l), std::min(lh, y + a)});
            }
            std::string e = visao.estado != "lendo" ? visao.estado : !painel.perto(visao.mapa) ? "sem totem por perto"
                : !painel.confirmado() ? "lugar achado só pelo minimapa, esperando o chão, um bicho da hunt ou as ondas confirmarem"
                : !painel.proxima(t) ? "lendo, esperando duas ondas aparecerem na tela" : "lendo a onda e " + std::to_string(painel.gente.size()) + " da party";
            if (visao.estado == "lendo" && painel.perto(visao.mapa)) perto_em = agora();
            if (e != dito) blog(LOG_NORMAL, "[onda-totem] %s", (dito = e).c_str()), contas.anota(e);
            { std::lock_guard l(t_foto); estado_leitura = e; estado_vida = lista.estado(); estado_avisos = avisa ? avisos.estado() : "desligados"; faltas = f; if (r.eu) foto = painel, nova = true; }
            // o carteiro sai na hora: o aviso vale pelo que resta ate a onda
            leu.notify_one();
            const double gasto = (agora() - comecou) * 1000; contas.leu(t, comecou, gasto, visao.partes, (agora() - leu_em) * 1000, lw, lh); lido_em = agora();
            // longe do totem ha calma; perto, so de 1,2 s depois de uma onda ate 1,5 s antes da outra, e se ela nao pega ninguem que vejo
            if (visao.estado != "lendo" || !painel.perto(visao.mapa)) calmo = agora() + 6;
            else if (auto o = painel.proxima(t); !o || o->t - t > 6 - 1.2) calmo = brecha = 0;
            else { bool risco = false; for (auto &g : painel.gente) risco |= painel.lados(g.casa, visao.mapa, *o) >> o->lado & 1; calmo = risco ? 0 : o->t - 1.5; brecha = o->t - 2; }
            auto guardar = [&](Registro &&f) { { std::lock_guard l(t_fila); fila.push_back(std::move(f)); if (fila.size() > 8) fila.pop_front(); } tem_registro.notify_one(); };
            auto hora = [&](double s) { return std::to_string((long long)std::llround(s * 1000 + dif)); };
            const std::string k = tipo.load(); const bool so_jogo = k == "game_capture" || k == "window_capture" || k == "ffmpeg_source", fotografa = imagens.permite(t) && pede;
            diario.ver(q, t, r, visao, painel, fotografa, gasto);
            if (auto f = diario.pronto(); f && pede) {
                // A onda pegou quem joga aqui, ou alguem que eu dava como livre: vao tambem as imagens de antes e de depois
                Registro s; s.t = f->t; s.dados = ",\"at\":" + hora(f->t) + ",\"side\":" + std::to_string(f->lado) + ",\"hit\":\"" + (f->tomei ? "me" : "other") + "\"";
                if (auto v = sequencia.entregar(f->t); (f->tomei || f->surpresa) && fotografa) s.fotos = std::move(v), s.em_partes = true;
                f->dados = ",\"wave\":" + hora(f->t) + f->dados + contas.em_volta(f->t), guardar(std::move(*f)); if (std::lock_guard l(t_fila); fila.size() > 3) s.fotos.clear();      // o arquivista esta sem vez: nao acumular
                if (!s.fotos.empty()) guardar(std::move(s));
            }
            // a captura inteira, menos quando ela pode mostrar outra coisa alem do jogo (o monitor, uma placa de captura): ai, so a janela do jogo
            if (visao.janela) {
                const auto &j = *visao.janela; const RECT tudo{0, 0, lw, lh}, jogo{std::max(0L, (LONG)j.x), std::max(0L, (LONG)j.y), std::min((LONG)lw, (LONG)(j.x + j.w)), std::min((LONG)lh, (LONG)(j.y + j.h))};
                const auto o = painel.perto(visao.mapa) ? painel.proxima(t) : std::nullopt; sequencia.acompanhar(t, fotografa && o && t > pausada ? std::optional(o->t) : std::nullopt, so_jogo ? tudo : jogo);
            }
            if (pede) { if (int n = contas.minutos; n != minuto) minuto = n, trilha.recomecar(); contas.mudou(t, trilha.ver(t, r, visao, painel)); }
            // Perdeu a leitura perto do totem: uma imagem da captura inteira, para ver o que atrapalhou. So de 1 a 4 s depois de perder, uma por
            // minuto no maximo, e so da captura do jogo (ou de um video): a do monitor mostraria o que a pessoa abriu por cima.
            if (visao.estado == "lendo") perdi = 0; else if (!perdi) perdi = t;
            if (perdi && t - perdi > 1 && t - perdi < 4 && inteiro && t - perto_em < 30 && t - tirei > 60 && fotografa && so_jogo) {
                tirei = t; const int l = std::min(lw, 960); Registro f; f.t = t; f.dados = ",\"at\":" + hora(t) + ",\"lost\":\"" + so_texto(visao.estado) + "\",\"size\":[" + std::to_string(lw) + "," + std::to_string(lh) + "]";
                f.fotos.push_back(tirar(q, {0, 0, (double)lw, (double)lh}, t, l, std::max(1, lh * l / lw))); guardar(std::move(f));
            }
        }
    }

    // a thread do carteiro. Respostas do site: 401 codigo recusado, 409 o codigo esta em uso em outro lugar, 410 leitura velha
    // (o relogio e acertado de novo), 423 sala cheia, 429 depressa demais. Depois de cada uma espera a `folga`, em segundos
    void entregar() {
        nucleo_rapido(); Correio c; std::string dito, antes; double mandado = -1e9, folga = 0, espera = 0; bool no_ar = false;
        auto fim = [&](const std::string &cod) { if (no_ar) c.mandar(cod, "{\"id\":\"" + id + "\",\"rank\":0,\"end\":true}"); no_ar = false; };
        std::string cod, url;
        while (true) {
            {
                std::unique_lock l(t_foto); leu.wait_for(l, std::chrono::milliseconds((int)((folga > 0 ? std::min(folga, .5) : RITMO) * 1000)), [&] { return sair || (nova && folga <= 0); });
                if (sair) break;
                nova = false;
            }
            double t = agora(); std::optional<Painel> p; std::string velho = cod; int falta;
            { std::lock_guard l(t_foto); p = foto; falta = faltas; if (t - mudou > PRONTO) cod = codigo, url = endereco; }      // meio nome digitado nao vira sala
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
                    std::string corpo = p->corpo(t, mapa, rel->first, rel->second, id); if (falta) corpo.insert(corpo.size() - 1, ",\"lacks\":" + std::to_string(falta));
                    size_t i = corpo.find("\"people\""); std::string agora_ = corpo.substr(i == std::string::npos ? 0 : i);
                    if (no_ar && t - mandado < (agora_ == antes ? BATIDA : ENTRE)) continue;
                    st = c.mandar(cod, corpo); if (!st) contas.anota("rede: erro " + std::to_string(c.falha)); contas.foi(t, (t - p->t_leitura) * 1000, c.volta, st); if (st == 200) no_ar = true, antes = agora_, mandado = t; e = "enviando";
                }
                if (st == 401) e = "o site recusou o código", folga = 30; else if (st == 409) e = "código já em uso em outro lugar", folga = 5;
                else if (st == 410) c.amostras.clear(); else if (st == 429) folga = .3; else if (st == 423) e = "sala cheia, já tem 12 transmitindo", folga = 10; else if (st != 200) e = st ? "o site respondeu " + std::to_string(st) : "sem resposta do site", folga = 3;
            }
            espera = folga > .5 ? t + folga : 0;
            if (e != dito) blog(LOG_NORMAL, "[onda-totem] site: %s", (dito = e).c_str()), contas.anota("site: " + e);
            if (auto k = c.relogio()) dif = k->first, erro = k->second;
            std::lock_guard l(t_foto); estado_site = e; nomes = c.nomes;
        }
        fim(cod);
    }

    // O registro vai na hora calma: longe do totem, em outro andar, ou com ninguem na linha da proxima onda e ela ainda longe. O que esperou
    // mais de 5 min vai tambem entre duas ondas. Uma sala que nao pede nao recebe nada, e o que nao couber se perde.
    // Cada envio e uma linha com o `id` e a versao, que o site precisa para contar os envios, e o registro criptografado.
    void arquivar() {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        Correio c; c.pare = &sair; std::deque<Pacote> guardados; size_t peso = 0; double pergunta = 0, espera = 0; std::string cod, url, perguntei; Maquina maquina; std::string ficha, frente; double olhei = 0, fichei = 0; uint32_t quadros_antes = 0, tarde_antes = 0;
        const std::string quem = "{\"id\":\"" + id + "\",\"v\":\"" VERSAO_TEXTO "\"";
        while (true) try {
            std::optional<Registro> r;
            { std::unique_lock l(t_fila); tem_registro.wait_for(l, std::chrono::milliseconds(guardados.empty() ? 1000 : 200), [&] { return sair || !fila.empty(); }); if (sair) break; if (!fila.empty()) r = std::move(fila.front()), fila.pop_front(); }
            double t = agora();
            { std::lock_guard l(t_foto); if (t - mudou > PRONTO) cod = codigo, url = endereco; }
            if (!registra || cod.empty()) { pede = false; pergunta = 0; guardados.clear(); peso = 0; continue; }
            if (cod != perguntei) perguntei = cod, ficha.clear(), pergunta = 0, pede = false, guardados.clear(), peso = 0;      // o de uma sala nao vai para outra
            if (r && pede) {
                // Uma sequencia vai em varios envios de ate PARTE bytes, que cabem na calma entre duas ondas. seq: a primeira imagem de cada um, e quantas sao
                Fundo fundo; int i = 0; const int todas = (int)r->fotos.size();
                auto novo = [&] { return Pacote{r->t, r->dados + (r->em_partes ? ",\"seq\":[" + std::to_string(i) + "," + std::to_string(todas) + "]" : ""), true, {}, {}, 0, r->em_partes}; };
                auto guarda = [&](Pacote &&k) { peso += k.peso(); guardados.push_back(std::move(k)); }; Pacote k = novo();
                for (auto &f : r->fotos) {
                    if (std::string j = imagens.permite(f.t) ? jpeg(f, r->em_partes ? .4f : .7f) : ""; !j.empty()) { if (r->em_partes && !k.fotos.empty() && k.fotos.size() + j.size() > PARTE) guarda(std::move(k)), k = novo(); k.anexar(f.t, j); }
                    std::vector<uint8_t>().swap(f.bgr); i++;
                }
                if (!r->em_partes || !k.fotos.empty()) guarda(std::move(k));
            }
            // de quem e a janela da frente, uma vez por segundo: com o jogo minimizado ou atras de outra, a captura pode parar
            if (pede && t - olhei > 1) { olhei = t; if (const std::string f = Maquina::na_frente(); f != frente) contas.anota("janela da frente: " + (frente = f)); }
            // o que o computador e: quando a sala pede o registro e, olhando a cada 5 min, quando algo muda (outra tela, outro plano de energia)
            if (pede && (ficha.empty() || t - fichei > 300)) {
                Fundo fundo; fichei = t; std::string f = maquina.ficha() + ",\"source\":\"" + so_texto(tipo.load()) + "\"";
                if (f != ficha) ficha = f, guardados.push_back({t, ",\"at\":" + std::to_string((long long)std::llround(t * 1000 + dif)) + ",\"machine\":" + f, false}), peso += guardados.back().peso();
            }
            // O OBS atrasou mais de 1% dos quadros deste minuto, ou cada imagem da sequencia custou demais: 15 min sem ela
            const int minutos = contas.minutos; auto m = pede ? contas.fechou(t) : std::nullopt; if (contas.minutos != minutos) frente.clear();      // cada minuto diz de novo de quem e a janela
            if (m) {
                const uint32_t quadros = obs_get_total_frames(), tarde = obs_get_lagged_frames(), n = fotografar.n;
                if (n && (quadros_antes && (tarde - tarde_antes) * 100 > quadros - quadros_antes || fotografar.soma / n > 8000)) pausada = t + 900, contas.anota("sequencia: parada por 15 min, " + std::to_string(tarde - tarde_antes) + " quadros atrasados");
                quadros_antes = quadros; tarde_antes = tarde;
                Fundo fundo; const uint64_t antes = os_gettime_ns(); std::string pc = maquina.minuto({leitor.native_handle(), carteiro.native_handle(), GetCurrentThread()}); char medir[32]; snprintf(medir, sizeof medir, "%.1f", (os_gettime_ns() - antes) / 1e6);
                guardados.push_back({t, m->texto(dif, erro) + pc + ",\"draw\":" + desenhar.resumo() + ",\"copy\":" + copiar.resumo() + ",\"shot\":" + fotografar.resumo() + ",\"busy\":" + std::to_string(ocupado.exchange(0)) + ",\"measure\":" + medir + ",\"obs\":\"" + so_texto(obs_get_version_string())
                    + "\",\"source\":\"" + so_texto(tipo.load()) + "\",\"opts\":[" + (avisar ? "1," : "0,") + (imagens.ativas() ? "1]" : "0]"), false}); peso += guardados.back().peso();
            }
            auto tira = [&](auto k) { peso -= k->peso(); guardados.erase(k); };
            while (!guardados.empty() && peso > 30'000'000) tira(sobra(guardados));
            while (!guardados.empty() && t - guardados.front().t > 1500) tira(guardados.begin());
            if (t < espera || !c.abrir(url.empty() ? SITE : url)) continue;
            auto calma = [&](size_t n, double velho) { double a = agora(); return a - lido_em > 5 || a + .3 + n / 1.1e5 < (a - velho > 300 ? std::max(calmo.load(), brecha.load()) : calmo.load()); };
            if (!pede && t >= pergunta) {
                if (!calma(100, t)) continue;
                Fundo fundo; int st = c.mandar(cod, quem + ",\"ask\":true}\n", L"/debug"); pede = st == 200; pergunta = t + (st == 200 || st == 403 || st == 404 ? 1800 : 120);
            } else if (pede && !guardados.empty()) {
                auto k = proximo(guardados, [&](const Pacote &p) { return calma(p.peso(), p.t); }); if (k == guardados.end()) continue;
                Fundo fundo; const std::string fechado = selo::fechar(k->corpo(quem, imagens), CHAVE_REGISTRO);      // as imagens, so se a opcao ainda as permite (pacote.h)
                int st = fechado.empty() ? 400 : c.mandar(cod, quem + ",\"sealed\":true}\n" + fechado, L"/debug");       // sem a criptografia, nao vai
                if (st == 200 || st == 400 || st == 413) tira(k), espera = t + .6; else if (st == 403) pede = false, pergunta = t + 1800; else espera = t + (st ? 15 : 30);
            }
        } catch (const std::exception &) { guardados.clear(); peso = 0; }       // o registro nunca derruba o OBS
        CoUninitialize();
    }
    std::string estado() { std::lock_guard l(t_foto); return "Página: " + pagina + "\nImagem: " + estado_leitura + "\nVida e mana: " + estado_vida + "\nAvisos: " + estado_avisos + "\nSite: " + estado_site + (!pede ? "" : imagens.ativas() ? "\nRegistro: ligado nesta sala, com imagens" : "\nRegistro: ligado nesta sala, sem imagens"); }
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

// As opcoes do filtro, a cada mudanca. O codigo so leva letras e sinais sem espaco; um nome de sala escrito vale mais que o codigo.
static void configurar(void *d, obs_data_t *s) {
    auto f = (Filtro *)d; std::string c = obs_data_get_string(s, "codigo"), limpo; for (char k : c) if (k > 32 && k < 127) limpo += k;
    std::string sala = sala_de(obs_data_get_string(s, "sala")), site = obs_data_get_string(s, "endereco"), pagina;
    if (site.empty()) site = SITE;
    if (size_t i = site.find("://"); i != std::string::npos) site.erase(0, i + 3);
    site.resize(std::min(site.size(), site.find('/')));
    if (!sala.empty()) limpo = nome_de_sala(sala) ? sala : "", pagina = limpo.empty() ? "nome de sala inválido (3 a 24 letras sem acento, números ou hífen)" : site + "/" + sala;
    else if (limpo.empty()) pagina = "falta o nome da sala ou o código";
    else pagina = nome_de_sala(sala_de(limpo)) ? site + "/" + sala_de(limpo) : site + " (código)";
    f->avisar = obs_data_get_bool(s, "avisar"); f->registra = obs_data_get_bool(s, "registro");
    f->imagens.permitir(f->registra && obs_data_get_bool(s, "imagens"), agora());       // sem o registro tambem nao ha imagens
    std::lock_guard l(f->t_foto); if (f->codigo != limpo) f->codigo = limpo, f->mudou = agora(); f->pagina = pagina; f->endereco = obs_data_get_string(s, "endereco");
}
// O que a casca chama, na ordem de nucleo.h: criar, destruir, configurar, padroes, opcoes, botao, quadro e ocupado.
static const Nucleo NUCLEO = {
    sizeof(Nucleo), VERSAO_NUMERO,
    [](obs_data_t *s, obs_source_t *f) -> void * { auto n = new Filtro(f); configurar(n, s); return n; },
    [](void *d) { delete (Filtro *)d; },
    configurar,
    [](obs_data_t *s) { obs_data_set_default_string(s, "endereco", SITE); obs_data_set_default_bool(s, "avisar", true); obs_data_set_default_bool(s, "registro", true); obs_data_set_default_bool(s, "imagens", true); },
    [](void *d, Toque toque) {
        auto p = obs_properties_create();
        obs_properties_add_text(p, "sala", "Nome da sala", TEXTO_COMUM);      // o nome vale mais: quem tem codigo e escreve uma sala vai para a sala
        obs_properties_add_text(p, "codigo", "ou código da party", TEXTO_SENHA);
        obs_properties_add_bool(p, "avisar", "Mostrar no site quando acabar amuleto, anel ou boost de XP");
        obs_properties_add_bool(p, "registro", "Mandar o registro do que o filtro leu, para achar os erros");
        obs_properties_add_bool(p, "imagens", "Mandar imagens junto com o registro");
        obs_properties_add_text(p, "estado", d ? ((Filtro *)d)->estado().c_str() : "", TEXTO_AVISO);
        obs_properties_add_button(p, "atualizar", "Atualizar o estado", toque);
        return p;
    },
    [](void *d, obs_properties_t *p, const char *) {
        obs_property_set_description(obs_properties_get(p, "estado"), ((Filtro *)d)->estado().c_str()); return true;
    },
    [](void *d) { ((Filtro *)d)->quadro(); },
    [](void *d) { return agora() - ((Filtro *)d)->perto_em < 60; },
};
extern "C" __declspec(dllexport) const Nucleo *onda_totem_nucleo() { return &NUCLEO; }
