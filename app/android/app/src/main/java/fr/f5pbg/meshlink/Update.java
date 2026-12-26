// MeshLink Android - (c) 2026 F5PBG - GPL v3
// Mise a jour par la derniere version publiee sur GitHub. Android refuse de lui-meme un fichier signe par quelqu'un d'autre.
package fr.f5pbg.meshlink;

import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageInstaller;
import android.os.Build;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.security.MessageDigest;
import org.json.JSONArray;
import org.json.JSONObject;

public class Update extends BroadcastReceiver {
    private static final String API = "https://api.github.com/repos/F5pbgLudovic/MeshLink/releases/latest", FILES = "https://github.com/F5pbgLudovic/MeshLink/releases/download/", NAME = "PhoneMeshLink.apk";
    private static volatile boolean busy;
    private static volatile String ready;   // version recue et verifiee, a installer
    private static boolean shown;           // la confirmation d'Android a deja ete demandee depuis l'ouverture

    /** now : demandee par l'utilisateur. Sinon une fois par jour. */
    static void search(boolean now) {
        SharedPreferences p = Core.app.getSharedPreferences("maj", 0);
        long t = System.currentTimeMillis(), last = p.getLong("vue", 0);
        if (busy) return;
        if (ready != null) { if (now || !silent() && !shown && calm()) install(); return; }
        if (!now && t > last && t - last < 24 * 3600000L && BuildConfig.DEPOT.isEmpty()) return;
        busy = true;
        if (now) Core.note("recherche…");
        new Thread(() -> {
            String s;
            try { s = look(now); p.edit().putLong("vue", t).apply(); } catch (Exception e) { s = now ? "pas de réponse de GitHub" : ""; Core.log("mise a jour : " + e.getClass().getSimpleName()); }
            busy = false;
            if (!s.isEmpty()) Core.log("mise a jour : " + s);
            Core.note(s);
            if (ready != null) Core.main.post(() -> { if (now || Core.screen != null && !silent() && calm()) install(); });
        }, "maj").start();
    }
    /** MeshLink quitte l'ecran : le bon moment pour se remplacer sans deranger. */
    static void left() {
        if (ready == null || !silent() || Gateway.used() || (Core.state() & 195) != 0) return; // ni pendant un reveil, ni avec des reglages en cours
        long n = Core.next();
        if (n != 0 && n * 1000 - System.currentTimeMillis() < 180000) return; // reveil proche
        Core.main.postDelayed(() -> { if (Core.screen == null && !Gateway.used() && (Core.state() & 195) == 0 && ready != null) install(); }, 3000);
    }
    // Depuis Android 12, un programme deja autorise a installer se met a jour sans confirmation
    private static boolean silent() { return Build.VERSION.SDK_INT >= 31 && Core.app.getPackageManager().canRequestPackageInstalls() && !Core.app.getSharedPreferences("maj", 0).getBoolean("confirme", false); }

