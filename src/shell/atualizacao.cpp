// Aviso de atualização (Ajustes do Sistema > Geral > Atualização de Software > "Avisar quando houver atualização",
// ajuste avisar_atualizacao, ligado por padrão): 90 s depois de entrar e a cada 6 horas o Shell roda
// tools\atualizar-github.ps1 -Verificar numa thread. Se o GitHub tem uma versão mais nova que a instalada
// (bin\versao.txt), mostra uma notificação "Atualizações Disponíveis" uma vez por versão (atualizacao_avisada=).
// Clicar nela abre o Ajustes na página de Atualização de Software (notificacoes.cpp, OpenApp).
// Com "Instalar atualizações automaticamente" (atualizacao_automatica, desligado por padrão) a versão nova é
// baixada e instalada sozinha (o mesmo script, sem janela; instalar.ps1 -Atualizar -Silencioso troca só os
// programas e mantém os ajustes, e o WacOS fecha e abre de novo), com um aviso antes de começar (issue #102).
//
// A notificação é do Windows (vira o banner do Mac pela Central de Notificações): o remetente é o AUMID
// WacOS.Atualizacao, registrado em HKCU\Software\Classes\AppUserModelId\WacOS.Atualizacao (nome e ícone que o
// Windows mostra). O desinstalador apaga essa chave.
#include "shell.h"
#include "../comum/idioma.h"
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Data.Xml.Dom.h>
#include <winrt/Windows.UI.Notifications.h>
#include <mutex>
#include <string>
#include <thread>

