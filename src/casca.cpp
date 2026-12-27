// A parte instalada, que nao muda: registra o filtro no OBS e entrega o trabalho ao miolo. O miolo e o desta DLL ou um mais novo:
// a casca pergunta ao site se ha versao nova, baixa, confere a assinatura e troca sem fechar o OBS, fora da hora da onda.
//
// Quem chama: o OBS, que carrega esta DLL da pasta de plugins e chama obs_module_load; dai em diante, as funcoes do filtro que ela registra.
// O miolo (plugin.cpp) e alcancado so pela tabela de nucleo.h.
//
// A atualizacao, passo a passo (uma thread propria, `vigiar`):
//   1. ao abrir o OBS e a cada 30 min, le `filtro/versao.txt` no mesmo site para onde o filtro envia (HTTPS);
//   2. se o numero e maior que o do miolo em uso, baixa `filtro/onda-totem-X.Y.Z.dll` (8 MB no maximo) para a memoria;
//   3. confere a assinatura com a chave publica de chave.h, que vai dentro desta DLL. O numero da versao esta dentro do que foi
//      assinado: um arquivo antigo, mesmo bem assinado, nao passa por novo. Sem assinatura valida, nada e gravado;
//   4. grava em %LOCALAPPDATA%\onda-totem\, confere de novo o arquivo gravado e so entao o carrega, com ele preso entre as duas coisas;
//   5. espera nao haver totem por perto ha 60 s e troca o miolo de todos os filtros abertos;
//   6. no primeiro minuto a versao esta em prova (`em-prova.txt`): se o OBS cair duas vezes nesse tempo, ela nao e mais aberta.
// O site nao consegue fazer a casca rodar um codigo que o autor nao assinou. O que ele consegue e nao oferecer a versao nova.
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include <winhttp.h>
#include <atomic>
#include <condition_variable>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>
#include "nucleo.h"
#include "versao.h"
#ifdef CHAVE_DE_TESTE
#include "chave_teste.h"
static const int CADA = 4, PROVA = 6, FOLGA = 2;
#else
#include "chave.h"
static const int CADA = 1800, PROVA = 60, FOLGA = 10;     // segundos: entre perguntas, ate confiar na versao nova, e ate ver de novo se desocupou
#endif
namespace fs = std::filesystem;

// Um filtro posto numa fonte do OBS: o miolo que o atende agora (`n`), o que esse miolo criou para ele (`dentro`) e as duas opcoes
// que a casca le por conta propria: se pode atualizar sozinho e para que site envia (de onde tambem vem a atualizacao).
struct Casca { obs_source_t *fonte; std::mutex tranca; const Nucleo *n; void *dentro; bool sozinho; std::string endereco; };
// O que vale para o processo inteiro: os filtros abertos, o miolo em uso e os avisos para a thread que vigia.
struct Geral {
    std::mutex tranca; std::set<Casca *> filtros; const Nucleo *atual = onda_totem_nucleo();       // `tranca` antes da tranca de cada filtro, nunca depois
    std::atomic<bool> saindo{false}, em_prova{false}; std::mutex t_sono; std::condition_variable sono;
};
static Geral &g = *new Geral;                         // nunca destruido: a thread vai ate o fim do processo

