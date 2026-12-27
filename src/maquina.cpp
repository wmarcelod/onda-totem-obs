// Mede o computador para o registro (maquina.h). Tudo aqui so le: nada muda no Windows nem no OBS.
#define NOMINMAX
#include <winsock2.h>
#include <ws2ipdef.h>
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_4.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <powrprof.h>
#include <psapi.h>
#include <algorithm>
#include <cmath>
#include <cwctype>
#include "maquina.h"
#include "obs_min.h"

std::string so_texto(const std::string &s) { std::string l; for (char c : s) if ((unsigned char)c >= 32 && c != '"' && c != '\\') l += c; return l; }

namespace {
std::string entre_aspas(const std::string &s) { return "\"" + so_texto(s) + "\""; }
std::string estreito(const wchar_t *w) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr); if (n < 2) return {};
    std::string s(n - 1, 0); WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
    while (!s.empty() && s.back() == ' ') s.pop_back(); return s;
}
std::string do_registro(const wchar_t *chave, const wchar_t *nome) {
    wchar_t b[256]; DWORD n = sizeof b; return RegGetValueW(HKEY_LOCAL_MACHINE, chave, nome, RRF_RT_REG_SZ, nullptr, b, &n) ? std::string() : estreito(b);
}
int numero_do_registro(HKEY raiz, const wchar_t *chave, const wchar_t *nome) {
    DWORD v = 0, n = sizeof v; return RegGetValueW(raiz, chave, nome, RRF_RT_REG_DWORD, nullptr, &v, &n) ? -1 : (int)v;
}
std::string so_nome(const char *caminho) { std::string s = caminho ? caminho : ""; return s.substr(s.find_last_of("/\\") + 1); }      // sem a pasta
uint64_t junta(FILETIME f) { return (uint64_t)f.dwHighDateTime << 32 | f.dwLowDateTime; }
std::string lista(std::initializer_list<double> v) { std::string s; char b[32]; for (double x : v) snprintf(b, sizeof b, "%s%.10g", s.empty() ? "" : ",", std::round(x * 10) / 10), s += b; return "[" + s + "]"; }

// As funcoes da obs.dll que so o registro usa. Procuradas na hora: se uma versao do OBS nao tiver alguma, so aquele numero falta, e o
// filtro continua carregando.
struct obs_output_t; struct video_t;
template <class F> F *da_obs(const char *nome) { static const HMODULE m = GetModuleHandleW(L"obs.dll"); return m ? (F *)GetProcAddress(m, nome) : nullptr; }
#define DA_OBS(tipo, nome, ...) static const auto nome = da_obs<tipo(__VA_ARGS__)>(#nome)
struct Video { const char *modulo; uint32_t fps, por, largura, altura, sai_l, sai_a; int formato; uint32_t placa; char resto[200]; };       // o comeco de obs_video_info
}

struct Maquina::Dentro {
    uint64_t cpu[3] = {}, antes_em = GetTickCount64(); std::vector<uint64_t> linhas; uint32_t desenhados = obs_get_total_frames(), atrasados = obs_get_lagged_frames(), codificados = 0, pulados = 0;
    struct Saida { std::string tipo; int quadros, perdidos; uint64_t bytes; double fila; }; std::vector<Saida> saidas;
    IDXGIAdapter3 *placa = nullptr; LUID luid{}; bool procurei = false;
    PDH_HQUERY consulta = nullptr; PDH_HCOUNTER motores = nullptr, desempenho = nullptr; bool medindo = false;

    Dentro() {
        // contadores do Windows: o uso de cada motor da placa e a velocidade do processador em relacao a nominal
        if (PdhOpenQueryW(nullptr, 0, &consulta) == ERROR_SUCCESS) {
            if (PdhAddEnglishCounterW(consulta, L"\\GPU Engine(*)\\Utilization Percentage", 0, &motores)) motores = nullptr;
            if (PdhAddEnglishCounterW(consulta, L"\\Processor Information(_Total)\\% Processor Performance", 0, &desempenho)) desempenho = nullptr;
        } else consulta = nullptr;
    }
    ~Dentro() { if (consulta) PdhCloseQuery(consulta); if (placa) placa->Release(); }

