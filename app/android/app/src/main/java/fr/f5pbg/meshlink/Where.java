// MeshLink Android - (c) 2026 F5PBG - GPL v3
// Position approchee du telephone, pour la page Marees : seulement si on la choisit. Elle reste dans le telephone, rien ne la transmet.
package fr.f5pbg.meshlink;

import android.Manifest;
import android.content.Context;
import android.content.pm.PackageManager;
import android.location.Location;
import android.location.LocationListener;
import android.location.LocationManager;
import android.os.Build;
import android.os.Bundle;
import android.os.SystemClock;
import java.util.List;

final class Where {
    static final int ASK = 2; // numero de la demande d'autorisation, faite par Main
    private static final String COARSE = Manifest.permission.ACCESS_COARSE_LOCATION;
    private static long got; // derniere position recue

    /** ask : on vient de la choisir ; sinon rien n'est demande. L'autorisation peut n'avoir valu qu'une fois : le dire. */
    static void find(boolean ask) {
        final Context c = Core.app;
        if (c.checkSelfPermission(COARSE) != PackageManager.PERMISSION_GRANTED) {
            if (ask && Core.screen != null) Core.screen.requestPermissions(new String[] {COARSE}, ASK);
            else Core.here(0, 0, "Autorisation terminée : toucher pour la redonner.");
            return;
        }
        if (!ask && got != 0 && SystemClock.elapsedRealtime() - got < 300000) return; // elle a moins de cinq minutes
        try { look(c); } catch (Exception e) { Core.log("position du telephone impossible"); Core.here(0, 0, "Position introuvable pour l'instant."); }
    }
    static void answer(boolean yes) { if (yes) find(true); else Core.here(0, 0, "Position refusée : Réglages du téléphone, MeshLink."); }

    private static void look(Context c) {
        final LocationManager m = c.getSystemService(LocationManager.class);
        final List<String> on = m.getProviders(true);
        final boolean s = Build.VERSION.SDK_INT >= 31; // avant Android 12, une position approchee ne vient que du reseau
        final String p = s && on.contains(LocationManager.FUSED_PROVIDER) ? LocationManager.FUSED_PROVIDER : on.contains(LocationManager.NETWORK_PROVIDER) ? LocationManager.NETWORK_PROVIDER : s && on.contains(LocationManager.GPS_PROVIDER) ? LocationManager.GPS_PROVIDER : null;
        if (p == null) { Core.here(0, 0, "Localisation coupée sur le téléphone."); return; }
        final Location old = m.getLastKnownLocation(p);
        if (old != null && SystemClock.elapsedRealtimeNanos() - old.getElapsedRealtimeNanos() < 600000000000L) { give(old); return; } // moins de dix minutes
        if (Build.VERSION.SDK_INT >= 30) { m.getCurrentLocation(p, null, c.getMainExecutor(), l -> give(l != null ? l : old)); return; } // rend une position vide apres trente secondes
        final boolean[] done = {false};
        final LocationListener w = new LocationListener() {
            @Override public void onLocationChanged(Location l) { if (!done[0]) { done[0] = true; give(l); } }
            @Override public void onStatusChanged(String a, int b, Bundle d) { }
            @Override public void onProviderEnabled(String a) { }
            @Override public void onProviderDisabled(String a) { }
        };
        m.requestSingleUpdate(p, w, null);
        Core.main.postDelayed(() -> { if (!done[0]) { done[0] = true; m.removeUpdates(w); give(old); } }, 30000);
    }
    private static void give(Location l) {
        if (l == null) { Core.here(0, 0, "Position introuvable pour l'instant."); return; }
        got = SystemClock.elapsedRealtime();
        Core.here(l.getLatitude(), l.getLongitude(), null);
        Core.log("position du telephone recue"); // jamais sa valeur
    }
}
