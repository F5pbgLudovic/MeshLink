// MeshLink Android - (c) 2026 F5PBG - GPL v3
// Surface, tache graphique et services d'Android. Tout le reste est dans app/core.
#include "App.h"
#include "Draw.h"
#include "Params.h"
#include "Setup.h"
#include "lvgl.h"
#include <algorithm>
#include <android/native_window_jni.h>
#include <condition_variable>
#include <jni.h>
#include <mutex>
#include <string.h>
#include <thread>
#include <unistd.h>
static JavaVM *vm;
static jclass core;
static jmethodID mGet, mPost, mNotify, mSound, mChanged, mSend, mOpen, mSearch, mCopy, mPaste, mLocate, mDictate;
static std::mutex gate; // le coeur et la surface : une tache a la fois
static std::condition_variable wake;
static ANativeWindow *window;
static int winW, winH;
static bool visible, service, begun;
static struct Prefs { uint32_t magic; uint8_t stay, lit, notes, manual, alone; } prefs = {0x4D4C414E, 0, 0, 1, 0, 0}; // alone : depuis la 1.02

static JNIEnv *env(void)
{
    struct Tie { JNIEnv *e = nullptr; bool own = false; ~Tie() { if (own) vm->DetachCurrentThread(); } };
    static thread_local Tie t;
    if (!t.e && vm->GetEnv((void **)&t.e, JNI_VERSION_1_6) != JNI_OK) t.own = vm->AttachCurrentThread(&t.e, nullptr) == JNI_OK;
    return t.e;
}
static void clear(JNIEnv *e) { if (e->ExceptionCheck()) e->ExceptionClear(); }
static jstring text(JNIEnv *e, const std::string &s) // NewStringUTF n'admet pas les caracteres de 4 octets (emojis)
{
    std::u16string o;
    for (size_t i = 0; i < s.size();) {
        const uint8_t c = s[i];
        const int n = c < 0x80 ? 1 : c >> 5 == 6 ? 2 : c >> 4 == 14 ? 3 : c >> 3 == 30 ? 4 : 0;
        if (!n || i + n > s.size()) { i++; continue; }
        uint32_t u = n == 1 ? c : c & (0xFF >> (n + 1));
        for (int k = 1; k < n; k++) u = u << 6 | (s[i + k] & 63);
        i += n;
        if (u > 0xFFFF) { u -= 0x10000; o += (char16_t)(0xD800 | u >> 10); o += (char16_t)(0xDC00 | (u & 1023)); }
        else o += (char16_t)u;
    }
    return e->NewString((const jchar *)o.data(), (jsize)o.size());
}
static std::string updates; // etat des mises a jour, donne par Java
static bool ringing(void) { return face && face->current() == RadioFace::Ring; }
static bool warns(void) { return face && face->current() == RadioFace::Warn; } // alerte vent ou orage a l'ecran

