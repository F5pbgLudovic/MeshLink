// MeshLink Android - (c) 2026 F5PBG - GPL v3
// Heure du reveil ou fin du minuteur ; telephone redemarre, mis a jour, remis a l'heure : la prochaine sonnerie est confiee de nouveau a Android.
package fr.f5pbg.meshlink;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;

public class Wake extends BroadcastReceiver {
    @Override public void onReceive(Context c, Intent i) {
        Core.start(c);
        if ("reveil".equals(i.getAction())) { Core.log("sonnerie : heure atteinte"); if (Core.screen == null) Stay.begin(c); }
        else Core.arm();
        String a = i.getAction();
        if (Intent.ACTION_MY_PACKAGE_REPLACED.equals(a)) c.getSharedPreferences("maj", 0).edit().remove("confirme").apply(); // la prochaine pourra peut-etre se faire seule
        if ((Intent.ACTION_MY_PACKAGE_REPLACED.equals(a) || Intent.ACTION_BOOT_COMPLETED.equals(a)) && (Core.state() & 4) != 0) Stay.begin(c); // rester relie
    }
}