// ------------------------------------------------------------------ arquivos: %LOCALAPPDATA%\onda-totem
static fs::path pasta() { wchar_t b[600]; DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", b, 600); return n && n < 600 ? fs::path(b) / L"onda-totem" : fs::path(); }
static std::string ler_tudo(HANDLE f) {
    LARGE_INTEGER t{}; std::string d; if (f == INVALID_HANDLE_VALUE || !GetFileSizeEx(f, &t) || t.QuadPart > (8 << 20)) return d;
    d.resize((size_t)t.QuadPart); DWORD n = 0; if (!ReadFile(f, d.data(), (DWORD)d.size(), &n, nullptr) || n != d.size()) d.clear(); return d;
}
static std::string texto(const fs::path &p) { std::ifstream f(p); std::string s; std::getline(f, s); while (!s.empty() && (unsigned char)s.back() <= 32) s.pop_back(); return s; }
static std::string por_extenso(uint32_t v) { return std::to_string(v / 1000000) + "." + std::to_string(v / 1000 % 1000) + "." + std::to_string(v % 1000); }

// ------------------------------------------------------------------ assinatura: DLL + versao (4 bytes) + ECDSA P-256 (64) + "ONDA-SIG"
// Devolve a versao assinada (1005001 = 1.5.1), ou 0 se a assinatura nao e da chave de chave.h. O que se assina e o SHA-256 de
// tudo ate a versao, inclusive; os 72 bytes do fim (assinatura e marca) ficam de fora.
static uint32_t conferir(const std::string &d) {
    if (d.size() < 4096 || memcmp(d.data() + d.size() - 8, "ONDA-SIG", 8)) return 0;
    const size_t n = d.size() - 72; UCHAR h[32]; uint32_t v = 0; bool ok = false; BCRYPT_ALG_HANDLE a = nullptr, e = nullptr; BCRYPT_KEY_HANDLE k = nullptr;
    struct { BCRYPT_ECCKEY_BLOB b; UCHAR xy[64]; } chave{{BCRYPT_ECDSA_PUBLIC_P256_MAGIC, 32}, {}}; memcpy(chave.xy, CHAVE_PUBLICA, 64);
    if (BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0 && BCryptOpenAlgorithmProvider(&e, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0) >= 0
        && BCryptHash(a, nullptr, 0, (PUCHAR)d.data(), (ULONG)n, h, 32) >= 0 && BCryptImportKeyPair(e, nullptr, BCRYPT_ECCPUBLIC_BLOB, &k, (PUCHAR)&chave, sizeof chave, 0) >= 0)
        ok = BCryptVerifySignature(k, nullptr, h, 32, (PUCHAR)d.data() + n, 64, 0) >= 0;
    if (k) BCryptDestroyKey(k); if (a) BCryptCloseAlgorithmProvider(a, 0); if (e) BCryptCloseAlgorithmProvider(e, 0);
    memcpy(&v, d.data() + n - 4, 4); return ok ? v : 0;
}
// o arquivo fica preso entre a conferencia e a carga: ninguem troca por outro no meio. As DLLs de que ele depende so sao
// procuradas na pasta do OBS e na do Windows, nunca ao lado dele. O miolo precisa dizer a mesma versao que foi assinada.
static const Nucleo *abrir(const fs::path &p) {
    HANDLE f = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); const Nucleo *n = nullptr;
    if (uint32_t v = conferir(ler_tudo(f)))
        if (HMODULE m = LoadLibraryExW(p.c_str(), nullptr, LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32))
            if (auto q = (const Nucleo *(*)())GetProcAddress(m, "onda_totem_nucleo")) if (n = q(); n && (n->tamanho < sizeof(Nucleo) || n->versao != v)) n = nullptr;
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    if (!n) blog(LOG_AVISO, "[onda-totem] atualizacao recusada: %s", p.filename().string().c_str());
    return n;
}

// ------------------------------------------------------------------ versao que derruba o OBS: duas quedas dentro da prova e ela nao abre mais
static fs::path prova() { return pasta() / L"em-prova.txt"; }
static std::pair<uint32_t, int> tentativas() { unsigned v = 0; int n = 0; sscanf_s(texto(prova()).c_str(), "%u %d", &v, &n); return {v, n}; }
static bool ruim(uint32_t v) { auto [q, n] = tentativas(); return q == v && n >= 2; }
static void por_em_prova(uint32_t v) { auto [q, n] = tentativas(); std::ofstream(prova()) << v << ' ' << (q == v ? n + 1 : 1); g.em_prova = true; }
static void aprovar() { std::error_code e; if (g.em_prova.exchange(false)) fs::remove(prova(), e); }

static void escolher() {                              // ao abrir o OBS: a mais nova das ja baixadas
    std::error_code e; std::vector<std::pair<uint32_t, fs::path>> v;
    for (auto &a : fs::directory_iterator(pasta(), e)) {
        unsigned x, y, z; if (swscanf_s(a.path().filename().c_str(), L"onda-totem-%u.%u.%u.dll", &x, &y, &z) != 3 || y > 999 || z > 999) continue;
        if (uint32_t n = x * 1000000 + y * 1000 + z; n > g.atual->versao && !ruim(n)) v.push_back({n, a.path()}); else if (n <= g.atual->versao) fs::remove(a.path(), e);
    }
    std::sort(v.rbegin(), v.rend());
    for (auto &[n, p] : v) if (por_em_prova(n), n) { if (auto m = abrir(p)) { g.atual = m; return; } aprovar(); fs::remove(p, e); }
}