struct Android : Platform {
    bool playing = false, loud = false;
    bool get(const std::string &url, std::string &out) override { return read(url, nullptr, out); }
    bool post(const std::string &url, const std::string &body, std::string &out) override { return read(url, &body, out); }
    bool read(const std::string &url, const std::string *body, std::string &out)
    {
        JNIEnv *e = env();
        jstring u = text(e, url), x = body ? text(e, *body) : nullptr;
        jbyteArray b = (jbyteArray)(body ? e->CallStaticObjectMethod(core, mPost, u, x) : e->CallStaticObjectMethod(core, mGet, u));
        clear(e);
        if (x) e->DeleteLocalRef(x);
        e->DeleteLocalRef(u);
        out.clear();
        if (!b) return false;
        out.resize(e->GetArrayLength(b));
        e->GetByteArrayRegion(b, 0, (jsize)out.size(), (jbyte *)&out[0]);
        e->DeleteLocalRef(b);
        return !out.empty();
    }
    void notify(const std::string &t, const std::string &x) override
    {
        if (!prefs.notes) return;
        JNIEnv *e = env();
        jstring a = text(e, t), b = text(e, x);
        e->CallStaticVoidMethod(core, mNotify, a, b);
        clear(e);
        e->DeleteLocalRef(a);
        e->DeleteLocalRef(b);
    }
    static bool alarm(void) { return ringing() || warns() || (face && (face->current() == RadioFace::Alarm || face->current() == RadioFace::Timer || face->current() == RadioFace::Guards)); } // volume du reveil, meme en silencieux
    void sound(bool on) override
    {
        playing = on;
        loud = alarm();
        JNIEnv *e = env();
        e->CallStaticVoidMethod(core, mSound, (jboolean)on, (jboolean)loud);
        clear(e);
    }
    bool foreground(void) override { return visible; }
    const char *icon(void) override { return "\uE167"; }
    void copy(const std::string &s, bool secret) override
    {
        JNIEnv *e = env();
        jstring a = text(e, s);
        e->CallStaticVoidMethod(core, mCopy, a, (jboolean)secret);
        clear(e);
        e->DeleteLocalRef(a);
    }
    void paste(void) override // le texte arrive ensuite par pasted : ne jamais attendre ici la tache principale
    {
        JNIEnv *e = env();
        e->CallStaticVoidMethod(core, mPaste);
        clear(e);
    }
    bool dictate(bool go) override // le texte arrive ensuite par spoken
    {
        if (!go) return true;
        JNIEnv *e = env();
        e->CallStaticVoidMethod(core, mDictate);
        clear(e);
        return true;
    }
    bool locate(int k) override // la position arrive ensuite par here
    {
        if (!k) return true;
        JNIEnv *e = env();
        e->CallStaticVoidMethod(core, mLocate, (jboolean)(k == 2));
        clear(e);
        return true;
    }
    bool option(int i, RadioFace::Host::Option &o) override
    {
        switch (i) {
        case 0: o = {"Quand l'application n'est plus à l'écran", {"Rester relié", "Se déconnecter"}, !prefs.stay}; break;
        case 1: o = {"Message reçu à ce moment-là", {"Notification", "Rien"}, !prefs.notes}; break;
        case 2: o = {"Écran du téléphone", {"Toujours allumé", "Veille normale"}, !prefs.lit}; break;
        case 3: o = {"MeshLink PC ouvert en même temps", {"Passe par ce téléphone", "Attend son tour"}, prefs.alone}; break;
        case 4: o = {"Boîtier : nom, réseau, compte, position", {"Régler le boîtier"}, -1}; break;
        case 5: { static std::string t; t = updates.empty() ? "Mises à jour, version " VERSION : "Mises à jour : " + updates; o = {t.c_str(), {"Automatiques", "Manuelles", "Chercher"}, prefs.manual}; break; }
        case 6: o = {"Journal de diagnostic", {"Envoyer"}, -1}; break;
        default: return false;
        }
        return true;
    }
    void setOption(int i, int v) override
    {
        if (i == 0) prefs.stay = v == 0;
        if (i == 1) prefs.notes = v == 0;
        if (i == 2) prefs.lit = v == 0;
        if (i == 3) { prefs.alone = v; mesh.share = !v; }
        if (i == 5 && v < 2) prefs.manual = v;
        JNIEnv *e = env();
        e->CallStaticVoidMethod(core, i == 6 ? mSend : i == 4 ? mOpen : i == 5 && v == 2 ? mSearch : mChanged);
        clear(e);
        if (i < 4 || (i == 5 && v < 2)) appSave("telephone", std::string((const char *)&prefs, sizeof(prefs)));
    }
} os;

