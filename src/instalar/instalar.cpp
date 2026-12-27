// Poe o filtro no lugar, com o OBS aberto ou fechado: dois cliques e um aviso no fim. Sem janela e sem nada para escolher.
// So pede permissao de administrador se quem copiou a versao antiga foi um administrador. "/quieto": sem aviso, so o codigo de saida.
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <filesystem>
#include <string>
namespace fs = std::filesystem;

static std::wstring do_ambiente(const wchar_t *n) { wchar_t b[600]; DWORD t = GetEnvironmentVariableW(n, b, 600); return t && t < 600 ? b : L""; }
static bool aberto() {
    HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32W p{sizeof p}; bool achou = false;
    for (BOOL b = Process32FirstW(h, &p); b && !achou; b = Process32NextW(h, &p)) achou = !_wcsicmp(p.szExeFile, L"obs64.exe");
    CloseHandle(h); return achou;
}
static fs::path pasta_do_obs() {
    wchar_t b[600]; DWORD t = sizeof b;
    return RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\OBS Studio", nullptr, RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, nullptr, b, &t) ? fs::path() : fs::path(b);
}
// uma DLL em uso nao se apaga nem se escreve por cima, mas se renomeia; o filtro apaga as velhas quando abre
static bool sair_do_caminho(const fs::path &p) {
    std::error_code e; if (!fs::exists(p, e) || DeleteFileW(p.c_str())) return true;
    return MoveFileExW(p.c_str(), (p.wstring() + L".velha" + std::to_wstring(GetTickCount64())).c_str(), 0);
}
// Tira a DLL de dentro deste programa (recurso FILTRO) e a poe em `destino`: grava ao lado, com outro nome, e so entao troca,
// para nunca deixar meia DLL no lugar. Devolve 0 ou o erro do Windows.
static DWORD copiar(const fs::path &destino, const fs::path &repetida) {
    HRSRC r = FindResourceW(nullptr, L"FILTRO", MAKEINTRESOURCEW(10)); auto d = r ? LockResource(LoadResource(nullptr, r)) : nullptr; DWORD n = r ? SizeofResource(nullptr, r) : 0, foi = 0;
    if (!d) return ERROR_RESOURCE_DATA_NOT_FOUND;
    std::error_code e; fs::create_directories(destino.parent_path(), e); if (e) return e.value();
    const fs::path novo = destino.wstring() + L".nova"; HANDLE f = CreateFileW(novo.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return GetLastError();
    const bool bem = WriteFile(f, d, n, &foi, nullptr) && foi == n; const DWORD erro = bem ? 0 : GetLastError(); CloseHandle(f);
    if (!bem) return DeleteFileW(novo.c_str()), erro ? erro : ERROR_WRITE_FAULT;
    if (!sair_do_caminho(destino) || !MoveFileExW(novo.c_str(), destino.c_str(), 0)) { const DWORD x = GetLastError(); DeleteFileW(novo.c_str()); return x; }
    return repetida.empty() || sair_do_caminho(repetida) ? 0 : GetLastError();       // duas copias: o OBS ficaria com a velha
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR linha, int) {
    // DLL, so as do proprio Windows. Sem isto, um arquivo com nome de DLL do sistema posto na mesma pasta deste programa (em geral
    // a de Downloads) seria carregado por ele na hora de mostrar o aviso do fim, ou de pedir a permissao de administrador.
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    const std::wstring pedido = linha; const bool quieto = pedido.find(L"/quieto") != std::wstring::npos, elevado = pedido.find(L"/copiar") != std::wstring::npos;
    const auto diz = [&](const wchar_t *t, UINT i) { if (!quieto && !elevado) MessageBoxW(nullptr, t, L"Onda do totem", MB_OK | MB_SETFOREGROUND | i); };
    const std::wstring dados = do_ambiente(L"ProgramData"); if (dados.empty()) return ERROR_PATH_NOT_FOUND;
    const fs::path destino = fs::path(dados) / L"obs-studio" / L"plugins" / L"onda-totem" / L"bin" / L"64bit" / L"onda-totem.dll", obs = pasta_do_obs();
    fs::path repetida = obs.empty() ? fs::path() : obs / L"obs-plugins" / L"64bit" / L"onda-totem.dll"; std::error_code e; if (!repetida.empty() && !fs::exists(repetida, e)) repetida.clear();
    const bool primeira = !fs::exists(destino, e) && repetida.empty();
    DWORD r = copiar(destino, repetida);
    // sem permissao na pasta (a copia antiga foi posta por um administrador): roda de novo este mesmo programa, pedindo a permissao
    if (r == ERROR_ACCESS_DENIED && !elevado && !quieto) {
        wchar_t eu[600]; GetModuleFileNameW(nullptr, eu, 600); SHELLEXECUTEINFOW s{sizeof s}; s.fMask = SEE_MASK_NOCLOSEPROCESS; s.lpVerb = L"runas"; s.lpFile = eu; s.lpParameters = L"/copiar"; s.nShow = SW_SHOWNORMAL;
        if (ShellExecuteExW(&s) && s.hProcess) WaitForSingleObject(s.hProcess, INFINITE), GetExitCodeProcess(s.hProcess, &r), CloseHandle(s.hProcess); else r = GetLastError();
    }
    if (r) { diz((L"Não deu para instalar. Erro do Windows: " + std::to_wstring(r)).c_str(), MB_ICONERROR); return (int)r; }
    std::wstring t = aberto() ? L"Pronto. Feche o OBS e abra de novo." : obs.empty() ? L"O filtro está no lugar, mas não achei o OBS neste computador. Instale o OBS para usar." : L"Pronto. Abra o OBS.";
    if (primeira) t += L"\n\nNo OBS, clique com o botão direito na captura do jogo, em Filtros, no + e em Onda do totem. Depois escreva o código ou o nome da sala.";
    diz(t.c_str(), MB_ICONINFORMATION); return 0;
}