// ------------------------------------------------------------------ buscar no site
static std::optional<std::string> baixar(const std::string &url, size_t limite) {
    std::wstring u(url.begin(), url.end()); wchar_t host[256] = {}, cam[512] = {}; std::optional<std::string> tudo;
    URL_COMPONENTS c{}; c.dwStructSize = sizeof c; c.lpszHostName = host; c.dwHostNameLength = 255; c.lpszUrlPath = cam; c.dwUrlPathLength = 511;
    if (!WinHttpCrackUrl(u.c_str(), 0, 0, &c)) return tudo;
    HINTERNET s = WinHttpOpen(L"onda-totem-obs/" VERSAO_TEXTO, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0), l = nullptr, r = nullptr; DWORD st = 0, n = sizeof st;
    if (s) WinHttpSetTimeouts(s, 5000, 5000, 5000, 5000), l = WinHttpConnect(s, host, c.nPort, 0);
    if (l) r = WinHttpOpenRequest(l, L"GET", cam, nullptr, nullptr, nullptr, c.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (r && WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr)
        && WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &st, &n, nullptr) && st == 200) {
        std::string d; char b[16384]; DWORD lido = 0; bool bem;
        while ((bem = WinHttpReadData(r, b, sizeof b, &lido)) && lido && d.size() <= limite && !g.saindo) d.append(b, lido);
        if (bem && !lido && d.size() <= limite) tudo = std::move(d);
    }
    for (HINTERNET h : {r, l, s}) if (h) WinHttpCloseHandle(h);
    return tudo;
}
static std::string origem() {                         // ao lado do endereco para onde o filtro ja manda; vazio: ninguem quer atualizar
    std::lock_guard l(g.tranca);
    for (auto c : g.filtros) { std::lock_guard m(c->tranca); if (size_t i = c->endereco.rfind('/'); c->sozinho && i != std::string::npos && i > 8) return c->endereco.substr(0, i) + "/filtro/"; }
    return "";
}
static bool ocupados() { std::lock_guard l(g.tranca); for (auto c : g.filtros) { std::lock_guard m(c->tranca); if (c->n->ocupado(c->dentro)) return true; } return false; }

// Pergunta ao site, baixa e confere. Devolve o miolo novo ja carregado, ou nullptr (nada novo, sem rede, ou recusado).
static const Nucleo *procurar() {
    std::string de = origem(); if (de.empty()) return nullptr;
    auto t = baixar(de + "versao.txt", 100); unsigned x, y, z; if (!t || sscanf_s(t->c_str(), "%u.%u.%u", &x, &y, &z) != 3 || y > 999 || z > 999) return nullptr;
    const uint32_t v = x * 1000000 + y * 1000 + z; if (v <= g.atual->versao || ruim(v)) return nullptr;
    const std::string nome = "onda-totem-" + por_extenso(v) + ".dll"; auto d = baixar(de + nome, 8 << 20);
    if (!d || conferir(*d) != v) { if (d) blog(LOG_AVISO, "[onda-totem] atualizacao %s sem assinatura valida", nome.c_str()); return nullptr; }
    std::error_code e; fs::create_directories(pasta(), e); const fs::path p = pasta() / nome, parte = pasta() / (nome + ".parte");
    { std::ofstream f(parte, std::ios::binary); if (!f.write(d->data(), (std::streamsize)d->size())) return nullptr; }
    fs::rename(parte, p, e); if (e) return nullptr;
    blog(LOG_NORMAL, "[onda-totem] versao %s baixada", por_extenso(v).c_str()); return abrir(p);
}
// Cria, no miolo novo, um filtro para cada um dos abertos, com as mesmas opcoes, e so depois desfaz os do miolo velho.
static void trocar(const Nucleo *novo) {
    std::vector<std::pair<const Nucleo *, void *>> velhos;
    {
        std::lock_guard l(g.tranca); g.atual = novo;
        for (auto c : g.filtros) {
            obs_data_t *s = obs_source_get_settings(c->fonte); novo->padroes(s); void *d = novo->criar(s, c->fonte); obs_data_release(s);
            std::lock_guard m(c->tranca); velhos.push_back({c->n, c->dentro}); c->n = novo; c->dentro = d;
        }
    }
    for (auto &[n, d] : velhos) n->destruir(d);       // fora das trancas: ele espera as proprias threads e a placa de video
    blog(LOG_NORMAL, "[onda-totem] agora na versao %s, sem fechar o OBS", por_extenso(novo->versao).c_str());
}
// A thread da atualizacao: acorda a cada segundo (ou a cada FOLGA, com uma versao pronta a espera da hora calma).
static void vigiar() {
    using relogio = std::chrono::steady_clock; auto pergunta = relogio::now(), desde = pergunta; const Nucleo *pronta = nullptr;
    while (true) {
        { std::unique_lock l(g.t_sono); if (g.sono.wait_for(l, std::chrono::seconds(pronta ? FOLGA : 1), [] { return g.saindo.load(); })) return; }
        const auto t = relogio::now(); if (g.em_prova && t - desde > std::chrono::seconds(PROVA)) aprovar();
        if (!pronta && t >= pergunta && !origem().empty()) pronta = procurar(), pergunta = relogio::now() + std::chrono::seconds(CADA);
        if (pronta && !g.saindo && !ocupados()) por_em_prova(pronta->versao), trocar(pronta), pronta = nullptr, desde = relogio::now();
    }
}

