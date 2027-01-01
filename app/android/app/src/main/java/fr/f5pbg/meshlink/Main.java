// MeshLink Android - (c) 2026 F5PBG - GPL v3
package fr.f5pbg.meshlink;

import android.Manifest;
import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.graphics.Rect;
import android.os.Build;
import android.os.Bundle;
import android.speech.RecognizerIntent;
import android.view.MotionEvent;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.WindowManager;
import android.widget.FrameLayout;
import android.widget.Toast;
import java.util.ArrayList;
import java.util.Collections;

public class Main extends Activity implements SurfaceHolder.Callback {
    private static final int SPEECH = 3;
    private boolean asked;
    private SurfaceView face;
    private int edge; // largeur reservee au glissement vers le minuteur, 0 si aucune
    private final Runnable tick = new Runnable() {
        @Override public void run() {
            Core.arm();
            apply();
            Core.main.postDelayed(this, 1000);
        }
    };

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        Core.start(this);
        SurfaceView v = new SurfaceView(this);
        v.getHolder().addCallback(this);
        v.setOnTouchListener((w, e) -> {
            int a = e.getActionMasked();
            if (a == MotionEvent.ACTION_DOWN || a == MotionEvent.ACTION_MOVE || a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_CANCEL)
                Core.touch((int) e.getX(), (int) e.getY(), a == MotionEvent.ACTION_DOWN || a == MotionEvent.ACTION_MOVE);
            return true;
        });
        FrameLayout r = new FrameLayout(this);
        r.setFitsSystemWindows(true); // depuis Android 15, la page passe sous les barres du telephone : la facade reste entre elles
        r.addView(face = v);
        setContentView(r);
    }
    @Override protected void onStart() {
        super.onStart();
        Core.screen = this;
        Core.run(true, Stay.on);
        tick.run();
        if ((Core.state() & 32) == 0) Update.search(false);
    }
    @Override protected void onStop() {
        super.onStop();
        Core.main.removeCallbacks(tick);
        Core.arm();
        Core.screen = null;
        if ((Core.state() & 71) != 0) Stay.begin(this); // rester relie, sonnerie ou rappel en cours, reglages en route vers l'appareil
        Core.run(false, Stay.on);
    }
    /** Applique l'etat du coeur : veille, ecran de verrouillage, autorisations. */
    void apply() {
        int s = Core.state();
        boolean ring = (s & 1) != 0;
        if ((s & 73) != 0) getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        else getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if (Build.VERSION.SDK_INT >= 27) { setShowWhenLocked(ring); setTurnScreenOn(ring); }
        else if (ring) getWindow().addFlags(WindowManager.LayoutParams.FLAG_SHOW_WHEN_LOCKED | WindowManager.LayoutParams.FLAG_TURN_SCREEN_ON);
        else getWindow().clearFlags(WindowManager.LayoutParams.FLAG_SHOW_WHEN_LOCKED | WindowManager.LayoutParams.FLAG_TURN_SCREEN_ON);
        int w = (s & 512) != 0 ? face.getWidth() : 0, k = Math.min(w, face.getHeight());
        if (Build.VERSION.SDK_INT >= 29 && w != edge) { // sur l'horloge, glisser depuis le bord ouvre le minuteur au lieu de quitter l'application
            edge = w;
            face.setSystemGestureExclusionRects(w == 0 ? Collections.emptyList() : Collections.singletonList(new Rect(0, k * 36 / 480, w, k * 240 / 480)));
        }
        if ((s & 4) != 0) Stay.begin(this);
        if (!asked && ((s & 4) != 0 || Core.next() != 0)) {
            asked = true;
            if (Build.VERSION.SDK_INT >= 33 && checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED) requestPermissions(new String[] {Manifest.permission.POST_NOTIFICATIONS}, 1);
        }
    }
    @Override public void onRequestPermissionsResult(int code, String[] p, int[] r) {
        super.onRequestPermissionsResult(code, p, r);
        if (code == Where.ASK) Where.answer(r.length > 0 && r[0] == PackageManager.PERMISSION_GRANTED);
    }
    /** Dictee du telephone : c'est elle qui ecoute, dans sa propre fenetre. MeshLink n'a pas acces au micro et ne recoit que le texte. */
    void dictate() {
        try {
            startActivityForResult(new Intent(RecognizerIntent.ACTION_RECOGNIZE_SPEECH).putExtra(RecognizerIntent.EXTRA_LANGUAGE_MODEL, RecognizerIntent.LANGUAGE_MODEL_FREE_FORM)
                .putExtra(RecognizerIntent.EXTRA_PROMPT, "Dictez votre message").putExtra(RecognizerIntent.EXTRA_MAX_RESULTS, 1), SPEECH);
            Core.log("dictee ouverte");
        } catch (ActivityNotFoundException | SecurityException e) {
            Core.log("pas de dictee sur ce telephone");
            Toast.makeText(this, "Ce téléphone n'a pas de dictée vocale : installez ou activez l'application Google.", Toast.LENGTH_LONG).show();
        }
    }
    @Override protected void onActivityResult(int code, int result, Intent d) {
        super.onActivityResult(code, result, d);
        if (code != SPEECH) return;
        ArrayList<String> l = d == null ? null : d.getStringArrayListExtra(RecognizerIntent.EXTRA_RESULTS);
        String s = result != RESULT_OK || l == null || l.isEmpty() || l.get(0) == null ? "" : l.get(0).replace('\u00a0', ' ').replace('\u202f', ' ');
        Core.log(s.isEmpty() ? "dictee fermee, resultat " + result : "dictee recue, " + s.length() + " lettres"); // jamais son texte
        if (!s.isEmpty() && !Core.spoken(s)) Toast.makeText(this, "Message trop long : la fin n'a pas été gardée.", Toast.LENGTH_LONG).show();
    }
    void sendJournal() {
        startActivity(Intent.createChooser(new Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_SUBJECT, "Journal MeshLink").putExtra(Intent.EXTRA_TEXT, Core.journal()), "Envoyer le journal"));
    }
    @Override public void onBackPressed() { if (!Core.back()) moveTaskToBack(true); }
    @Override public void surfaceCreated(SurfaceHolder h) { }
    @Override public void surfaceChanged(SurfaceHolder h, int f, int w, int t) { Core.surface(h.getSurface(), w, t); }
    @Override public void surfaceDestroyed(SurfaceHolder h) { Core.surface(null, 0, 0); }
}
