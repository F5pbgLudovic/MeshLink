// MeshLink - (c) 2026 F5PBG - GPL v3
#include "Update.h"
#include "../core/App.h"
#include <mutex>
#include <stdlib.h>
#include <thread>
#include <windows.h>
#include <bcrypt.h>
#include <shellapi.h>
#include <winhttp.h>
static const char *REPO = "https://github.com/F5pbgLudovic/MeshLink/releases/download/";
static std::wstring server; // essais
static std::atomic<bool> asked{false};
static std::atomic<int> ready{0};
static std::mutex gate;
static std::string note;
std::atomic<bool> updateAuto{true};
static void say(const std::string &s) { std::lock_guard<std::mutex> l(gate); note = s; }
std::string updateText(void) { std::lock_guard<std::mutex> l(gate); return note.empty() ? "Mises à jour, version " VERSION : "Mises à jour : " + note; }
int updateReady(void) { return ready; }
void updateNow(void) { asked = true; }
void updateServer(const std::wstring &u) { if (!u.compare(0, 17, L"http://127.0.0.1:")) server = u; }

int webRead(const std::wstring &u, const std::function<bool(const char *, size_t)> &take, const std::string *body)
{
    static HINTERNET s = WinHttpOpen(L"MeshLink/" VERSION, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
    URL_COMPONENTS c = {sizeof(c)};
    wchar_t h[200];
    c.lpszHostName = h; c.dwHostNameLength = 200; c.dwUrlPathLength = (DWORD)-1; c.dwExtraInfoLength = (DWORD)-1;
    if (!s || !WinHttpCrackUrl(u.c_str(), 0, 0, &c)) return 0;
    const bool safe = c.nScheme == INTERNET_SCHEME_HTTPS;
    if (!safe && (server.empty() || wcscmp(h, L"127.0.0.1"))) return 0;
    WinHttpSetTimeouts(s, 10000, 10000, 10000, 20000);
    HINTERNET k = WinHttpConnect(s, h, c.nPort, 0), r = k ? WinHttpOpenRequest(k, body ? L"POST" : L"GET", c.lpszUrlPath, nullptr, nullptr, nullptr, safe ? WINHTTP_FLAG_SECURE : 0) : nullptr;
    DWORD code = 0, n = sizeof(code), zip = WINHTTP_DECOMPRESSION_FLAG_GZIP; // surtout pas deflate : Windows ne lit pas celui d'open-meteo.com
    if (r) WinHttpSetOption(r, WINHTTP_OPTION_DECOMPRESSION, &zip, sizeof(zip)); // refuse par un ancien Windows : sans compression
    if (!r || !WinHttpSendRequest(r, body ? L"Content-Type: text/plain;charset=UTF-8" : nullptr, (DWORD)-1 * !!body, body ? (void *)body->data() : nullptr, body ? (DWORD)body->size() : 0, body ? (DWORD)body->size() : 0, 0) || !WinHttpReceiveResponse(r, nullptr) || !WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &n, nullptr)) code = 0;
    char b[16384];
    while (code == 200) {
        if (!WinHttpReadData(r, b, sizeof(b), &n)) code = 0;
        else if (!n || !take(b, n)) break;
    }
    if (r) WinHttpCloseHandle(r);
    if (k) WinHttpCloseHandle(k);
    return (int)code;
}

// ---------------------------------------------------------------- lecture de la reponse de GitHub
static std::string value(const std::string &s, const char *key, size_t from, size_t *at = nullptr) // texte entre guillemets qui suit "key":
{
    const std::string k = std::string("\"") + key + "\":";
    size_t p = s.find(k, from);
    if (at) *at = p;
    if (p == std::string::npos) return "";
    p = s.find_first_not_of(' ', p + k.size());
    if (p == std::string::npos || s[p] != '"') return "";
    const size_t e = s.find('"', p + 1);
    return e == std::string::npos ? "" : s.substr(p + 1, e - p - 1);
}
struct Asset { std::string url, sha; };
static bool asset(const std::string &s, const char *name, const std::string &from, Asset &a)
{
    for (size_t p = 0; value(s, "name", p, &p) != "" || p != std::string::npos; p++) {
        if (value(s, "name", p) != name) continue;
        size_t d, u;
        const std::string g = value(s, "digest", p, &d);
        a.url = value(s, "browser_download_url", p, &u);
        a.sha = d < u && g.size() == 71 && !g.compare(0, 7, "sha256:") ? g.substr(7) : ""; // l'empreinte est celle de ce fichier-la, ou rien
        const std::string end = std::string("/") + name;
        return !a.url.compare(0, from.size(), from) && a.url.size() > end.size() && !a.url.compare(a.url.size() - end.size(), end.size(), end);
    }
    return false;
}
static bool newer(const std::string &a, const std::string &b) // 1.10 suit 1.9
{
    const char *x = a.c_str(), *y = b.c_str();
    while (*x || *y) {
        char *p, *q;
        const long i = strtol(x, &p, 10), j = strtol(y, &q, 10);
        if (i != j) return i > j;
        if (p == x && q == y) return false;
        x = *p ? p + 1 : p;
        y = *q ? q + 1 : q;
    }
    return false;
}
static std::wstring wide(const std::string &s) { std::wstring w(s.size() + 1, 0); w.resize(MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], (int)w.size())); return w; }
static std::wstring self(void) { wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH); return p; }