    private static boolean calm() { return (Core.state() & 192) == 0; } // pas de question au milieu d'un reglage
    static boolean newer(String a, String b) {
        String[] x = a.split("\\."), y = b.split("\\.");
        for (int i = 0; i < Math.max(x.length, y.length); i++) {
            int p = i < x.length ? Integer.parseInt(x[i]) : 0, q = i < y.length ? Integer.parseInt(y[i]) : 0;
            if (p != q) return p > q;
        }
        return false;
    }
    private static HttpURLConnection open(String u) throws Exception {
        HttpURLConnection c = (HttpURLConnection) new URL(u).openConnection();
        c.setConnectTimeout(10000);
        c.setReadTimeout(20000);
        c.setRequestProperty("User-Agent", "MeshLink/" + BuildConfig.VERSION_NAME);
        return c;
    }
    private static File file() { return new File(Core.app.getCacheDir(), NAME); }
    private static String look(boolean now) throws Exception {
        boolean trial = !BuildConfig.DEPOT.isEmpty();
        HttpURLConnection c = open(trial ? BuildConfig.DEPOT : API);
        int code = c.getResponseCode();
        if (code == 404) return now ? "aucune version publiée" : "";
        if (code != 200) return now ? "GitHub répond " + code : "";
        ByteArrayOutputStream o = new ByteArrayOutputStream();
        byte[] b = new byte[65536];
        try (InputStream i = c.getInputStream()) { for (int n; o.size() < 2000000 && (n = i.read(b)) > 0; ) o.write(b, 0, n); }
        JSONObject j = new JSONObject(o.toString("UTF-8"));
        String v = j.getString("tag_name").replaceFirst("^[vV]", "");
        if (!newer(v, BuildConfig.VERSION_NAME)) return now ? "à jour, version " + BuildConfig.VERSION_NAME : "";
        JSONArray a = j.getJSONArray("assets");
        String url = "", sha = "";
        for (int k = 0; k < a.length(); k++) if (NAME.equals(a.getJSONObject(k).optString("name"))) { url = a.getJSONObject(k).optString("browser_download_url"); sha = a.getJSONObject(k).optString("digest"); }
        if (!url.startsWith(trial ? "http://127.0.0.1:" : FILES) || !sha.matches("sha256:[0-9a-fA-F]{64}")) return "version " + v + " sans fichier vérifiable";
        Core.note("téléchargement de la version " + v);
        c = open(url);
        if (c.getResponseCode() != 200) return "téléchargement impossible";
        MessageDigest m = MessageDigest.getInstance("SHA-256");
        try (InputStream i = c.getInputStream(); OutputStream f = new FileOutputStream(file())) { long t = 0; for (int n; t < 200000000L && (n = i.read(b)) > 0; t += n) { f.write(b, 0, n); m.update(b, 0, n); } }
        StringBuilder h = new StringBuilder("sha256:");
        for (byte x : m.digest()) h.append(String.format("%02x", x));
        if (!h.toString().equalsIgnoreCase(sha)) { file().delete(); return "fichier reçu non conforme, rien n'est installé"; }
        ready = v;
        return "version " + v + " prête";
    }
    private static void install() {
        shown = true;
        final boolean quiet = Core.screen == null;
        new Thread(() -> {
            try {
                PackageInstaller q = Core.app.getPackageManager().getPackageInstaller();
                PackageInstaller.SessionParams p = new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
                p.setAppPackageName(Core.app.getPackageName());
                if (Build.VERSION.SDK_INT >= 31) p.setRequireUserAction(PackageInstaller.SessionParams.USER_ACTION_NOT_REQUIRED);
                int id = q.createSession(p);
                try (PackageInstaller.Session s = q.openSession(id)) {
                    try (OutputStream o = s.openWrite(NAME, 0, file().length()); InputStream i = new FileInputStream(file())) {
                        byte[] b = new byte[65536];
                        for (int n; (n = i.read(b)) > 0; ) o.write(b, 0, n);
                        s.fsync(o);
                    }
                    Core.log("mise a jour : installation demandee" + (quiet ? ", hors de l'ecran" : ""));
                    s.commit(PendingIntent.getBroadcast(Core.app, id, new Intent(Core.app, Update.class).setAction("maj"), PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= 31 ? PendingIntent.FLAG_MUTABLE : 0)).getIntentSender());
                }
            } catch (Exception e) { Core.log("mise a jour : installation impossible, " + e.getClass().getSimpleName()); Core.note("installation impossible"); }
        }, "installation").start();
    }
    /** Reponse d'Android : confirmation a montrer, ou refus. En cas de succes, ce programme est deja remplace. */
    @Override public void onReceive(Context c, Intent i) {
        Core.start(c);
        int s = i.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
        if (s == PackageInstaller.STATUS_PENDING_USER_ACTION) {
            Intent k = i.getParcelableExtra(Intent.EXTRA_INTENT);
            if (Core.screen != null && k != null) Core.screen.startActivity(k);
            else Core.app.getSharedPreferences("maj", 0).edit().putBoolean("confirme", true).apply(); // Android veut une confirmation : elle sera demandee a la prochaine ouverture
        } else if (s != PackageInstaller.STATUS_SUCCESS) {
            Core.log("mise a jour refusee, code " + s);
            Core.note(s == PackageInstaller.STATUS_FAILURE_ABORTED ? "version " + ready + " en attente" : "non installée, code " + s);
        }
    }
}