static void paint(void) // la facade au milieu de la surface, sans mise a l'echelle : traits nets
{
    ANativeWindow_Buffer b;
    if (ANativeWindow_lock(window, &b, nullptr)) return;
    const uint32_t k = (uint32_t)(dim * 256 + .5f);
    auto tint = [k](uint32_t p) { p = ((p & 0xff) << 16) | (p >> 16 & 0xff) | (p & 0xff00); return 0xff000000u | ((p & 0xff00ff) * k >> 8 & 0xff00ff) | ((p & 0xff00) * k >> 8 & 0xff00); };
    const int x0 = std::max(0, (b.width - canvas.size) / 2), y0 = std::max(0, (b.height - canvas.height) / 2), w = std::min(canvas.size, b.width), h = std::min(canvas.height, b.height);
    for (int y = 0; y < b.height; y++) {
        uint32_t *o = (uint32_t *)b.bits + (size_t)y * b.stride;
        const int r = std::max(0, std::min(h - 1, y - y0)); // les marges prolongent le bord de la facade
        const uint32_t *p = &canvas.px[(size_t)r * canvas.size];
        if (y < y0 || y >= y0 + h) { std::fill(o, o + b.width, tint(p[0])); continue; }
        std::fill(o, o + x0, tint(p[0]));
        for (int x = 0; x < w; x++) o[x0 + x] = tint(p[x]);
        std::fill(o + x0 + w, o + b.width, tint(p[w - 1]));
    }
    ANativeWindow_unlockAndPost(window);
}
static void loop(void)
{
    env();
    for (;;) {
        int nap;
        {
            std::unique_lock<std::mutex> l(gate);
            wake.wait(l, [] { return visible || service; });
            appLoop();
            if (os.playing && os.loud != Android::alarm()) os.sound(true); // la meme sortie ne sert pas au reveil et aux messages
            if (window && canvas.dirty) { canvas.dirty = false; paint(); }
            nap = visible ? 8 : ringing() || warns() ? 15 : 100;
        }
        usleep(nap * 1000);
    }
}