namespace {

const wchar_t* AUMID = L"WacOS.Atualizacao";
HWND g_to = nullptr;
UINT g_msg = 0;
std::mutex g_mx;
std::wstring g_atual, g_novo;
int g_mudancas = 0;

std::wstring Root() { return shell::dir.substr(0, shell::dir.find_last_of(L'\\')); }

// Uma checagem (≈ 2 a 10 s, rede): atual= e novo= do script
void Checar() {
    // WacOS-disconnected: no internet access
    return;
}

void Registrar() {
    std::wstring key = std::wstring(L"Software\\Classes\\AppUserModelId\\") + AUMID;
    HKEY k = nullptr;
    DWORD disp = 0;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, key.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, &disp)) return;
    std::wstring name = Tr(L"Ajustes do Sistema");
    RegSetValueExW(k, L"DisplayName", 0, REG_SZ, (const BYTE*)name.c_str(), (DWORD)((name.size() + 1) * sizeof(wchar_t)));
    std::wstring icon = Root() + L"\\icones\\tahoe\\Settings.png";
    if (GetFileAttributesW(icon.c_str()) != INVALID_FILE_ATTRIBUTES)
        RegSetValueExW(k, L"IconUri", 0, REG_SZ, (const BYTE*)icon.c_str(), (DWORD)((icon.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(k);
    if (disp == REG_CREATED_NEW_KEY) Log(L"registro: criada HKCU\\%ls (remetente do aviso de atualização)", key.c_str());
}

std::wstring Xml(const std::wstring& s) {
    std::wstring o;
    for (wchar_t c : s) {
        if (c == L'&') o += L"&amp;"; else if (c == L'<') o += L"&lt;"; else if (c == L'>') o += L"&gt;"; else if (c == L'"') o += L"&quot;"; else o += c;
    }
    return o;
}

}  // namespace

void atualizacao::Start(HWND msgWnd) {
    g_to = msgWnd;
    g_msg = RegisterWindowMessageW(L"ShellAtualizacaoDisponivel");
    std::thread([] {
        Sleep(90 * 1000);  // depois de entrar: não disputa a rede e o disco com o login
        for (;;) {
            try { Checar(); } catch (...) {}
            Sleep(6 * 60 * 60 * 1000);
        }
    }).detach();
}

// Outros avisos do próprio WacOS pelo mesmo remetente (ex.: a tabela de ganchos cheia, janelas.cpp). Clicar abre o
// Ajustes (OpenApp em notificacoes.cpp), como o aviso de atualização.
void atualizacao::Avisar(const std::wstring& title, const std::wstring& body) {
    Registrar();
    std::wstring xml = L"<toast launch=\"aviso\"><visual><binding template=\"ToastGeneric\"><text>" + Xml(title) +
                       L"</text><text>" + Xml(body) + L"</text></binding></visual></toast>";
    try {
        winrt::Windows::Data::Xml::Dom::XmlDocument doc;
        doc.LoadXml(xml);
        winrt::Windows::UI::Notifications::ToastNotificationManager::CreateToastNotifier(AUMID).Show(winrt::Windows::UI::Notifications::ToastNotification(doc));
        Log(L"aviso do WacOS: %ls", title.c_str());
    } catch (winrt::hresult_error const& e) {
        Log(L"aviso do WacOS: notificação recusada (0x%08X %ls)", (unsigned)e.code(), e.message().c_str());
    } catch (...) {}
}

bool atualizacao::Handle(UINT m) {
    if (!g_msg || m != g_msg) return false;
    std::wstring atual, novo;
    int n = 0;
    { std::lock_guard<std::mutex> lk(g_mx); atual = g_atual; novo = g_novo; n = g_mudancas; }
    if (novo.empty()) return true;
    if (shell::Setting(L"atualizacao_automatica", L"0") != L"0") {  // baixar e instalar sozinho (issue #102)
        if (shell::Setting(L"atualizacao_avisada", L"") == novo) return true;  // uma tentativa por versão
        shell::SetSetting(L"atualizacao_avisada", novo);
        Log(L"atualização automática: instalando %ls (instalada %ls)", novo.c_str(), atual.c_str());
        Registrar();
        std::wstring corpo = L"WacOS " + novo + L" " + Tr(L"está sendo instalada automaticamente. O WacOS fecha e abre de novo para aplicar.");
        std::wstring xml = L"<toast launch=\"atualizacao\"><visual><binding template=\"ToastGeneric\"><text>" + Xml(Tr(L"Atualizações Disponíveis")) +
                           L"</text><text>" + Xml(corpo) + L"</text></binding></visual></toast>";
        try {
            winrt::Windows::Data::Xml::Dom::XmlDocument doc;
            doc.LoadXml(xml);
            winrt::Windows::UI::Notifications::ToastNotificationManager::CreateToastNotifier(AUMID).Show(winrt::Windows::UI::Notifications::ToastNotification(doc));
        } catch (...) {}
        std::thread([] {
            // o mesmo script do "Atualizar Agora", sem janela: baixa o pacote do GitHub, confere o SHA-256 e roda
            // instalar.ps1 -Atualizar -Silencioso (só troca os programas; os ajustes ficam como estavam). O WacOS
            // fecha e abre de novo no fim; se a rede falhar, a página do Ajustes continua instalando na mão.
            std::wstring script = Root() + L"\\tools\\atualizar-github.ps1";
            if (GetFileAttributesW(script.c_str()) == INVALID_FILE_ATTRIBUTES) return;
            std::wstring cmd = L"powershell.exe -NoProfile -ExecutionPolicy Bypass -File \"" + script + L"\"";
            STARTUPINFOW si{ sizeof(si) }; PROCESS_INFORMATION pi{};
            if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, nullptr, nullptr, &si, &pi)) return;
            WaitForSingleObject(pi.hProcess, 20 * 60 * 1000);  // download grande em rede lenta
            CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        }).detach();
        return true;
    }
    if (shell::Setting(L"avisar_atualizacao", L"1") == L"0") return true;
    if (shell::Setting(L"atualizacao_avisada", L"") == novo) return true;  // uma vez por versão
    shell::SetSetting(L"atualizacao_avisada", novo);
    Log(L"atualização: %ls disponível (instalada %ls, %d mudanças)", novo.c_str(), atual.c_str(), n);
    Registrar();
    std::wstring corpo = n > 0 ? (L"WacOS " + novo + L" " + Tr(L"está pronto para instalar") + L" (" + std::to_wstring(n) + (n == 1 ? Tr(L" mudança") : Tr(L" mudanças")) + L").")
                               : (L"WacOS " + novo + L" " + Tr(L"está pronto para instalar") + L".");
    std::wstring xml = L"<toast launch=\"atualizacao\"><visual><binding template=\"ToastGeneric\"><text>" + Xml(Tr(L"Atualizações Disponíveis")) +
                       L"</text><text>" + Xml(corpo) + L"</text></binding></visual></toast>";
    try {
        winrt::Windows::Data::Xml::Dom::XmlDocument doc;
        doc.LoadXml(xml);
        winrt::Windows::UI::Notifications::ToastNotificationManager::CreateToastNotifier(AUMID).Show(winrt::Windows::UI::Notifications::ToastNotification(doc));
    } catch (winrt::hresult_error const& e) {
        Log(L"atualização: notificação recusada (0x%08X %ls)", (unsigned)e.code(), e.message().c_str());
    } catch (...) {}
    return true;
}