static std::string look(void) // rend ce qu'il faut afficher
{
    std::string s;
    const int code = webRead(server.empty() ? L"https://api.github.com/repos/F5pbgLudovic/MeshLink/releases/latest" : server, [&](const char *b, size_t n) { s.append(b, n); return s.size() < 2000000; });
    if (code == 404) return "aucune version publiée";
    if (code != 200) return "pas de réponse de GitHub";
    std::string v = value(s, "tag_name", 0);
    if (!v.empty() && (v[0] == 'v' || v[0] == 'V')) v.erase(0, 1);
    if (v.empty() || v.size() > 12) return "réponse illisible";
    if (!newer(v, VERSION)) return "à jour, version " VERSION;
    Asset a;
    if (!asset(s, "MeshLinkPC.exe", server.empty() ? REPO : "http://127.0.0.1:", a) || a.sha.empty()) return "version " + v + " sans fichier vérifiable";
    say("téléchargement de la version " + v);
    const std::wstring me = self(), next = me + L".nouveau", old = me + L".ancien";
    FILE *f = _wfopen(next.c_str(), L"wb");
    if (!f) return "version " + v + " disponible, dossier protégé";
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE h = nullptr;
    BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0);
    BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0);
    size_t size = 0;
    bool ok = webRead(wide(a.url), [&](const char *b, size_t n) { size += n; BCryptHashData(h, (PUCHAR)b, (ULONG)n, 0); return size < 100000000 && fwrite(b, 1, n, f) == n; }) == 200;
    ok &= !fclose(f);
    UCHAR d[32] = {};
    ok &= !BCryptFinishHash(h, d, 32, 0);
    BCryptDestroyHash(h);
    BCryptCloseAlgorithmProvider(alg, 0);
    char x[65];
    for (int i = 0; i < 32; i++) snprintf(x + 2 * i, 3, "%02x", d[i]);
    if (!ok || _stricmp(x, a.sha.c_str())) { DeleteFileW(next.c_str()); return ok ? "fichier reçu non conforme, rien n'est installé" : "téléchargement interrompu"; }
    if (!MoveFileExW(me.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING)) { DeleteFileW(next.c_str()); return "version " + v + " disponible, dossier protégé"; } // Windows permet de renommer un programme ouvert
    if (!MoveFileExW(next.c_str(), me.c_str(), MOVEFILE_REPLACE_EXISTING)) { MoveFileExW(old.c_str(), me.c_str(), MOVEFILE_REPLACE_EXISTING); return "version " + v + " non installée"; }
    appLog(("mise a jour : version " + v + " en place").c_str());
    ready = 1;
    return "version " + v + " prête, au prochain démarrage";
}
void updateStart(void)
{
    std::thread([] {
        const std::wstring old = self() + L".ancien";
        for (int i = 0; i < 20 && !DeleteFileW(old.c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND; i++) Sleep(500);
        DWORD next = GetTickCount() + (server.empty() ? 20000 : 3000);
        for (;;) {
            Sleep(200);
            const bool now = asked.exchange(false);
            if (ready) { if (now) ready = 2; continue; }
            if (!now && (!updateAuto || (int32_t)(GetTickCount() - next) < 0)) continue;
            next = GetTickCount() + 24 * 3600000;
            if (now) say("recherche…");
            const std::string r = look();
            appLog(("mise a jour : " + r).c_str());
            say(now || ready || r.find("disponible") != std::string::npos ? r : "");
            if (now && ready) { Sleep(1500); ready = 2; }
        }
    }).detach();
}
void updateRestart(bool small)
{
    ShellExecuteW(nullptr, L"open", self().c_str(), small ? L"/reduit" : nullptr, nullptr, small ? SW_SHOWNOACTIVATE : SW_SHOW);
}
void updateTests(const std::function<void(bool, const char *)> &ok)
{
    ok(newer("1.01", "1.00") && newer("1.10", "1.9") && newer("2.0", "1.99") && !newer("1.00", "1.00") && !newer("0.99", "1.00") && !newer("1.0", "1.00") && newer("1.00.1", "1.00"), "ordre des versions");
    const std::string h(64, 'a'), J = "{\"tag_name\":\"v1.01\",\"name\":\"MeshLink 1.01\",\"assets\":[{\"name\":\"autre.exe\",\"uploader\":{\"login\":\"x\"},\"digest\":\"sha256:" + std::string(64, 'b') + "\",\"browser_download_url\":\"" + REPO + "v1.01/autre.exe\"},{\"name\":\"MeshLinkPC.exe\",\"digest\":\"sha256:" + h + "\",\"browser_download_url\":\"" + REPO + "v1.01/MeshLinkPC.exe\"}]}";
    Asset a;
    ok(value(J, "tag_name", 0) == "v1.01" && asset(J, "MeshLinkPC.exe", REPO, a) && a.sha == h, "reponse de GitHub lue");
    std::string k = J;
    k.replace(k.find("\"sha256:" + h), 73, "null");
    ok(asset(k, "MeshLinkPC.exe", REPO, a) && a.sha.empty() && !asset(J, "absent.exe", REPO, a), "sans empreinte ou absent : refuse");
    k = J;
    k.replace(k.find("https://github.com/F5pbgLudovic/MeshLink/releases/download/v1.01/MeshLinkPC"), 26, "https://github.com/Inconnu");
    ok(!asset(k, "MeshLinkPC.exe", REPO, a), "autre depot refuse");
}