#define JAVA(t, n) extern "C" JNIEXPORT t JNICALL Java_fr_f5pbg_meshlink_Core_##n
JNIEXPORT jint JNI_OnLoad(JavaVM *v, void *)
{
    vm = v;
    JNIEnv *e = env();
    core = (jclass)e->NewGlobalRef(e->FindClass("fr/f5pbg/meshlink/Core"));
    mGet = e->GetStaticMethodID(core, "get", "(Ljava/lang/String;)[B");
    mPost = e->GetStaticMethodID(core, "post", "(Ljava/lang/String;Ljava/lang/String;)[B");
    mNotify = e->GetStaticMethodID(core, "notify", "(Ljava/lang/String;Ljava/lang/String;)V");
    mSound = e->GetStaticMethodID(core, "sound", "(ZZ)V");
    mChanged = e->GetStaticMethodID(core, "changed", "()V");
    mSend = e->GetStaticMethodID(core, "send", "()V");
    mOpen = e->GetStaticMethodID(core, "openGateway", "()V");
    mSearch = e->GetStaticMethodID(core, "searchUpdate", "()V");
    mCopy = e->GetStaticMethodID(core, "copy", "(Ljava/lang/String;Z)V");
    mPaste = e->GetStaticMethodID(core, "askPaste", "()V");
    mLocate = e->GetStaticMethodID(core, "locate", "(Z)V");
    mDictate = e->GetStaticMethodID(core, "dictate", "()V");
    return JNI_VERSION_1_6;
}
JAVA(void, init)(JNIEnv *e, jclass, jstring d)
{
    std::lock_guard<std::mutex> l(gate);
    if (begun) return;
    begun = true;
    const char *c = e->GetStringUTFChars(d, nullptr);
    os.dir = c;
    e->ReleaseStringUTFChars(d, c);
    const bool demo = !access((os.dir + "demo").c_str(), F_OK); // essais et images de la documentation
    appFiles(&os, demo);
    std::string s;
    if (appLoad("telephone", s) && s.size() >= 8 && s.size() <= sizeof(prefs) && !memcmp(s.data(), &prefs.magic, 4)) memcpy(&prefs, s.data(), s.size()); // 8 : avant la 1.02
    appLog("MeshLink Android " VERSION " ouvert");
    mesh.phone = true;
    mesh.share = !prefs.alone;
    mesh.paused = true; // relie seulement quand l'ecran ou le service le demande
    appInit();
    std::thread(loop).detach();
}
JAVA(void, surface)(JNIEnv *e, jclass, jobject s, jint w, jint h)
{
    std::lock_guard<std::mutex> l(gate);
    if (window) ANativeWindow_release(window);
    window = s ? ANativeWindow_fromSurface(e, s) : nullptr;
    if (!window) { pointer.down = false; return; }
    winW = w; winH = h;
    ANativeWindow_setBuffersGeometry(window, w, h, WINDOW_FORMAT_RGBX_8888);
    const int step = std::max(4, std::min(w / 60, h / 60));
    const int before = lv_display_get_vertical_resolution(nullptr);
    drawResize(step, h * 8 / step);
    if (lv_display_get_vertical_resolution(nullptr) != before) face->show(face->current()); // la page occupe la nouvelle hauteur
    canvas.dirty = true;
}
JAVA(void, touch)(JNIEnv *, jclass, jint x, jint y, jboolean down)
{
    std::lock_guard<std::mutex> l(gate);
    if (!canvas.size) return;
    const int tall = canvas.height * 480 / canvas.size;
    pointer.x = std::max(0, std::min(479, (x - (winW - canvas.size) / 2) * 480 / canvas.size));
    pointer.y = std::max(0, std::min(tall - 1, (y - (winH - canvas.height) / 2) * 480 / canvas.size));
    if (down || pointer.down) appPress(down);
}
JAVA(jboolean, back)(JNIEnv *, jclass)
{
    std::lock_guard<std::mutex> l(gate);
    if (face->current() == RadioFace::Home || face->current() == RadioFace::Night) return false;
    face->back();
    return true;
}
JAVA(void, run)(JNIEnv *, jclass, jboolean v, jboolean s)
{
    std::lock_guard<std::mutex> l(gate);
    if (v && !visible) { canvas.dirty = true; lv_display_trigger_activity(nullptr); }
    visible = v;
    service = s;
    const bool rest = !visible && !(service && prefs.stay); // hors de l'ecran : l'appareil est rendu aux autres
    if (mesh.paused != rest) { mesh.paused = rest; if (!rest) mesh.restart(); }
    else if (v && mesh.state == Mesh::Taken) mesh.restart(); // l'utilisateur est la : reprendre l'appareil laisse a un autre
    if (!v) pointer.down = false;
    wake.notify_all();
}
JAVA(jlong, next)(JNIEnv *, jclass) { std::lock_guard<std::mutex> l(gate); return face->nextRing(); }
JAVA(jint, state)(JNIEnv *, jclass)
{
    std::lock_guard<std::mutex> l(gate);
    return ringing() | (face->snoozed() ? 2 : 0) | (prefs.stay ? 4 : 0) | (prefs.lit || face->rolling() >= 0 ? 8 : 0) | (mesh.state == Mesh::Connected ? 16 : 0) | (prefs.manual ? 32 : 0) | (mesh.hold || paramsState() == 2 ? 64 : 0) | (paramsState() == 1 ? 128 : 0) | (ringing() && face->timerRings() ? 256 : 0) | (face->current() == RadioFace::Home ? 512 : 0);
}
JAVA(void, fill)(JNIEnv *e, jclass, jshortArray a)
{
    int16_t b[2048];
    const int n = std::min(2048, (int)e->GetArrayLength(a));
    toneFill(b, n);
    e->SetShortArrayRegion(a, 0, n, b);
}
JAVA(jstring, journal)(JNIEnv *e, jclass)
{
    std::lock_guard<std::mutex> l(gate);
    std::string s;
    appLoad("journal.txt", s);
    if (s.size() > 60000) s.erase(0, s.size() - 60000);
    return text(e, appReport() + "\n" + s);
}
JAVA(void, log)(JNIEnv *e, jclass, jstring s) { const char *c = e->GetStringUTFChars(s, nullptr); appLog(c); e->ReleaseStringUTFChars(s, c); }
JAVA(void, note)(JNIEnv *e, jclass, jstring s)
{
    std::lock_guard<std::mutex> l(gate);
    const char *c = e->GetStringUTFChars(s, nullptr);
    updates = c;
    e->ReleaseStringUTFChars(s, c);
    if (face && face->current() == RadioFace::App) face->show(RadioFace::App);
}
static std::string utf8(JNIEnv *e, jstring s) // UTF-8 ordinaire : celui de JNI code autrement les emojis
{
    const jsize n = e->GetStringLength(s);
    std::u16string u(n, 0);
    e->GetStringRegion(s, 0, n, (jchar *)&u[0]);
    std::string o;
    for (size_t k = 0; k < u.size(); k++) {
        uint32_t c = u[k];
        if (c >= 0xD800 && c < 0xDC00 && k + 1 < u.size()) c = 0x10000 + ((c & 1023) << 10) + (u[++k] & 1023);
        if (c < 0x80) o += (char)c;
        else if (c < 0x800) { o += (char)(0xC0 | c >> 6); o += (char)(0x80 | (c & 63)); }
        else if (c < 0x10000) { o += (char)(0xE0 | c >> 12); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); }
        else { o += (char)(0xF0 | c >> 18); o += (char)(0x80 | (c >> 12 & 63)); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); }
    }
    return o;
}
JAVA(void, pasted)(JNIEnv *e, jclass, jstring s)
{
    std::string t = utf8(e, s);
    while (!t.empty() && (uint8_t)t.back() <= 32) t.pop_back(); // fin de ligne copiee avec le texte
    for (auto &c : t) if ((uint8_t)c < 32) c = ' ';
    std::lock_guard<std::mutex> l(gate);
    if (face && (!t.empty() || face->current() == RadioFace::Device)) face->typed(t.c_str());
}
JAVA(jboolean, spoken)(JNIEnv *e, jclass, jstring s) // faux : trop long
{
    std::string t = utf8(e, s);
    while (!t.empty() && (uint8_t)t.back() <= 32) t.pop_back();
    for (auto &c : t) if ((uint8_t)c < 32) c = ' ';
    std::lock_guard<std::mutex> l(gate);
    return !face || face->spoken(t.c_str());
}
JAVA(void, here)(JNIEnv *e, jclass, jdouble la, jdouble lo, jstring why)
{
    const std::string s = why ? utf8(e, why) : "";
    std::lock_guard<std::mutex> l(gate);
    if (face) face->here(la, lo, why ? s.c_str() : nullptr);
}
// Reglages du boitier : bloquants, appeles hors de la tache principale. Ordre : nom, nom court, reseau, identifiant, mot de passe, source, position
static std::string item(JNIEnv *e, jobjectArray a, int i)
{
    jstring s = (jstring)e->GetObjectArrayElement(a, i);
    const std::string o = utf8(e, s);
    e->DeleteLocalRef(s);
    return o;
}
JAVA(jobjectArray, readGateway)(JNIEnv *e, jclass) // erreur d'abord, vide si tout va bien
{
    Gateway g;
    const std::string r = gatewayRead(mesh, g), v[8] = {r, g.call, g.shortName, g.gaulix ? "1" : "", g.hasAccount ? "1" : "", std::to_string(g.source), g.place, g.about};
    jobjectArray a = e->NewObjectArray(8, e->FindClass("java/lang/String"), nullptr);
    for (int i = 0; i < 8; i++) e->SetObjectArrayElement(a, i, text(e, v[i]));
    return a;
}
JAVA(jstring, writeGateway)(JNIEnv *e, jclass, jobjectArray a)
{
    Gateway g;
    g.call = item(e, a, 0); g.shortName = item(e, a, 1); g.gaulix = !item(e, a, 2).empty(); g.user = item(e, a, 3); g.pass = item(e, a, 4); g.source = atoi(item(e, a, 5).c_str()); g.place = item(e, a, 6);
    return text(e, gatewayWrite(mesh, g));
}
JAVA(jstring, gatewayStep)(JNIEnv *e, jclass) { return text(e, gatewayStep()); }
