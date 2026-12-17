package tr.daxen.futbol;

import android.app.Activity;
import android.content.Context;
import android.content.pm.PackageInfo;
import android.os.Build;
import android.os.Bundle;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.view.View;
import android.view.WindowManager;

/**
 * PFE 13 kumandası: telefon yatay tutulur, klasik oyun kolu (solda sabit çubuk, sağda tuşlar). CYD maçı
 * ekranda oynatır. İSİMLER tuşu ad düzenleme görünümünü açar.
 */
public class MainActivity extends Activity implements Link.Listener, PadView.Host, NamesView.Host {
    private Link link;
    private PadView pad;
    private NamesView names;
    private boolean namesOpen;
    private Vibrator vib;
    private final Stadium stadium = new Stadium();

    static int versionCode(Context c) {
        try {
            PackageInfo pi = c.getPackageManager().getPackageInfo(c.getPackageName(), 0);
            return (int) (Build.VERSION.SDK_INT >= 28 ? pi.getLongVersionCode() : pi.versionCode);
        } catch (Exception e) {
            return 1;
        }
    }

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        vib = (Vibrator) getSystemService(VIBRATOR_SERVICE);
        link = new Link(this, this);
        pad = new PadView(this, link, this);
        names = new NamesView(this, link, this);
        setContentView(pad);
        hideBars();
    }

    @SuppressWarnings("deprecation")
    private void hideBars() {
        pad.setSystemUiVisibility(View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
    }

    @Override
    public void onWindowFocusChanged(boolean f) {
        super.onWindowFocusChanged(f);
        if (f) hideBars();
    }

    @Override
    protected void onResume() {
        super.onResume();
        link.start();
        stadium.on = pad.soundOn;
        stadium.start();
    }

    @Override
    protected void onPause() {
        pad.releaseAll();
        link.stop();
        stadium.stop();
        super.onPause();
    }

    // titreşim: vuruş kısa, müdahale orta, gol uzun, yenilen gol çift, düdük üçlü
    @Override
    public void onVibe(int kind) {
        if (vib == null || !vib.hasVibrator() || !pad.vibeOn) return;
        long[] p;
        switch (kind) {
            case Proto.V_KICK: p = new long[]{0, 18}; break;
            case Proto.V_TACKLE: p = new long[]{0, 45}; break;
            case Proto.V_POST: p = new long[]{0, 70}; break;
            case Proto.V_SAVE: p = new long[]{0, 30}; break;
            case Proto.V_GOAL_US: p = new long[]{0, 120, 60, 120, 60, 300}; break;
            case Proto.V_GOAL_THEM: p = new long[]{0, 220, 120, 220}; break;
            case Proto.V_WHISTLE: p = new long[]{0, 40, 50, 40, 50, 90}; break;
            default: return;
        }
        if (Build.VERSION.SDK_INT >= 26) vib.vibrate(VibrationEffect.createWaveform(p, -1));
        else vib.vibrate(p, -1);
    }

    @Override
    public void onSound(int kind, int param, int us) {
        stadium.event(kind, param, us);
    }

    @Override
    public void onState() {
        stadium.hype = link.hype / 255f;
        stadium.attacking = link.atk;
        stadium.active = link.connected && (link.screen == Proto.S_MATCH || link.screen == Proto.S_PAUSE);
        stadium.on = pad.soundOn;
        pad.postInvalidate();
        if (namesOpen) runOnUiThread(() -> {
            if (namesOpen) names.tick();
        });
    }

    @Override
    public void onNames() {
        runOnUiThread(() -> {
            if (namesOpen) names.refresh();
        });
    }

    @Override
    public void openNames() {
        pad.releaseAll();
        namesOpen = true;
        setContentView(names);
        names.open();
    }

    @Override
    public void closeNames() {
        namesOpen = false;
        setContentView(pad);
        hideBars();
    }

    @Override
    @SuppressWarnings("deprecation")
    public void onBackPressed() {
        if (namesOpen) names.back();
        else super.onBackPressed();
    }
}