    // a placa em que o OBS desenha, que num notebook pode nao ser a do jogo
    void procurar_placa() {
        if (procurei) return; procurei = true; DA_OBS(void *, gs_get_device_obj); DA_OBS(int, gs_get_device_type); if (!gs_get_device_obj || !gs_get_device_type) return;
        IDXGIDevice *x = nullptr; IDXGIAdapter *a = nullptr; obs_enter_graphics();
        if (gs_get_device_type() == 2) if (auto *disp = (ID3D11Device *)gs_get_device_obj()) disp->QueryInterface(IID_PPV_ARGS(&x));       // 2: Direct3D 11
        obs_leave_graphics();
        if (x && SUCCEEDED(x->GetAdapter(&a))) { DXGI_ADAPTER_DESC e{}; a->GetDesc(&e); luid = e.AdapterLuid; a->QueryInterface(IID_PPV_ARGS(&placa)); }
        if (a) a->Release(); if (x) x->Release();
    }
    // [o OBS, todos] no motor 3D da placa do OBS e [o OBS, todos] no de codificar video, em %
    std::string uso_da_placa() {
        DWORD n = 0, itens = 0; if (!motores || PdhGetFormattedCounterArrayW(motores, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &n, &itens, nullptr) != PDH_MORE_DATA) return "null";
        std::vector<uint8_t> b(n); auto *v = (PDH_FMT_COUNTERVALUE_ITEM_W *)b.data(); if (PdhGetFormattedCounterArrayW(motores, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &n, &itens, v)) return "null";
        wchar_t meu[32], dela[48]; swprintf(meu, 32, L"pid_%lu_", GetCurrentProcessId()); swprintf(dela, 48, L"luid_0x%08lx_0x%08lx_", (unsigned long)luid.HighPart, luid.LowPart); double t[4] = {};
        for (DWORD i = 0; i < itens; i++) if (!v[i].FmtValue.CStatus || v[i].FmtValue.CStatus == PDH_CSTATUS_NEW_DATA) {
            std::wstring nome = v[i].szName; for (auto &c : nome) c = (wchar_t)std::towlower(c); if (placa && nome.find(dela) == std::wstring::npos) continue;
            const int k = nome.ends_with(L"engtype_3d") ? 0 : nome.find(L"engtype_videoencode") != std::wstring::npos ? 2 : -1; if (k < 0) continue;
            t[k + 1] += v[i].FmtValue.doubleValue; if (nome.starts_with(meu)) t[k] += v[i].FmtValue.doubleValue;
        }
        return lista({t[0], t[1], t[2], t[3]});
    }
};
Maquina::Maquina() : d(std::make_unique<Dentro>()) { minuto({}); }
Maquina::~Maquina() = default;

