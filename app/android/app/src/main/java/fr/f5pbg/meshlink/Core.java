// MeshLink Android - (c) 2026 F5PBG - GPL v3
// Pont entre Android et le coeur commun (app/core) : il vit avec le programme, avec ou sans l'ecran.
package fr.f5pbg.meshlink;

import android.app.AlarmManager;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.Intent;
import android.media.AudioAttributes;
import android.media.AudioFormat;
import android.media.AudioTrack;
import android.os.Handler;
import android.os.Looper;
import android.os.PersistableBundle;
import android.view.Surface;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;

final class Core {
    static { System.loadLibrary("meshlink"); }
    static native void init(String dir);
    static native void surface(Surface s, int w, int h);
    static native void touch(int x, int y, boolean down);
    static native boolean back();                    // faux : deja a l'accueil
    static native void run(boolean visible, boolean service);
    static native long next();                       // prochain reveil ou fin du minuteur, secondes UTC, 0 si aucun
    static native int state();                       // bits : 1 sonne, 2 rappel attendu, 4 rester relie, 8 ecran allume, 16 relie, 32 mises a jour manuelles, 64 echange de reglages en cours, 128 reglages modifies et pas encore enregistres, 256 c'est le minuteur qui sonne, 512 l'horloge est affichee
    static native void fill(short[] b);
    static native String journal();
    static native void log(String s);
    static native void note(String s);               // etat des mises a jour
    static native void pasted(String s);             // texte demande par askPaste
    static native boolean spoken(String s);          // texte dicte ; faux : trop long, la fin n'y est pas
    static native void here(double la, double lo, String why); // position du telephone ; why : pourquoi elle manque, sinon null
    static native String[] readGateway();            // bloquant : erreur, nom, nom court, Gaulix, compte present, source, position, version
    static native String writeGateway(String[] v);   // bloquant : nom, nom court, Gaulix, identifiant, mot de passe, source, position
    static native String gatewayStep();

    static final String MESSAGES = "messages", LINK = "liaison", ALARM = "reveil";
    static final Handler main = new Handler(Looper.getMainLooper());
    static Context app;
    static Main screen;                              // ecran visible, ou null
    private static long armed = -1;

