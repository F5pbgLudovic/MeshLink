// MeshLink Android - (c) 2026 F5PBG - GPL v3
// Nouvelle version : cherchee sur GitHub, annoncee, telechargee par le navigateur, puis ouverte par l'utilisateur. MeshLink n'installe rien lui-meme :
// pour cette seule raison, Google Play Protect classait les versions 1.03 et 1.04 « dangereuses ». Android refuse un fichier signe par quelqu'un d'autre.
package fr.f5pbg.meshlink;

import android.app.Dialog;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Typeface;
import android.graphics.drawable.ColorDrawable;
import android.net.Uri;
import android.view.Window;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import org.json.JSONArray;
import org.json.JSONObject;

final class Update {
    private static final String API = "https://api.github.com/repos/F5pbgLudovic/MeshLink/releases/latest", FILES = "https://github.com/F5pbgLudovic/MeshLink/releases/download/", NAME = "PhoneMeshLink.apk";
    private static volatile boolean busy;
    private static volatile String ready, link; // version a proposer, et son fichier
    private static volatile boolean shown;      // deja proposee depuis l'ouverture
    private static Dialog ask;

    /** now : demandee par l'utilisateur. Sinon une fois par jour. */
    static void search(boolean now) {
        SharedPreferences p = Core.app.getSharedPreferences("maj", 0);
        long t = System.currentTimeMillis(), last = p.getLong("vue", 0);
        if (busy) return;
        if (!now && ready != null && !shown) { if (calm()) offer(); return; } // trouvee au milieu d'un reglage, ou juste avant de quitter l'ecran
        if (!now && t > last && t - last < 24 * 3600000L && BuildConfig.DEPOT.isEmpty()) return;
        busy = true;
        if (now) Core.note("recherche…");
        new Thread(() -> {
            String s;
            try { s = look(now); p.edit().putLong("vue", t).apply(); } catch (Exception e) { s = now ? "pas de réponse de GitHub" : ""; Core.log("mise a jour : " + e.getClass().getSimpleName()); }
            busy = false;
            if (!s.isEmpty()) Core.log("mise a jour : " + s);
            Core.note(s);
            if (ready != null) Core.main.post(() -> { if (now || calm()) offer(); });
        }, "maj").start();
    }
    private static boolean calm() { return (Core.state() & 192) == 0; } // pas de question au milieu d'un reglage
    static boolean newer(String a, String b) {
        String[] x = a.split("\\."), y = b.split("\\.");
        for (int i = 0; i < Math.max(x.length, y.length); i++) {
            int p = i < x.length ? Integer.parseInt(x[i]) : 0, q = i < y.length ? Integer.parseInt(y[i]) : 0;
            if (p != q) return p > q;
        }
        return false;
    }
    private static String look(boolean now) throws Exception {
        boolean trial = !BuildConfig.DEPOT.isEmpty();
        HttpURLConnection c = (HttpURLConnection) new URL(trial ? BuildConfig.DEPOT : API).openConnection();
        c.setConnectTimeout(10000);
        c.setReadTimeout(20000);
        c.setRequestProperty("User-Agent", "MeshLink/" + BuildConfig.VERSION_NAME);
        int code = c.getResponseCode();
        if (code == 404) return now ? "aucune version publiée" : "";
        if (code != 200) return now ? "GitHub répond " + code : "";
        ByteArrayOutputStream o = new ByteArrayOutputStream();
        byte[] b = new byte[65536];
        try (InputStream i = c.getInputStream()) { for (int n; o.size() < 2000000 && (n = i.read(b)) > 0; ) o.write(b, 0, n); }
        JSONObject j = new JSONObject(o.toString("UTF-8"));
        String v = j.getString("tag_name").replaceFirst("^[vV]", ""), u = "";
        if (!newer(v, BuildConfig.VERSION_NAME)) { ready = null; return now ? "à jour, version " + BuildConfig.VERSION_NAME : ""; }
        JSONArray a = j.getJSONArray("assets");
        for (int k = 0; k < a.length(); k++) if (NAME.equals(a.getJSONObject(k).optString("name"))) u = a.getJSONObject(k).optString("browser_download_url");
        if (!u.startsWith(trial ? "http://127.0.0.1:" : FILES)) { ready = null; return "version " + v + " sans fichier pour le téléphone"; }
        link = u;
        shown = false;
        ready = v;
        return "version " + v + " disponible";
    }
    /** Annonce la nouvelle version. MeshLink n'est plus a l'ecran : elle attend la prochaine ouverture. */
    private static void offer() {
        Main a = Core.screen;
        if (a == null || a.isFinishing()) return;
        shown = true;
        if (ask != null) ask.dismiss();
        Dialog d = ask = new Dialog(a, android.R.style.Theme_Material_Dialog_NoActionBar);
        LinearLayout c = new LinearLayout(a), r = new LinearLayout(a);
        int m = Gateway.dp(a, 22);
        c.setOrientation(LinearLayout.VERTICAL);
        c.setBackground(Gateway.shape(a, Gateway.CARD, Gateway.RULE, 22));
        c.setPadding(m, m, m, m);
        Gateway.text(c, "MeshLink " + ready + " est disponible", 20, Gateway.TEXT, 0).setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
        Gateway.text(c, "Votre navigateur télécharge le fichier. Ouvrez-le ensuite : il remplace la version " + BuildConfig.VERSION_NAME + " et garde vos réglages.", 16, Gateway.SOFT, 10);
        TextView later = Gateway.key(r, "Plus tard", false, v -> d.dismiss()), get = Gateway.key(r, "Télécharger", true, v -> { d.dismiss(); fetch(a); });
        for (TextView t : new TextView[] {later, get}) t.setLayoutParams(new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.MATCH_PARENT, 1));
        ((LinearLayout.LayoutParams) get.getLayoutParams()).leftMargin = Gateway.dp(a, 10);
        LinearLayout.LayoutParams q = new LinearLayout.LayoutParams(-1, -2);
        q.topMargin = m;
        c.addView(r, q);
        d.setContentView(c);
        Window w = d.getWindow();
        w.setBackgroundDrawable(new ColorDrawable(0));
        w.setLayout(Math.min(a.getResources().getDisplayMetrics().widthPixels - 2 * Gateway.dp(a, 20), Gateway.dp(a, 420)), LinearLayout.LayoutParams.WRAP_CONTENT);
        d.show();
        Core.log("mise a jour : version " + ready + " proposee");
    }
    private static void fetch(Main a) {
        try {
            a.startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(link)));
            Core.log("mise a jour : navigateur ouvert");
            Core.note("version " + ready + ", à ouvrir une fois téléchargée");
        } catch (Exception e) { Core.log("mise a jour : pas de navigateur"); Core.note("aucun navigateur sur ce téléphone"); }
    }
}