std::string Maquina::ficha() {
    static const wchar_t *NT = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", *CPU = L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", *BIOS = L"HARDWARE\\DESCRIPTION\\System\\BIOS";
    d->procurar_placa(); const std::string build = do_registro(NT, L"CurrentBuild");      // o ProductName do Windows 11 ainda diz 10
    std::string s = "{\"windows\":" + entre_aspas((atoi(build.c_str()) < 22000 ? "10 " : "11 ") + do_registro(NT, L"EditionID") + " " + do_registro(NT, L"DisplayVersion") + " " + build + "." + std::to_string(numero_do_registro(HKEY_LOCAL_MACHINE, NT, L"UBR")));
    s += ",\"model\":" + entre_aspas(do_registro(BIOS, L"SystemManufacturer") + " " + do_registro(BIOS, L"SystemProductName")) + ",\"cpu\":" + entre_aspas(do_registro(CPU, L"ProcessorNameString"));
    // nucleos: [logicos, fisicos, fisicos economicos]. Os economicos sao os mais lentos dos processadores hibridos
    DWORD n = 0; int fisicos = 0, lentos = 0, maior = 0; GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &n); std::vector<uint8_t> b(n); std::vector<int> classes;
    if (n && GetLogicalProcessorInformationEx(RelationProcessorCore, (SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *)b.data(), &n))
        for (DWORD i = 0; i < n; ) { auto *p = (SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *)(b.data() + i); classes.push_back(p->Processor.EfficiencyClass); i += p->Size; }
    for (int c : classes) maior = std::max(maior, c); for (int c : classes) fisicos++, lentos += c < maior;
    MEMORYSTATUSEX m{sizeof m}; GlobalMemoryStatusEx(&m); s += ",\"cores\":" + lista({(double)GetActiveProcessorCount(ALL_PROCESSOR_GROUPS), (double)fisicos, (double)lentos}) + ",\"mhz\":" + std::to_string(numero_do_registro(HKEY_LOCAL_MACHINE, CPU, L"~MHz")) + ",\"ram\":" + std::to_string(m.ullTotalPhys >> 20);
    // placas: [nome, MB de memoria, versao do driver, 1 se e a do OBS]
    std::string placas; IDXGIFactory1 *f = nullptr;
    if (SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&f)))) {
        IDXGIAdapter1 *a = nullptr;
        for (UINT i = 0; f->EnumAdapters1(i, &a) == S_OK; i++) {
            DXGI_ADAPTER_DESC1 e{}; a->GetDesc1(&e); LARGE_INTEGER v{}; a->CheckInterfaceSupport(__uuidof(IDXGIDevice), &v); a->Release(); if (e.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) continue; char t[80];
            snprintf(t, sizeof t, ",%llu,\"%d.%d.%d.%d\",%d]", (unsigned long long)(e.DedicatedVideoMemory >> 20), HIWORD(v.HighPart), LOWORD(v.HighPart), HIWORD(v.LowPart), LOWORD(v.LowPart), d->placa && !memcmp(&e.AdapterLuid, &d->luid, sizeof(LUID)));
            placas += (placas.empty() ? "[" : ",[") + entre_aspas(estreito(e.Description)) + t;
        }
        f->Release();
    }
    s += ",\"gpus\":[" + placas + "]";
    // telas: [largura, altura, Hz, pontos por polegada, 1 se e a principal]
    struct Telas { std::string s; HRESULT(WINAPI *dpi)(HMONITOR, int, UINT *, UINT *); } telas{}; const HMODULE sh = LoadLibraryExW(L"shcore.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); if (sh) telas.dpi = (decltype(telas.dpi))GetProcAddress(sh, "GetDpiForMonitor");
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR h, HDC, LPRECT, LPARAM p) -> BOOL {
        auto &t = *(Telas *)p; MONITORINFOEXW i{}; i.cbSize = sizeof i; DEVMODEW modo{}; modo.dmSize = sizeof modo; UINT x = 0, y = 0;
        if (GetMonitorInfoW(h, &i) && EnumDisplaySettingsW(i.szDevice, ENUM_CURRENT_SETTINGS, &modo)) { if (t.dpi) t.dpi(h, 0, &x, &y); t.s += (t.s.empty() ? "" : ",") + lista({(double)modo.dmPelsWidth, (double)modo.dmPelsHeight, (double)modo.dmDisplayFrequency, (double)x, (double)(i.dwFlags & MONITORINFOF_PRIMARY)}); }
        return TRUE; }, (LPARAM)&telas);
    if (sh) FreeLibrary(sh);
    s += ",\"screens\":[" + telas.s + "]";
    // hags: 2 com a placa de video organizando a propria fila. gamemode: 0 com o Modo de Jogo desligado. Sem o numero, vale o padrao do Windows
    if (int v = numero_do_registro(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers", L"HwSchMode"); v >= 0) s += ",\"hags\":" + std::to_string(v);
    if (int v = numero_do_registro(HKEY_CURRENT_USER, L"Software\\Microsoft\\GameBar", L"AutoGameModeEnabled"); v >= 0) s += ",\"gamemode\":" + std::to_string(v);
    GUID *plano = nullptr; if (!PowerGetActiveScheme(nullptr, &plano) && plano) { wchar_t nome[512] = {}; DWORD t = sizeof nome - 2; if (!PowerReadFriendlyName(nullptr, plano, nullptr, nullptr, (UCHAR *)nome, &t)) s += ",\"power\":" + entre_aspas(estreito(nome)); LocalFree(plano); }
    // rede: por onde sai para a internet (nada e enviado para descobrir): [tipo, adaptador, Mbit/s]
    DWORD qual = 0; MIB_IF_ROW2 r{}; if (!GetBestInterface(0x01010101, &qual)) { r.InterfaceIndex = qual; if (!GetIfEntry2(&r)) s += std::string(",\"net\":[\"") + (r.Type == IF_TYPE_IEEE80211 ? "wifi" : r.Type == IF_TYPE_ETHERNET_CSMACD ? "cabo" : "outra") + "\"," + entre_aspas(estreito(r.Description)) + "," + std::to_string(r.TransmitLinkSpeed / 1'000'000) + "]"; }
    s += ",\"obs\":{\"version\":" + entre_aspas(obs_get_version_string()); DA_OBS(bool, obs_get_video_info, Video *);
    if (Video v{}; obs_get_video_info && obs_get_video_info(&v)) s += ",\"graphics\":" + entre_aspas(so_nome(v.modulo)) + ",\"base\":" + lista({(double)v.largura, (double)v.altura}) + ",\"out\":" + lista({(double)v.sai_l, (double)v.sai_a}) + ",\"fps\":" + lista({v.por ? (double)v.fps / v.por : 0}) ;
    return s + ",\"priority\":" + std::to_string(GetPriorityClass(GetCurrentProcess())) + "}}";
}

std::string Maquina::minuto(const std::vector<void *> &linhas) {
    Dentro &e = *d; std::string s; const uint64_t t = GetTickCount64(); const double ms = std::max<double>(1, (double)(t - e.antes_em)); e.antes_em = t;
    // pc: % do processador que o OBS usou, % que o computador todo usou, % da memoria em uso
    FILETIME a, b, k, u, parado, nk, nu; MEMORYSTATUSEX m{sizeof m}; GlobalMemoryStatusEx(&m); const HANDLE eu = GetCurrentProcess();
    if (GetProcessTimes(eu, &a, &b, &k, &u) && GetSystemTimes(&parado, &nk, &nu)) {
        const uint64_t agora[3] = {junta(k) + junta(u), junta(parado), junta(nk) + junta(nu)}; const double todo = std::max<double>(1, (double)(agora[2] - e.cpu[2]));
        s += ",\"pc\":" + lista({std::round(100 * (agora[0] - e.cpu[0]) / todo), std::round(100 - 100 * (agora[1] - e.cpu[1]) / todo), (double)m.dwMemoryLoad}); std::copy(agora, agora + 3, e.cpu);
        FILETIME f; GetSystemTimeAsFileTime(&f); s += ",\"up\":" + lista({(junta(f) - junta(a)) / 6e8, t / 3.6e6});      // ha quanto o OBS (min) e o Windows (h) estao ligados
    }
    // mem: MB do OBS, MB livres no computador, e quantos objetos do Windows o OBS tem abertos
    PROCESS_MEMORY_COUNTERS_EX c{}; DWORD abertos = 0; GetProcessHandleCount(eu, &abertos); if (GetProcessMemoryInfo(eu, (PROCESS_MEMORY_COUNTERS *)&c, sizeof c)) s += ",\"mem\":" + lista({(double)(c.PrivateUsage >> 20), (double)(m.ullAvailPhys >> 20), (double)abertos});
    // threads: ms de processador do leitor, do carteiro e do arquivista
    std::vector<uint64_t> agora; std::string ts; for (size_t i = 0; i < linhas.size(); i++) { uint64_t v = 0; if (GetThreadTimes(linhas[i], &a, &b, &k, &u)) v = junta(k) + junta(u); agora.push_back(v); const uint64_t era = i < e.linhas.size() ? std::min(v, e.linhas[i]) : 0; ts += (ts.empty() ? "" : ",") + std::to_string((v - era) / 10000); } e.linhas = agora; s += ",\"threads\":[" + ts + "]";
    // gpu: %, como em uso_da_placa. cpuspeed: % da velocidade nominal; abaixo de 100 com o computador cheio e calor ou economia de energia
    if (e.consulta && !PdhCollectQueryData(e.consulta)) { if (e.medindo) { PDH_FMT_COUNTERVALUE v{}; s += ",\"gpu\":" + e.uso_da_placa(); if (e.desempenho && !PdhGetFormattedCounterValue(e.desempenho, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, nullptr, &v)) s += ",\"cpuspeed\":" + std::to_string((int)v.doubleValue); } e.medindo = true; }
    // vram: MB que o OBS usa e MB que o Windows reserva para ele; com a placa cheia o segundo cai e tudo fica lento
    if (DXGI_QUERY_VIDEO_MEMORY_INFO v{}; e.placa && SUCCEEDED(e.placa->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &v))) s += ",\"vram\":" + lista({(double)(v.CurrentUsage >> 20), (double)(v.Budget >> 20)});
    if (SYSTEM_POWER_STATUS p{}; GetSystemPowerStatus(&p) && !(p.BatteryFlag & 128) && p.BatteryLifePercent <= 100) s += ",\"battery\":" + lista({(double)p.ACLineStatus, (double)p.BatteryLifePercent});
    // frames: quadros que o OBS desenhou neste minuto e quantos atrasou; codificou e quantos pulou. frame: ms para desenhar um quadro
    DA_OBS(video_t *, obs_get_video); DA_OBS(uint32_t, video_output_get_total_frames, video_t *); DA_OBS(uint32_t, video_output_get_skipped_frames, video_t *); DA_OBS(uint64_t, obs_get_average_frame_time_ns); DA_OBS(double, obs_get_active_fps);
    const uint32_t q = obs_get_total_frames(), l = obs_get_lagged_frames(); uint32_t cod = 0, pul = 0; if (obs_get_video && video_output_get_total_frames && video_output_get_skipped_frames) if (video_t *v = obs_get_video()) cod = video_output_get_total_frames(v), pul = video_output_get_skipped_frames(v);
    s += ",\"frames\":" + lista({(double)(q - e.desenhados), (double)(l - e.atrasados), (double)(cod - std::min(cod, e.codificados)), (double)(pul - std::min(pul, e.pulados))}); e.desenhados = q; e.atrasados = l; e.codificados = cod; e.pulados = pul;
    if (obs_get_average_frame_time_ns && obs_get_active_fps) s += ",\"frame\":" + lista({obs_get_average_frame_time_ns() / 1e6, obs_get_active_fps()});
    // outputs: o que o OBS esta gravando ou transmitindo: [tipo, quadros, perdidos, kbit/s, % da fila de envio]
    DA_OBS(void, obs_enum_outputs, bool (*)(void *, obs_output_t *), void *); DA_OBS(const char *, obs_output_get_id, const obs_output_t *); DA_OBS(bool, obs_output_active, const obs_output_t *); DA_OBS(int, obs_output_get_total_frames, const obs_output_t *);
    DA_OBS(int, obs_output_get_frames_dropped, const obs_output_t *); DA_OBS(uint64_t, obs_output_get_total_bytes, const obs_output_t *); DA_OBS(float, obs_output_get_congestion, obs_output_t *);
    if (obs_enum_outputs && obs_output_get_id && obs_output_active && obs_output_get_total_frames && obs_output_get_frames_dropped && obs_output_get_total_bytes && obs_output_get_congestion) {
        std::vector<Dentro::Saida> v; obs_enum_outputs([](void *p, obs_output_t *o) { if (const char *id = obs_output_get_id(o); id && obs_output_active(o)) ((std::vector<Dentro::Saida> *)p)->push_back({id, obs_output_get_total_frames(o), obs_output_get_frames_dropped(o), obs_output_get_total_bytes(o), obs_output_get_congestion(o)}); return true; }, &v);
        std::string o; for (auto &x : v) {
            Dentro::Saida w{x.tipo, 0, 0, 0, 0}; for (auto &y : e.saidas) if (y.tipo == x.tipo && y.bytes <= x.bytes && y.quadros <= x.quadros) w = y;
            o += (o.empty() ? "[" : ",[") + entre_aspas(x.tipo) + "," + std::to_string(x.quadros - w.quadros) + "," + std::to_string(x.perdidos - w.perdidos) + "," + std::to_string((long long)((x.bytes - w.bytes) * 8 / ms)) + "," + std::to_string((int)std::lround(100 * x.fila)) + "]";
        }
        e.saidas = v; s += ",\"outputs\":[" + o + "]";
    }
    return s;
}

const char *Maquina::na_frente() {
    const HWND h = GetForegroundWindow(); DWORD de = 0; wchar_t t[8] = {}; if (!h) return "nenhuma";
    GetWindowThreadProcessId(h, &de); if (de == GetCurrentProcessId()) return "obs";        // antes do titulo: pedir o de uma janela do proprio OBS esperaria por ela
    return GetWindowTextW(h, t, 8) && !wcsncmp(t, L"Tibia", 5) ? "jogo" : "outra";
}
