// MeshLink Android - (c) 2026 F5PBG - GPL v3
// Garde MeshLink en marche hors de l'ecran : liaison conservee si l'option est choisie, reveil ou minuteur qui sonne, rappel attendu.
package fr.f5pbg.meshlink;

import android.app.Notification;
import android.app.NotificationManager;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.os.Build;
import android.os.IBinder;
import android.os.PowerManager;

public class Stay extends Service {
    static boolean on;
    private PowerManager.WakeLock lock;
    private int shown = -1;
    private long begun;

    static void begin(Context c) {
        if (on) return;
        try { c.startForegroundService(new Intent(c, Stay.class)); } catch (Exception e) { Core.log("service refuse : " + e.getClass().getSimpleName()); }
    }
    private final Runnable tick = new Runnable() {
        @Override public void run() {
            int s = Core.state();
            Core.arm();
            if ((s & 71) == 0 && System.currentTimeMillis() - begun > 5000) { stopSelf(); return; }
            show(s);
            Core.main.postDelayed(this, 1000);
        }
    };
    private void show(int s) {
        boolean ring = (s & 1) != 0 && Core.screen == null;
        int k = ring ? 100 + (s & 256) : s & 86;
        if (k == shown) return;
        shown = k;
        String t = ring ? (s & 256) != 0 ? "Minuteur terminé" : "Réveil" : (s & 64) != 0 ? "Réglage de l'appareil en cours" : (s & 2) != 0 ? "Réveil : rappel dans quelques minutes" : (s & 16) != 0 ? "Relié à l'appareil" : "Recherche de l'appareil";
        Notification.Builder b = new Notification.Builder(this, ring ? Core.ALARM : Core.LINK).setSmallIcon(R.drawable.note).setColor(0xffffb03a).setContentTitle("MeshLink").setContentText(t).setContentIntent(Core.open()).setOngoing(true);
        if (ring) b.setCategory(Notification.CATEGORY_ALARM).setFullScreenIntent(Core.open(), true); // s'ouvre par-dessus l'ecran verrouille
        int id = ring ? 2 : 1;
        if (Build.VERSION.SDK_INT >= 29) startForeground(id, b.build(), ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE);
        else startForeground(id, b.build());
        getSystemService(NotificationManager.class).cancel(3 - id);
    }
    @Override public void onCreate() {
        super.onCreate();
        Core.start(this);
        on = true;
        begun = System.currentTimeMillis();
        lock = getSystemService(PowerManager.class).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "MeshLink:liaison");
        lock.acquire();
        Core.run(Core.screen != null, true);
        show(Core.state());
        Core.main.postDelayed(tick, 1000);
    }
    @Override public int onStartCommand(Intent i, int f, int id) { return START_STICKY; }
    @Override public IBinder onBind(Intent i) { return null; }
    @Override public void onDestroy() {
        on = false;
        Core.main.removeCallbacks(tick);
        lock.release();
        Core.run(Core.screen != null, false);
        super.onDestroy();
    }
}
