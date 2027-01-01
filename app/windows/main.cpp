// MeshLink PC - (c) 2026 F5PBG - GPL v3
// Fenetre, icone de notification, son et acces HTTPS sous Windows. Tout le reste est dans app/core.
#include "../core/App.h"
#include "../core/Draw.h"
#include "../core/Params.h"
#include "../core/Setup.h"
#include "Update.h"
#include <winsock2.h>
#include <windows.h>
#include <dwmapi.h>
#include <mmsystem.h>
#include <shellapi.h>
#include <shlobj.h>
#include <winhttp.h>
#include <algorithm>
#define NAME L"MeshLink PC V" VERSION L"   @F5PBG 2026"
#define WM_TRAY (WM_APP + 1)
#define WM_WAKE (WM_APP + 2)
static HWND win;
static bool full, demo, hidden, quiet;
static WINDOWPLACEMENT place = {sizeof(place)};
static struct Prefs { uint32_t magic; int32_t x, y; uint8_t step, front, notes, tray, usb, told, unused, manual; } prefs = {0x4D4C5057, INT32_MIN, 0, 12, 0, 1, 0, 0, 0, 0, 0}; // step x 60 = cote de la fenetre
static const wchar_t *RUN = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";

static std::wstring wide(const std::string &s) { std::wstring w(s.size() + 1, 0); w.resize(MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], (int)w.size())); return w; }
static std::string utf8(const std::wstring &w) { std::string s(w.size() * 3 + 1, 0); s.resize(WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], (int)s.size(), nullptr, nullptr)); return s; }
static void savePrefs(void) { appSave("fenetre", std::string((const char *)&prefs, sizeof(prefs))); }

// Port USB de l'ecran (puce CH340), seulement si son second processeur est bien la
static std::wstring usbPort(const wchar_t *id)
{
    std::wstring r;
    HKEY k, d, p;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, (std::wstring(L"SYSTEM\\CurrentControlSet\\Enum\\USB\\") + id).c_str(), 0, KEY_READ, &k)) return r;
    wchar_t n[256], v[64], t[64];
    for (DWORD i = 0, l = 256; r.empty() && !RegEnumKeyExW(k, i, n, &l, nullptr, nullptr, nullptr, nullptr); i++, l = 256) {
        if (RegOpenKeyExW(k, n, 0, KEY_READ, &d)) continue;
        DWORD z = sizeof(v);
        if (!RegGetValueW(d, L"Device Parameters", L"PortName", RRF_RT_REG_SZ, nullptr, v, &z) && !RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DEVICEMAP\\SERIALCOMM", 0, KEY_READ, &p)) {
            for (DWORD j = 0, a = 256, b = sizeof(t); !RegEnumValueW(p, j, n, &a, nullptr, nullptr, (BYTE *)t, &b); j++, a = 256, b = sizeof(t)) if (!lstrcmpiW(t, v)) r = v;
            RegCloseKey(p);
        }
        RegCloseKey(d);
    }
    RegCloseKey(k);
    return r;
}
std::string serialPort(void) { return usbPort(L"VID_2886&PID_0050&MI_00").empty() && usbPort(L"VID_2886&PID_0050").empty() ? "" : utf8(usbPort(L"VID_1A86&PID_7523")); }

// ---------------------------------------------------------------- son
static HWAVEOUT wave;
static WAVEHDR head[4];
static int16_t pcm[4][1764]; // 40 ms chacun
static volatile bool playing;
static void CALLBACK played(HWAVEOUT, UINT m, DWORD_PTR, DWORD_PTR p, DWORD_PTR) { if (m == WOM_DONE && playing) PostMessageW(win, WM_WAKE, p, 0); }
static void feed(WAVEHDR *h)
{
    if (!playing || !wave) return;
    toneFill((int16_t *)h->lpData, h->dwBufferLength / 2);
    waveOutWrite(wave, h, sizeof(*h));
}