    static synchronized void start(Context c) {
        if (app != null) return;
        app = c.getApplicationContext();
        NotificationManager m = app.getSystemService(NotificationManager.class);
        m.createNotificationChannel(new NotificationChannel(MESSAGES, "Messages reçus", NotificationManager.IMPORTANCE_HIGH));
        m.createNotificationChannel(new NotificationChannel(LINK, "Liaison en arrière-plan", NotificationManager.IMPORTANCE_LOW));
        NotificationChannel a = new NotificationChannel(ALARM, "Réveil et minuteur", NotificationManager.IMPORTANCE_HIGH);
        a.setSound(null, null); // la sonnerie est celle de MeshLink
        a.setLockscreenVisibility(Notification.VISIBILITY_PUBLIC);
        m.createNotificationChannel(a);
        init(app.getFilesDir().getPath() + "/");
    }
    static PendingIntent open() {
        return PendingIntent.getActivity(app, 0, new Intent(app, Main.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK), PendingIntent.FLAG_IMMUTABLE);
    }
    /** Confie le prochain reveil, ou la fin du minuteur, a Android, qui rouvrira MeshLink a l'heure dite, meme ferme. */
    static void arm() {
        long n = next();
        if (n == armed) return;
        armed = n;
        AlarmManager m = app.getSystemService(AlarmManager.class);
        PendingIntent p = PendingIntent.getBroadcast(app, 1, new Intent(app, Wake.class).setAction("reveil"), PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
        if (n == 0) { m.cancel(p); return; }
        try {
            m.setAlarmClock(new AlarmManager.AlarmClockInfo(n * 1000, open()), p);
            log("sonnerie confiee a Android");
        } catch (SecurityException e) { log("sonnerie refusee par Android"); }
    }

    // ---- appele par le coeur, depuis ses propres taches
    static byte[] get(String url) { return post(url, null); }
    static byte[] post(String url, String body) { // body : a envoyer, ou null pour lire
        HttpURLConnection c = null;
        boolean keep = false; // une reponse lue jusqu'au bout laisse la connexion ouverte pour la demande suivante
        try {
            c = (HttpURLConnection) new URL(url).openConnection();
            c.setConnectTimeout(10000);
            c.setReadTimeout(10000);
            c.setRequestProperty("User-Agent", "MeshLink/" + BuildConfig.VERSION_NAME);
            if (body != null) {
                c.setDoOutput(true);
                c.setRequestProperty("Content-Type", "text/plain;charset=UTF-8");
                try (OutputStream o = c.getOutputStream()) { o.write(body.getBytes(StandardCharsets.UTF_8)); }
            }
            if (c.getResponseCode() != 200) { log("reponse " + c.getResponseCode() + " de " + c.getURL().getHost()); return null; } // le nom du serveur seulement : l'adresse complete contient la position
            ByteArrayOutputStream o = new ByteArrayOutputStream();
            byte[] b = new byte[8192];
            try (InputStream i = c.getInputStream()) { for (int n; o.size() < 500000 && (n = i.read(b)) > 0; ) o.write(b, 0, n); }
            keep = true;
            return o.size() > 0 ? o.toByteArray() : null;
        } catch (Exception e) {
            return null;
        } finally { if (c != null && !keep) c.disconnect(); }
    }
    static void notify(String title, String text) {
        try {
            app.getSystemService(NotificationManager.class).notify((int) (System.nanoTime() >> 20) | 1024, new Notification.Builder(app, MESSAGES).setSmallIcon(R.drawable.note).setColor(0xffffb03a)
                .setContentTitle(title).setContentText(text).setStyle(new Notification.BigTextStyle().bigText(text)).setContentIntent(open()).setAutoCancel(true).build());
        } catch (Exception e) { log("notification impossible"); }
    }
    private static volatile Thread player;
    static synchronized void sound(boolean on, boolean alarm) {
        player = null; // l'ancienne sortie se ferme d'elle-meme
        if (!on) return;
        Thread t = new Thread(() -> {
            AudioTrack a = null;
            try {
                int n = Math.max(4096, AudioTrack.getMinBufferSize(44100, AudioFormat.CHANNEL_OUT_MONO, AudioFormat.ENCODING_PCM_16BIT));
                a = new AudioTrack(new AudioAttributes.Builder().setUsage(alarm ? AudioAttributes.USAGE_ALARM : AudioAttributes.USAGE_NOTIFICATION).setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION).build(),
                    new AudioFormat.Builder().setSampleRate(44100).setChannelMask(AudioFormat.CHANNEL_OUT_MONO).setEncoding(AudioFormat.ENCODING_PCM_16BIT).build(), n, AudioTrack.MODE_STREAM, 0);
                a.play();
                short[] b = new short[882];
                while (player == Thread.currentThread()) { fill(b); if (a.write(b, 0, b.length) < 0) break; }
            } catch (Exception e) { log("son impossible"); }
            if (a != null) a.release();
        }, "son");
        player = t;
        t.start();
    }
    static void changed() { main.post(() -> { if (screen != null) screen.apply(); }); } // une option vient de changer
    static void openGateway() { main.post(() -> { if (screen != null) screen.startActivity(new Intent(screen, Gateway.class)); }); }
    static void copy(String s, boolean secret) {
        main.post(() -> {
            try {
                ClipData d = ClipData.newPlainText("MeshLink", s);
                if (secret) { PersistableBundle x = new PersistableBundle(); x.putBoolean("android.content.extra.IS_SENSITIVE", true); d.getDescription().setExtras(x); } // Android 13 et suivants ne l'affiche pas
                app.getSystemService(ClipboardManager.class).setPrimaryClip(d);
            } catch (Exception e) { log("copie impossible"); }
        });
    }
    static void askPaste() {
        main.post(() -> {
            String s = "";
            try {
                ClipData d = app.getSystemService(ClipboardManager.class).getPrimaryClip();
                if (d != null && d.getItemCount() > 0) s = d.getItemAt(0).coerceToText(app).toString();
            } catch (Exception e) { log("collage impossible"); }
            pasted(s.length() > 250 ? s.substring(0, 250) : s); // plus long qu'aucun reglage : la saisie le dira
        });
    }
    static void dictate() { main.post(() -> { if (screen != null) screen.dictate(); }); }
    static void locate(boolean ask) { main.post(() -> Where.find(ask)); }
    static void searchUpdate() { main.post(() -> Update.search(true)); }
    static void send() { main.post(() -> { if (screen != null) screen.sendJournal(); }); }
}
