// MeshLink Android - (c) 2026 F5PBG - GPL v3
// Reglages du boitier Ethernet : formulaire du telephone, travail fait par app/core/Setup.cpp.
package fr.f5pbg.meshlink;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.content.res.ColorStateList;
import android.net.Uri;
import android.os.Bundle;
import android.text.InputType;
import android.text.method.PasswordTransformationMethod;
import android.view.Gravity;
import android.view.View;
import android.view.WindowManager;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputMethodManager;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;

public class Gateway extends Activity {
    static final int BODY = 0xff080c10, CARD = 0xff181d22, KEY = 0xff262d34, RULE = 0xff2c353d, TEXT = 0xfff0f3f5, SOFT = 0xff97a4ad, AMBER = 0xffffb03a, GOOD = 0xff7be08a, BAD = 0xffff6a4d, DARK = 0xff18140e;
    private static final String[] SOURCES = {"Fixe", "GPS", "Ethernet"};
    private static boolean busy; // le travail continue si la page est recreee
    private EditText call, name, user, pass, place;
    private TextView state, account, save, get, placeHelp, eye;
    private TextView[] net, source;
    private LinearLayout form, login;
    private ProgressBar bar;
    private int netOn, sourceOn;
    private boolean read;

    // Formes communes, employees aussi par Update
    static int dp(Context c, float v) { return Math.round(v * c.getResources().getDisplayMetrics().density); }
    static GradientDrawable shape(Context c, int color, int line, float r) { GradientDrawable g = new GradientDrawable(); g.setColor(color); g.setCornerRadius(dp(c, r)); if (line != 0) g.setStroke(dp(c, 1), line); return g; }
    private int dp(float v) { return dp(this, v); }
    private GradientDrawable shape(int color, int line, float r) { return shape(this, color, line, r); }
    private static LinearLayout.LayoutParams at(Context c, int w, int top) { LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(w, LinearLayout.LayoutParams.WRAP_CONTENT); p.topMargin = dp(c, top); return p; }
    private LinearLayout.LayoutParams at(int w, int top) { return at(this, w, top); }
    static TextView text(LinearLayout p, String s, float size, int color, int top) {
        TextView t = new TextView(p.getContext());
        t.setText(s); t.setTextSize(size); t.setTextColor(color); t.setLineSpacing(0, 1.15f);
        p.addView(t, at(p.getContext(), -1, top));
        return t;
    }
    static TextView key(LinearLayout p, String s, boolean main, View.OnClickListener c) {
        TextView t = new TextView(p.getContext());
        int x = dp(p.getContext(), 14), y = dp(p.getContext(), 8);
        t.setText(s); t.setTextSize(16); t.setGravity(Gravity.CENTER); t.setMinHeight(dp(p.getContext(), 48)); t.setPadding(x, y, x, y);
        look(t, main);
        t.setOnClickListener(c);
        p.addView(t);
        return t;
    }
    private static void look(TextView t, boolean on) { t.setTextColor(on ? DARK : TEXT); t.setSelected(on); t.setBackground(new RippleDrawable(ColorStateList.valueOf(0x40ffffff), shape(t.getContext(), on ? AMBER : KEY, 0, 12), null)); }
    private LinearLayout card(String title) {
        LinearLayout c = new LinearLayout(this);
        c.setOrientation(LinearLayout.VERTICAL);
        c.setBackground(shape(CARD, RULE, 16));
        c.setPadding(dp(16), dp(14), dp(16), dp(16));
        form.addView(c, at(-1, 14));
        text(c, title, 18, TEXT, 0).setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
        return c;
    }
    private EditText field(LinearLayout p, String label, int type) {
        text(p, label, 14, SOFT, 12);
        EditText e = new EditText(this);
        e.setSingleLine(true); e.setInputType(type); // dans cet ordre : l'inverse montre les mots de passe
        e.setTextSize(17); e.setTextColor(TEXT); e.setHintTextColor(0xff5f6a72);
        e.setBackground(shape(BODY, RULE, 10));
        e.setPadding(dp(12), dp(11), dp(12), dp(11));
        e.setContentDescription(label);
        e.setImeOptions(EditorInfo.IME_ACTION_NEXT);
        e.setImportantForAutofill(View.IMPORTANT_FOR_AUTOFILL_NO);
        e.setOnFocusChangeListener((v, f) -> e.setBackground(shape(BODY, f ? AMBER : RULE, 10)));
        p.addView(e, at(-1, 4));
        return e;
    }
    private TextView[] choice(LinearLayout p, String[] s, Pick k) {
        LinearLayout r = new LinearLayout(this);
        p.addView(r, at(-1, 10));
        TextView[] t = new TextView[s.length];
        for (int i = 0; i < s.length; i++) {
            final int n = i;
            t[i] = key(r, s[i], false, v -> k.on(n));
            t[i].setTextSize(15);
            LinearLayout.LayoutParams q = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.MATCH_PARENT, 1);
            if (i > 0) q.leftMargin = dp(8);
            t[i].setLayoutParams(q);
        }
        return t;
    }
    private interface Pick { void on(int i); }

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        Core.start(this);
        ScrollView s = new ScrollView(this);
        s.setBackgroundColor(BODY);
        s.setFillViewport(true);
        form = new LinearLayout(this);
        form.setOrientation(LinearLayout.VERTICAL);
        form.setPadding(dp(16), dp(14), dp(16), dp(24));
        s.addView(form);
        LinearLayout head = new LinearLayout(this);
        head.setGravity(Gravity.CENTER_VERTICAL);
        form.addView(head);
        TextView back = key(head, "‹", false, v -> onBackPressed());
        back.setTextSize(26); back.setPadding(dp(18), 0, dp(18), dp(3)); back.setContentDescription("Retour");
        TextView t = new TextView(this);
        t.setText("Régler le boîtier"); t.setTextSize(24); t.setTextColor(TEXT); t.setPadding(dp(14), 0, 0, 0); t.setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
        head.addView(t);
        state = text(form, "", 15, SOFT, 12);
        state.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
        bar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        bar.setIndeterminate(true);
        bar.setIndeterminateTintList(ColorStateList.valueOf(AMBER));
        form.addView(bar, at(-1, 4));

        int plain = InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS, caps = plain | InputType.TYPE_TEXT_FLAG_CAP_CHARACTERS;
        LinearLayout c = card("Votre station");
        call = field(c, "Indicatif ou nom", caps);
        name = field(c, "Nom court du boîtier, 4 caractères au plus", caps);
        c = card("Réseau");
        net = choice(c, new String[] {"Gaulix", "Public Meshtastic"}, i -> { netOn = i; refresh(); });
        login = new LinearLayout(this);
        login.setOrientation(LinearLayout.VERTICAL);
        c.addView(login, at(-1, 0));
        user = field(login, "Identifiant Gaulix", plain | InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD);
        pass = field(login, "Mot de passe Gaulix", InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_PASSWORD);
        eye = text(login, "Voir le mot de passe", 15, AMBER, 4);
        eye.setPadding(0, dp(8), 0, dp(4));
        eye.setOnClickListener(v -> hide(pass.getTransformationMethod() == null));
        account = text(login, "", 14, SOFT, 4);
        get = text(login, "Obtenir un compte", 15, AMBER, 8);
        get.setPadding(0, dp(8), 0, dp(4));
        get.setOnClickListener(v -> { try { startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse("https://gaulix.fr/docs-parametrage/"))); } catch (Exception e) { say("Page à ouvrir : gaulix.fr", BAD); } });
        c = card("Position transmise");
        source = choice(c, SOURCES, i -> { sourceOn = i; refresh(); });
        place = field(c, "Locator", caps);
        placeHelp = text(c, "", 14, SOFT, 8);
        LinearLayout foot = new LinearLayout(this);
        form.addView(foot, at(-1, 18));
        save = key(foot, "Enregistrer dans le boîtier", true, v -> write());
        save.setLayoutParams(new LinearLayout.LayoutParams(-1, dp(54)));
        FrameLayout r = new FrameLayout(this);
        r.setBackgroundColor(BODY);
        r.setFitsSystemWindows(true); // depuis Android 15, la page passe sous les barres et le clavier : le formulaire se retrecit, et garde a la vue le champ touche
        r.addView(s);
        setContentView(r);
        refresh();
        if (busy) watch(); else read();
    }
    @Override protected void onStop() { super.onStop(); if (busy) Stay.begin(this); } // le travail continue hors de l'ecran
    private void refresh() {
        for (int i = 0; i < net.length; i++) look(net[i], i == netOn);
        for (int i = 0; i < source.length; i++) look(source[i], i == sourceOn);
        login.setVisibility(netOn == 0 ? View.VISIBLE : View.GONE);
        placeHelp.setText(sourceOn == 0 ? "C'est le centre du carré qui est transmis, pas votre adresse. Six caractères au plus." : sourceOn == 1 ? "Il faut un module GPS RAK12500 dans le boîtier." : "Position envoyée par une application Meshtastic reliée au boîtier.");
        place.setEnabled(sourceOn == 0);
        place.setAlpha(sourceOn == 0 ? 1 : .45f);
        save.setText(read ? "Enregistrer dans le boîtier" : "Relire le boîtier");
        save.setEnabled(!busy);
        save.setAlpha(busy ? .45f : 1);
        bar.setVisibility(busy ? View.VISIBLE : View.INVISIBLE);
        if (busy) getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON); else getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    }
    private void say(String s, int color) { state.setText(s); state.setTextColor(color); }
    private void watch() { // avancement, jusqu'a la fin du travail
        refresh();
        Core.main.postDelayed(new Runnable() {
            @Override public void run() { if (!busy || isDestroyed()) { if (!isDestroyed()) refresh(); return; } say(Core.gatewayStep() + "…", SOFT); Core.main.postDelayed(this, 300); }
        }, 100);
    }
    private void read() {
        busy = true;
        watch();
        new Thread(() -> {
            String[] r = Core.readGateway();
            Core.main.post(() -> {
                busy = false;
                if (isDestroyed()) return;
                read = r[0].isEmpty();
                if (read) {
                    call.setText(r[1]); name.setText(r[2]);
                    netOn = r[3].isEmpty() ? 1 : 0;
                    account.setText(r[4].isEmpty() ? "Un compte gratuit est nécessaire." : "Un compte est déjà enregistré dans le boîtier. Laissez vide pour le garder.");
                    sourceOn = Integer.parseInt(r[5]); place.setText(r[6]);
                    say("Boîtier lu, " + r[7] + ".", GOOD);
                } else say(r[0], BAD);
                refresh();
            });
        }, "lecture").start();
    }
    private void hide(boolean on) {
        pass.setTransformationMethod(on ? PasswordTransformationMethod.getInstance() : null);
        pass.setSelection(pass.length());
        eye.setText(on ? "Voir le mot de passe" : "Cacher le mot de passe");
    }
    private void write() {
        if (busy) return;
        if (!read) { read(); return; }
        View f = getCurrentFocus();
        if (f != null) { getSystemService(InputMethodManager.class).hideSoftInputFromWindow(f.getWindowToken(), 0); f.clearFocus(); }
        String[] v = {call.getText().toString().trim(), name.getText().toString().trim(), netOn == 0 ? "1" : "", user.getText().toString().trim(), pass.getText().toString(), "" + sourceOn, place.getText().toString().trim()};
        busy = true;
        watch();
        ((ScrollView) form.getParent()).smoothScrollTo(0, 0);
        new Thread(() -> {
            String e = Core.writeGateway(v);
            Core.main.post(() -> {
                busy = false;
                if (isDestroyed()) return;
                if (e.isEmpty()) { user.setText(""); pass.setText(""); hide(true); }
                say(e.isEmpty() ? "Boîtier réglé et relu, tout est conforme." : e, e.isEmpty() ? GOOD : BAD);
                refresh();
            });
        }, "ecriture").start();
    }
    @Override public void onBackPressed() {
        if (busy) { say("Réglage en cours, encore un instant…", AMBER); return; }
        super.onBackPressed();
    }
}