struct Windows : Platform {
    bool get(const std::string &url, std::string &out) override { return read(url, nullptr, out); }
    bool post(const std::string &url, const std::string &body, std::string &out) override { return read(url, &body, out); }
    bool read(const std::string &url, const std::string *body, std::string &out)
    {
        out.clear();
        const int code = webRead(wide(url), [&](const char *b, size_t n) { out.append(b, n); return out.size() < 500000; }, body);
        if (code != 200) { // le nom du serveur seulement : l'adresse complete contient la position
            const size_t a = url.find("//") + 2;
            appLog(("reponse " + std::to_string(code) + " de " + url.substr(a, url.find('/', a) - a)).c_str());
        }
        return code == 200 && !out.empty();
    }
    NOTIFYICONDATAW icon(UINT flags)
    {
        NOTIFYICONDATAW d = {sizeof(d)};
        d.hWnd = win; d.uID = 1; d.uFlags = flags; d.uCallbackMessage = WM_TRAY;
        d.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1));
        lstrcpynW(d.szTip, L"MeshLink PC", 128);
        return d;
    }
    void bubble(const std::wstring &t, const std::wstring &x)
    {
        if (quiet) return;
        NOTIFYICONDATAW d = icon(NIF_INFO);
        lstrcpynW(d.szInfoTitle, t.c_str(), 64);
        lstrcpynW(d.szInfo, x.c_str(), 256);
        d.dwInfoFlags = NIIF_USER | NIIF_NOSOUND;
        Shell_NotifyIconW(NIM_MODIFY, &d);
    }
    void notify(const std::string &t, const std::string &x) override { if (prefs.notes) bubble(wide(t), wide(x)); }
    void sound(bool on) override
    {
        if (quiet) return;
        if (on) {
            WAVEFORMATEX f = {WAVE_FORMAT_PCM, 1, 44100, 88200, 2, 16, 0};
            if (waveOutOpen(&wave, WAVE_MAPPER, &f, (DWORD_PTR)played, 0, CALLBACK_FUNCTION)) { wave = nullptr; return; }
            playing = true;
            for (int i = 0; i < 4; i++) { head[i] = {}; head[i].lpData = (char *)pcm[i]; head[i].dwBufferLength = sizeof(pcm[i]); waveOutPrepareHeader(wave, &head[i], sizeof(WAVEHDR)); feed(&head[i]); }
        } else if (wave) {
            playing = false;
            waveOutReset(wave);
            for (auto &h : head) waveOutUnprepareHeader(wave, &h, sizeof(WAVEHDR));
            waveOutClose(wave);
            wave = nullptr;
        }
    }
    bool foreground(void) override { return !hidden && GetForegroundWindow() == win && !IsIconic(win); }
    const char *icon(void) override { return "\uE121"; }
    void copy(const std::string &s, bool secret) override
    {
        const std::wstring w = wide(s);
        if (!OpenClipboard(win)) return;
        EmptyClipboard();
        auto give = [](UINT f, const void *p, size_t n) { if (HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, n)) { memcpy(GlobalLock(g), p, n); GlobalUnlock(g); if (!SetClipboardData(f, g)) GlobalFree(g); } };
        give(CF_UNICODETEXT, w.c_str(), (w.size() + 1) * 2);
        const DWORD no = 0;
        if (secret) for (auto n : {L"ExcludeClipboardContentFromMonitorProcessing", L"CanIncludeInClipboardHistory", L"CanUploadToCloudClipboard"}) give(RegisterClipboardFormatW(n), &no, sizeof(no));
        CloseClipboard();
    }
    void paste(void) override
    {
        if (!OpenClipboard(win)) return;
        std::wstring t;
        if (HANDLE g = GetClipboardData(CF_UNICODETEXT)) if (auto *p = (const wchar_t *)GlobalLock(g)) { t = p; GlobalUnlock(g); }
        CloseClipboard();
        while (!t.empty() && t.back() <= 32) t.pop_back(); // fin de ligne copiee avec le texte
        for (auto &c : t) if (c < 32) c = ' ';
        if (t.size() > 250) t.resize(250); // plus long qu'aucun reglage : la saisie le dira
        if (!t.empty() || face->current() == RadioFace::Device) face->typed(utf8(t).c_str());
    }
    static bool atStart(void) { DWORD z = 0; return !RegGetValueW(HKEY_CURRENT_USER, RUN, L"MeshLinkPC", RRF_RT_REG_SZ, nullptr, nullptr, &z); }
    static void setSize(int step, bool f);
    static void setFront(bool on)
    {
        prefs.front = on;
        SetWindowPos(win, on ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    bool option(int i, RadioFace::Host::Option &o) override
    {
        switch (i) {
        case 0: o = {"Appareil relié", {"Boîtier Ethernet", "Écran en USB"}, prefs.usb}; break;
        case 1: o = {"Toujours au premier plan", {"Oui", "Non"}, !prefs.front}; break;
        case 2: o = {"Taille de la fenêtre", {"Petite", "Moyenne", "Grande", "Plein écran"}, full ? 3 : prefs.step == 8 ? 0 : prefs.step == 12 ? 1 : prefs.step == 16 ? 2 : -1}; break;
        case 3: o = {"Message reçu, fenêtre derrière une autre", {"Notification", "Rien"}, !prefs.notes}; break;
        case 4: o = {"À la fermeture de la fenêtre", {"Quitter", "Rester près de l'heure"}, prefs.tray}; break;
        case 5: o = {"Démarrer avec Windows", {"Oui", "Non"}, !atStart()}; break;
        case 6: { static std::string t; t = demo ? "Mises à jour, version " VERSION : updateText(); o = {t.c_str(), {"Automatiques", "Manuelles", "Chercher"}, prefs.manual}; break; }
        default: return false;
        }
        return true;
    }
    void setOption(int i, int v) override
    {
        switch (i) {
        case 0: if (prefs.usb != v) { prefs.usb = v; mesh.serial = v != 0; mesh.restart(); } break;
        case 1: setFront(v == 0); break;
        case 2: setSize(v == 3 ? prefs.step : 8 + 4 * v, v == 3); break;
        case 3: prefs.notes = v == 0; break;
        case 4: prefs.tray = v; break;
        case 6: if (v == 2) { if (!demo) updateNow(); } else { prefs.manual = v; updateAuto = v == 0; } break;
        case 5: {
            HKEY k;
            if (demo || RegCreateKeyExW(HKEY_CURRENT_USER, RUN, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr)) break;
            wchar_t p[MAX_PATH];
            GetModuleFileNameW(nullptr, p, MAX_PATH);
            const std::wstring c = L"\"" + std::wstring(p) + L"\" /reduit";
            if (v == 0) RegSetValueExW(k, L"MeshLinkPC", 0, REG_SZ, (const BYTE *)c.c_str(), (DWORD)(c.size() + 1) * 2);
            else RegDeleteValueW(k, L"MeshLinkPC");
            RegCloseKey(k);
        }
        }
        savePrefs();
    }
} os;

// ---------------------------------------------------------------- fenetre
static RECT outer(int cx, int cy)
{
    RECT r = {0, 0, cx, cy};
    AdjustWindowRectExForDpi(&r, GetWindowLongW(win, GWL_STYLE), FALSE, 0, GetDpiForWindow(win));
    return {0, 0, r.right - r.left, r.bottom - r.top};
}
void Windows::setSize(int step, bool f)
{
    if (f != full) {
        full = f;
        if (f) {
            GetWindowPlacement(win, &place);
            MONITORINFO m = {sizeof(m)};
            GetMonitorInfoW(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), &m);
            SetWindowLongW(win, GWL_STYLE, WS_POPUP | WS_VISIBLE);
            SetWindowPos(win, HWND_TOP, m.rcMonitor.left, m.rcMonitor.top, m.rcMonitor.right - m.rcMonitor.left, m.rcMonitor.bottom - m.rcMonitor.top, SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
            return;
        }
        SetWindowLongW(win, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        SetWindowPlacement(win, &place);
        setFront(prefs.front);
    }
    prefs.step = step;
    RECT r = outer(step * 60, step * 60), w;
    MONITORINFO m = {sizeof(m)};
    GetMonitorInfoW(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), &m);
    GetWindowRect(win, &w);
    const LONG x = std::max(m.rcWork.left, std::min(w.left, m.rcWork.right - r.right)), y = std::max(m.rcWork.top, std::min(w.top, m.rcWork.bottom - r.bottom)); // entiere a l'ecran
    ShowWindow(win, SW_SHOWNOACTIVATE);
    SetWindowPos(win, nullptr, x, y, r.right, r.bottom, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}
static RECT inside(void) // le carre dessine, au milieu de la fenetre
{
    RECT c;
    GetClientRect(win, &c);
    const int x = ((int)c.right - canvas.size) / 2, y = ((int)c.bottom - canvas.size) / 2;
    return {x, y, x + canvas.size, y + canvas.size};
}
static void aim(LPARAM l)
{
    const RECT r = inside();
    pointer.x = std::max(0, std::min(479, ((int)(short)LOWORD(l) - (int)r.left) * 480 / canvas.size));
    pointer.y = std::max(0, std::min(479, ((int)(short)HIWORD(l) - (int)r.top) * 480 / canvas.size));
}
static void paint(HDC d)
{
    static std::vector<uint32_t> b;
    const RECT r = inside();
    RECT c;
    GetClientRect(win, &c);
    const uint32_t k = (uint32_t)(dim * 256 + .5f), back = 0x080c10;
    const uint32_t *p = canvas.px.data();
    if (k < 256) {
        b.resize(canvas.px.size());
        for (size_t i = 0; i < b.size(); i++) b[i] = ((p[i] & 0xff00ff) * k >> 8 & 0xff00ff) | ((p[i] & 0xff00) * k >> 8 & 0xff00);
        p = b.data();
    }
    BITMAPINFO i = {{sizeof(BITMAPINFOHEADER), canvas.size, -canvas.size, 1, 32, BI_RGB}};
    SetDIBitsToDevice(d, r.left, r.top, canvas.size, canvas.size, 0, 0, 0, canvas.size, p, &i, DIB_RGB_COLORS);
    ExcludeClipRect(d, r.left, r.top, r.right, r.bottom);
    HBRUSH h = CreateSolidBrush(RGB((back >> 16 & 255) * k >> 8, (back >> 8 & 255) * k >> 8, (back & 255) * k >> 8));
    FillRect(d, &c, h);
    DeleteObject(h);
}
static void restore(void)
{
    hidden = false;
    ShowWindow(win, IsIconic(win) ? SW_RESTORE : SW_SHOW);
    SetForegroundWindow(win);
}
static void menu(void)
{
    POINT p;
    GetCursorPos(&p);
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, 1, L"Ouvrir");
    AppendMenuW(m, MF_STRING | (prefs.front ? MF_CHECKED : 0), 2, L"Toujours au premier plan");
    HMENU roll = CreatePopupMenu(); // detruit avec le menu
    for (int i = 0; i < RadioFace::ROLLS; i++) AppendMenuW(roll, MF_STRING | (face->rolling() == i ? MF_CHECKED : 0), 10 + i, (L"Toutes les " + wide(RadioFace::rollName(i))).c_str());
    AppendMenuW(roll, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(roll, MF_STRING | (face->rolling() < 0 ? MF_GRAYED : 0), 20, L"Arrêter");
    AppendMenuW(m, MF_POPUP | (face->rolling() >= 0 ? MF_CHECKED : 0), (UINT_PTR)roll, L"Défilement des pages");
    AppendMenuW(m, MF_STRING, 3, L"Ouvrir le journal");
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, 4, L"Quitter");
    SetMenuDefaultItem(m, 1, FALSE);
    SetForegroundWindow(win);
    const int c = TrackPopupMenu(m, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, p.x, p.y, 0, win, nullptr);
    DestroyMenu(m);
    if (c == 1) restore();
    if (c == 2) { Windows::setFront(!prefs.front); savePrefs(); if (face->current() == RadioFace::App) face->show(RadioFace::App); }
    if (c == 3) ShellExecuteW(nullptr, L"open", L"notepad.exe", (L"\"" + wide(os.dir) + L"journal.txt\"").c_str(), nullptr, SW_SHOW);
    if (c >= 10 && c < 10 + RadioFace::ROLLS) { if (hidden) restore(); face->rollGo(c - 10); }
    if (c == 20) face->rollStop();
    if (c == 4) DestroyWindow(win);
}
static bool picture(const std::wstring &p) // BMP 32 bits du dessin, pour les controles
{
    BITMAPFILEHEADER f = {0x4D42, (DWORD)(54 + canvas.px.size() * 4), 0, 0, 54};
    BITMAPINFOHEADER i = {40, canvas.size, -canvas.height, 1, 32};
    FILE *o = _wfopen(p.c_str(), L"wb");
    if (!o) return false;
    fwrite(&f, 14, 1, o); fwrite(&i, 40, 1, o); fwrite(canvas.px.data(), 4, canvas.px.size(), o);
    return !fclose(o);
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    static UINT bar = RegisterWindowMessageW(L"TaskbarCreated");
    switch (m) {
    case WM_PAINT: { PAINTSTRUCT p; BeginPaint(h, &p); paint(p.hdc); EndPaint(h, &p); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_SIZE: {
        if (w == SIZE_MINIMIZED) return 0;
        const int s = std::min(LOWORD(l), HIWORD(l)) / 60;
        if (!full && w == SIZE_RESTORED && s >= 4 && IsWindowVisible(h)) prefs.step = (uint8_t)std::min(s, 200);
        drawResize(s);
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_SIZING: { // garde la fenetre carree, par pas de 60 points : le dessin tombe juste
        RECT &r = *(RECT *)l;
        const RECT o = outer(0, 0);
        const int cx = r.right - r.left - o.right, cy = r.bottom - r.top - o.bottom;
        int s = (w == WMSZ_LEFT || w == WMSZ_RIGHT ? cx : w == WMSZ_TOP || w == WMSZ_BOTTOM ? cy : std::max(cx, cy)) + 30;
        s = std::max(6, s / 60) * 60;
        if (w == WMSZ_LEFT || w == WMSZ_TOPLEFT || w == WMSZ_BOTTOMLEFT) r.left = r.right - s - o.right; else r.right = r.left + s + o.right;
        if (w == WMSZ_TOP || w == WMSZ_TOPLEFT || w == WMSZ_TOPRIGHT) r.top = r.bottom - s - o.bottom; else r.bottom = r.top + s + o.bottom;
        return TRUE;
    }
    case WM_DPICHANGED: { const RECT r = outer(prefs.step * 60, prefs.step * 60); if (!full) SetWindowPos(h, nullptr, ((RECT *)l)->left, ((RECT *)l)->top, r.right, r.bottom, SWP_NOZORDER | SWP_NOACTIVATE); return 0; }
    case WM_ACTIVATE: if (LOWORD(w) != WA_INACTIVE && mesh.state == Mesh::Taken) mesh.restart(); break; // l'utilisateur est la : reprendre l'appareil laisse a un autre
    case WM_LBUTTONDOWN: SetCapture(h); aim(l); appPress(true); return 0;
    case WM_MOUSEMOVE: aim(l); return 0;
    case WM_LBUTTONUP: aim(l); appPress(false); ReleaseCapture(); return 0;
    case WM_CAPTURECHANGED: appPress(false); return 0;
    case WM_RBUTTONUP: menu(); return 0;
    case WM_MOUSEWHEEL: appWheel((short)HIWORD(w) / 2); return 0;
    case WM_KEYDOWN:
        if (w == VK_F11) { os.setOption(2, full ? (prefs.step == 8 ? 0 : prefs.step == 16 ? 2 : 1) : 3); return 0; }
        if (w == VK_F12 && quiet) { picture(wide(os.dir) + L"vue.bmp"); return 0; } // essais (/local) : image de la page
        if (w == VK_ESCAPE) { if (full && face->current() == RadioFace::Home) Windows::setSize(prefs.step, false); else face->back(); return 0; }
        if (w == 'V' && GetKeyState(VK_CONTROL) < 0) os.paste();
        if ((w == VK_LEFT || w == VK_RIGHT) && !(l >> 30 & 1)) { lv_display_trigger_activity(nullptr); face->turn(w == VK_RIGHT); } // horloge, minuteur, meteo, carte
        return 0;
    case WM_CHAR: {
        static wchar_t high;
        if (w >= 0xD800 && w < 0xDC00) { high = (wchar_t)w; return 0; }
        std::wstring t(1, (wchar_t)w);
        if (w >= 0xDC00 && w < 0xE000) t = {high, (wchar_t)w};
        lv_display_trigger_activity(nullptr);
        if (w >= 32 && w != 127) face->typed(utf8(t).c_str());
        else if (w == 8) face->typed("\b");
        else if (w == 13 || w == 9) face->typed(w == 9 ? "\t" : "\r");
        return 0;
    }
    case WM_WAKE: feed((WAVEHDR *)w); return 0;
    case WM_TRAY:
        if (LOWORD(l) == WM_LBUTTONUP || LOWORD(l) == NIN_BALLOONUSERCLICK) restore();
        if (LOWORD(l) == WM_RBUTTONUP) menu();
        return 0;
    case WM_TIMER: return 0;
    case WM_POWERBROADCAST: if (w == PBT_APMRESUMEAUTOMATIC && !demo) mesh.restart(); return TRUE; // reveil du PC
    case WM_CLOSE:
        if (prefs.tray && !demo) {
            hidden = true;
            ShowWindow(h, SW_HIDE);
            if (!prefs.told) { prefs.told = 1; os.bubble(L"MeshLink PC reste ouvert", L"Cliquez sur son icône pour le rouvrir, ou à droite pour le quitter."); savePrefs(); }
        } else DestroyWindow(h);
        return 0;
    case WM_DESTROY: {
        if (full) Windows::setSize(prefs.step, false);
        WINDOWPLACEMENT q = {sizeof(q)};
        GetWindowPlacement(h, &q);
        prefs.x = q.rcNormalPosition.left; prefs.y = q.rcNormalPosition.top;
        savePrefs();
        NOTIFYICONDATAW d = os.icon(0);
        Shell_NotifyIconW(NIM_DELETE, &d);
        PostQuitMessage(0);
        return 0;
    }
    }
    if (m == bar && bar) { NOTIFYICONDATAW d = os.icon(NIF_ICON | NIF_TIP | NIF_MESSAGE); Shell_NotifyIconW(NIM_ADD, &d); }
    return DefWindowProcW(h, m, w, l);
}
static void put(const std::wstring &p, const std::string &s) { if (FILE *o = _wfopen(p.c_str(), L"wb")) { fwrite(s.data(), 1, s.size(), o); fclose(o); } }
static int tests(const std::wstring &file)
{
    std::string r;
    int bad = 0;
    auto ok = [&](bool v, const char *n) { r += std::string(v ? "OK     " : "ECHEC  ") + n + "\r\n"; bad += !v; };
    double a, b;
    ok(placeOf("JN18", a, b) && a == 48.5 && b == 3, "locator court");
    ok(placeOf(" jn18eu ", a, b) && fabs(a - 48.854) < .01 && fabs(b - 2.375) < .01, "locator long");
    ok(placeOf("-21.1, 55,5", a, b) && a == -21.1 && b == 55.5, "latitude et longitude");
    ok(placeOf("48.85,2.35", a, b) && a == 48.85 && b == 2.35, "latitude et longitude sans espace");
    ok(!placeOf("Paris", a, b) && !placeOf("", a, b) && !placeOf("48.85", a, b) && !placeOf("99, 2", a, b), "position refusee");
    Gateway g;
    g.call = "F0ABC"; g.shortName = "ABCG"; g.place = "JN18eu";
    ok(gatewayCheck(g).empty(), "reglages acceptes");
    g.user = "x"; ok(!gatewayCheck(g).empty(), "compte incomplet refuse");
    g.user = ""; g.shortName = "ABCDE"; ok(!gatewayCheck(g).empty(), "nom court trop long refuse");
    updateTests(ok);
    paramsTests(ok);
    put(file, r + (bad ? "DES ECHECS" : "TOUT EST BON"));
    return bad;
}
static int rewrite(const std::wstring &file) // ne change rien, s'arrete si quelque chose devait changer
{
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);
    HANDLE turn = CreateMutexW(nullptr, FALSE, L"Local\\MeshLinkReglage"); // MeshLink PC laisse l'appareil
    Sleep(1500);
    std::string r;
    mesh.log = [&](const char *s) { r += s; r += "\r\n"; };
    Gateway g;
    std::vector<std::string> c;
    std::string e = gatewayRead(mesh, g);
    if (e.empty()) { r += g.about + ", compte enregistre : " + (g.hasAccount ? "oui" : "non") + ", source de la position " + std::to_string(g.source) + "\r\n"; e = gatewayChanges(mesh, g, c); }
    for (auto &x : c) r += "changerait : " + x + "\r\n";
    const DWORD t = GetTickCount();
    if (e.empty() && c.empty()) { e = gatewayWrite(mesh, g); r += "ecrit, redemarre et relu en " + std::to_string((GetTickCount() - t) / 1000) + " s\r\n"; }
    put(file, r + (e.empty() ? c.empty() ? "OK" : "RIEN ECRIT" : "ERREUR " + e));
    CloseHandle(turn);
    return !e.empty();
}
static int device(const std::wstring &file, bool all)
{
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);
    HANDLE turn = mesh.here ? nullptr : CreateMutexW(nullptr, FALSE, L"Local\\MeshLinkReglage");
    if (turn) Sleep(1500);
    if (mesh.here) mesh.address = "127.0." + std::to_string(mesh.here >> 8 & 255) + ".1";
    std::string r;
    mesh.log = [&](const char *s) { r += std::string("       ") + s + "\r\n"; };
    const int bad = paramsTrial(r, all && mesh.here); // tout modifier : sur un faux appareil seulement
    put(file, r + (bad ? "DES ECHECS" : "TOUT EST BON"));
    if (turn) CloseHandle(turn);
    return bad;
}
// /meshtastic fichier : lit tous les reglages de l'appareil et en reecrit un a l'identique ; avec /local et /tout, sur un faux appareil de ce PC, les modifie tous puis les remet
// /demo : station fictive ; /reduit : pres de l'heure ; /photo dossier [/haut 930] : image de chaque page ; /diag fichier [/duree secondes] [/prive station texte] : etat apres 45 s, avec un message prive d'essai ; /donnees dossier : autres reglages ; /local [n.r] : ne sort pas de ce PC (adresse 127.0.n.r, port 4414 pour la liaison pretee), sans son ni notification ; /test fichier : essais internes ; /regler fichier : reecrit a l'identique les reglages de la passerelle ; /depot adresse : faux serveur de mises a jour, sur ce PC ; /telephone : tient le role du telephone, se relie directement et prete sa liaison ; /seul : sans la preter ; /isole : injoignable ; /courtoisie secondes : place laissee a un autre programme
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int)
{
    int n;
    wchar_t **a = CommandLineToArgvW(GetCommandLineW(), &n);
    std::wstring photo, diag, text, data, trial, same, settings;
    uint32_t who = 0;
    bool small = false, every = false, alone = false, apart = false;
    int step = 0, tall = 480;
    DWORD lasts = 45000;
    for (int i = 1; i < n; i++) {
        const std::wstring k = a[i];
        if (k == L"/demo") demo = true;
        else if (k == L"/reduit") small = true;
        else if (k == L"/photo" && i + 1 < n) photo = a[++i];
        else if (k == L"/diag" && i + 1 < n) diag = a[++i];
        else if (k == L"/prive" && i + 2 < n) { who = wcstoul(a[i + 1], nullptr, 16); text = a[i + 2]; i += 2; }
        else if (k == L"/duree" && i + 1 < n) lasts = _wtoi(a[++i]) * 1000;
        else if (k == L"/haut" && i + 1 < n) tall = _wtoi(a[++i]);
        else if (k == L"/donnees" && i + 1 < n) data = a[++i];
        else if (k == L"/test" && i + 1 < n) trial = a[++i];
        else if (k == L"/regler" && i + 1 < n) same = a[++i];
        else if (k == L"/depot" && i + 1 < n) { updateServer(a[++i]); mesh.hold = true; }
        else if (k == L"/local") { quiet = true; mesh.door = 4414; int x = 0, y = 1; if (i + 1 < n && swscanf(a[i + 1], L"%d.%d", &x, &y) == 2) i++; mesh.here = 0x7F000000 | (x & 255) << 8 | (y & 255); }
        else if (k == L"/telephone") mesh.phone = mesh.share = true;
        else if (k == L"/seul") alone = true;
        else if (k == L"/isole") apart = true;
        else if (k == L"/courtoisie" && i + 1 < n) mesh.courtesy = _wtoi(a[++i]) * 1000;
        else if (k == L"/taille" && i + 1 < n) step = _wtoi(a[++i]);
        else if (k == L"/tout") every = true;
        else if (k == L"/meshtastic" && i + 1 < n) settings = a[++i];
    }
    if (!trial.empty()) return tests(trial);
    if (!same.empty()) return rewrite(same);
    if (!settings.empty()) return device(settings, every);
    HANDLE only = data.empty() ? CreateMutexW(nullptr, FALSE, demo ? L"Local\\MeshLinkPCDemo" : L"Local\\MeshLinkPC") : nullptr; // essais avec /donnees : a cote du programme ouvert
    if (only && GetLastError() == ERROR_ALREADY_EXISTS) { // deja ouvert : le montrer
        if (HWND o = FindWindowW(L"MeshLinkPC", nullptr)) { SetForegroundWindow(o); PostMessageW(o, WM_TRAY, 0, WM_LBUTTONUP); }
        return 0;
    }
    PWSTR w;
    SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &w);
    std::wstring dir = std::wstring(w) + L"\\MeshLink";
    CreateDirectoryW(dir.c_str(), nullptr);
    dir += L"\\PC";
    CreateDirectoryW(dir.c_str(), nullptr);
    if (!data.empty()) dir = data;
    os.dir = utf8(dir) + "\\";
    appFiles(&os, demo);
    std::string s;
    if (!demo && appLoad("fenetre", s) && s.size() == sizeof(prefs) && !memcmp(s.data(), &prefs.magic, 4)) memcpy(&prefs, s.data(), sizeof(prefs));
    if (step) prefs.step = (uint8_t)step;
    prefs.step = std::max<uint8_t>(6, std::min<uint8_t>(prefs.step, 60));
    mesh.serial = prefs.usb != 0;
    if (alone) mesh.share = false; // telephone qui ne prete pas sa liaison
    if (apart) mesh.door = 4499;   // telephone que l'ordinateur ne peut pas joindre

    WNDCLASSEXW c = {sizeof(c), 0, proc, 0, 0, inst, LoadIconW(inst, MAKEINTRESOURCEW(1)), LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)), nullptr, nullptr, L"MeshLinkPC", nullptr};
    RegisterClassExW(&c);
    win = CreateWindowExW(0, L"MeshLinkPC", NAME, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 400, 400, nullptr, nullptr, inst, nullptr);
    BOOL dark = TRUE;
    DwmSetWindowAttribute(win, 20, &dark, sizeof(dark));
    if (!demo) appLog("MeshLink PC " VERSION " ouvert");
    if (HANDLE x = mesh.phone ? nullptr : OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\MeshLinkReglage")) { mesh.paused = true; CloseHandle(x); } // MeshLink regle l'appareil : ne pas le lui prendre en s'ouvrant
    appInit();
    if (!photo.empty()) { // sans fenetre visible
        drawResize(prefs.step, tall);
        const struct { RadioFace::View v; const wchar_t *n; } P[] = {{RadioFace::Home, L"accueil"}, {RadioFace::Messages, L"messages"}, {RadioFace::Write, L"ecrire"}, {RadioFace::Stations, L"stations"}, {RadioFace::Radio, L"radio"}, {RadioFace::App, L"application"},
            {RadioFace::Set1, L"reglages1"}, {RadioFace::Set2, L"reglages2"}, {RadioFace::Set3, L"reglages3"}, {RadioFace::Set4, L"reglages4"}, {RadioFace::Set5, L"reglages5"}, {RadioFace::Alarm, L"reveil"}, {RadioFace::Timer, L"minuteur"}, {RadioFace::Forecasts, L"previsions"}, {RadioFace::World, L"carte"}, {RadioFace::Guards, L"alerte"}, {RadioFace::Iss, L"iss"}, {RadioFace::IssSet, L"iss-alerte"}, {RadioFace::Contests, L"concours"}, {RadioFace::ContestSet, L"concours-choix"}, {RadioFace::Tides, L"marees"}, {RadioFace::Shores, L"marees-lieu"}, {RadioFace::Search, L"marees-recherche"}, {RadioFace::Help, L"comprendre"}, {RadioFace::Place, L"position"}, {RadioFace::Weather, L"meteo"}, {RadioFace::Night, L"nuit"}};
        for (auto &q : P) {
            face->show(q.v);
            for (int i = 0; i < 30; i++) { appLoop(); if (q.v == RadioFace::Home || q.v == RadioFace::Iss) Sleep(50); }
            lv_refr_now(nullptr);
            picture(photo + L"\\" + q.n + L".bmp");
        }
        if (every) paramsDemo(true);
        std::string name;
        for (int i = 0; paramsPhoto(i, name); i++) {
            for (int k = 0; k < 4; k++) appLoop();
            lv_refr_now(nullptr);
            picture(photo + L"\\meshtastic-" + wide(name) + L".bmp");
        }
        return 0;
    }
    // Place retenue, si elle est encore sur un ecran
    RECT r = outer(prefs.step * 60, prefs.step * 60);
    POINT at = {prefs.x + 60, prefs.y + 20};
    if (prefs.x != INT32_MIN && MonitorFromPoint(at, MONITOR_DEFAULTTONULL)) SetWindowPos(win, nullptr, prefs.x, prefs.y, r.right, r.bottom, SWP_NOZORDER);
    else SetWindowPos(win, nullptr, 0, 0, r.right, r.bottom, SWP_NOZORDER | SWP_NOMOVE);
    NOTIFYICONDATAW d = os.icon(NIF_ICON | NIF_TIP | NIF_MESSAGE);
    Shell_NotifyIconW(NIM_ADD, &d);
    if (prefs.front) Windows::setFront(true);
    hidden = small;
    if (!small) ShowWindow(win, SW_SHOW);
    SetTimer(win, 1, 15, nullptr);
    const DWORD t0 = GetTickCount();
    updateAuto = !prefs.manual;
    if (!demo && diag.empty()) updateStart();
    bool anew = false;
    MSG m;
    for (DWORD last = 0; GetMessageW(&m, nullptr, 0, 0) > 0;) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
        if (GetTickCount() - last < 14) continue;
        last = GetTickCount();
        static DWORD look = 0;
        if (last - look > 250) { // le programme MeshLink a besoin de l'appareil ?
            look = last;
            HANDLE x = mesh.phone ? nullptr : OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\MeshLinkReglage"); // essais (/telephone) : un telephone ne le voit pas
            mesh.paused = x != nullptr;
            if (x) CloseHandle(x);
            static std::string shown;
            const std::string t = updateText();
            if (t != shown) { shown = t; if (face->current() == RadioFace::App) face->show(RadioFace::App); }
            const int v = face->current(), ready = updateReady(); // 1 : au bon moment, 2 : demandee
            const int64_t next = face->nextRing();
            if (!anew && (ready == 2 || (ready == 1 && !os.foreground())) && !paramsState() && v != RadioFace::Ring && v != RadioFace::Warn && v != RadioFace::Write && v != RadioFace::Search && !face->snoozed() && (!next || next - time(nullptr) > 120)) { anew = true; DestroyWindow(win); continue; }
        }
        appLoop();
        static bool rang = false; // la sonnerie s'entend, mais la fenetre est cachee ou derriere une autre
        const bool rings = face->current() == RadioFace::Ring;
        if (rings && !rang && !os.foreground()) os.bubble(face->timerRings() ? L"Minuteur terminé" : L"Réveil", L"Cliquez ici pour ouvrir MeshLink et l'arrêter.");
        rang = rings;
        if (who && mesh.state == Mesh::Connected) {
            const std::string x = utf8(text);
            if (mesh.sendText(true, who, 0, x.c_str())) face->message(mesh.me, who, 0, (uint32_t)time(nullptr), x.c_str(), false);
            who = 0;
        }
        if (canvas.dirty) { canvas.dirty = false; if (!hidden) { InvalidateRect(win, nullptr, FALSE); UpdateWindow(win); } }
        if (!diag.empty() && last - t0 > lasts) {
            FILE *o = _wfopen(diag.c_str(), L"wb");
            if (o) { const std::string x = appReport(); fwrite(x.data(), 1, x.size(), o); fclose(o); }
            diag.clear();
            DestroyWindow(win);
        }
    }
    os.sound(false);
    appClose();
    if (only) CloseHandle(only);
    if (anew) updateRestart(hidden);
    return 0;
}