static void evento(int e, void *) { if (e == 17) g.saindo = true; }      // OBS_FRONTEND_EVENT_EXIT

// ------------------------------------------------------------------ o que o OBS chama
static void anotar(Casca *c, obs_data_t *s) { c->sozinho = obs_data_get_bool(s, "atualizar_sozinho"); c->endereco = obs_data_get_string(s, "endereco"); }
static bool toque(obs_properties_t *p, obs_property_t *q, void *d) { auto c = (Casca *)d; if (!c) return false; std::lock_guard l(c->tranca); return c->n->botao(c->dentro, p, obs_property_name(q)); }

extern "C" __declspec(dllexport) void obs_module_set_pointer(obs_module_t *) {}
extern "C" __declspec(dllexport) uint32_t obs_module_ver() { return 28u << 24; }
extern "C" __declspec(dllexport) const char *obs_module_name() { return "Onda do totem"; }
extern "C" __declspec(dllexport) const char *obs_module_description() { return "Mostra no site quem da party vai tomar o dano da onda do totem, pela imagem do jogo."; }
extern "C" __declspec(dllexport) void obs_module_unload() { { std::lock_guard l(g.t_sono); g.saindo = true; } g.sono.notify_all(); aprovar(); }
// O OBS chama uma vez, ao carregar a DLL: escolhe o miolo, registra o filtro "Onda do totem" e liga a thread da atualizacao.
extern "C" __declspec(dllexport) bool obs_module_load() {
    HMODULE eu = nullptr; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, (LPCWSTR)&obs_module_load, &eu);
    escolher();
    static obs_source_info i{};
    i.id = "onda_totem"; i.type = TIPO_FILTRO; i.output_flags = SAIDA_VIDEO;
    i.get_name = [](void *) { return "Onda do totem"; };
    i.create = [](obs_data_t *s, obs_source_t *f) -> void * {
        auto c = new Casca{f}; anotar(c, s); std::lock_guard l(g.tranca); c->n = g.atual; c->dentro = c->n->criar(s, f); g.filtros.insert(c); return c;
    };
    i.destroy = [](void *d) { auto c = (Casca *)d; { std::lock_guard l(g.tranca); g.filtros.erase(c); } c->n->destruir(c->dentro); delete c; };
    i.update = [](void *d, obs_data_t *s) { auto c = (Casca *)d; std::lock_guard l(c->tranca); anotar(c, s); c->n->configurar(c->dentro, s); };
    i.get_defaults = [](obs_data_t *s) {
        { std::lock_guard l(g.tranca); g.atual->padroes(s); } obs_data_set_default_bool(s, "atualizar_sozinho", true);
    };
    i.get_properties = [](void *d) {
        auto c = (Casca *)d; obs_properties_t *p; uint32_t v;
        if (c) { std::lock_guard l(c->tranca); p = c->n->opcoes(c->dentro, toque); v = c->n->versao; } else { std::lock_guard l(g.tranca); p = g.atual->opcoes(nullptr, toque); v = g.atual->versao; }
        obs_properties_add_bool(p, "atualizar_sozinho", "Atualizar sozinho"); obs_properties_add_text(p, "versao", ("Versão " + por_extenso(v)).c_str(), TEXTO_AVISO); return p;
    };
    i.video_render = [](void *d, gs_effect_t *) { auto c = (Casca *)d; { std::lock_guard l(c->tranca); c->n->quadro(c->dentro); } obs_source_skip_video_filter(c->fonte); };
    obs_register_source_s(&i, sizeof i);
    if (HMODULE f = GetModuleHandleW(L"obs-frontend-api.dll")) if (auto liga = (void (*)(void (*)(int, void *), void *))GetProcAddress(f, "obs_frontend_add_event_callback")) liga(evento, nullptr);
    std::thread(vigiar).detach();
    wchar_t aqui[600]; std::error_code e;             // o que o instalador deixou de lado ao trocar esta DLL com o OBS aberto
    if (DWORD n = GetModuleFileNameW(eu, aqui, 600); n && n < 600) for (auto &a : fs::directory_iterator(fs::path(aqui).parent_path(), e)) if (a.path().filename().wstring().find(L".dll.velha") != std::wstring::npos) fs::remove(a.path(), e);
    blog(LOG_NORMAL, "[onda-totem] versao %s", por_extenso(g.atual->versao).c_str());
    return true;
}
