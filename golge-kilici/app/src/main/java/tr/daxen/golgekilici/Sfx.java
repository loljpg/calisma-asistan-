package tr.daxen.golgekilici;

import android.content.Context;
import android.media.AudioAttributes;
import android.media.MediaPlayer;
import android.media.SoundPool;
import android.os.Build;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.os.VibratorManager;

import java.util.HashMap;
import java.util.Map;

/** Sesler (SoundPool: düşük gecikme), ortam döngüsü ve titreşim. Hepsi her görevden çağrılabilir. */
final class Sfx {
    private final SoundPool pool;
    private final Map<String, Integer> ids = new HashMap<>();
    private final Context ctx;
    private MediaPlayer amb;
    private Vibrator vib;
    volatile boolean sound = true, vibrate = true;
    private int whooshK;

    Sfx(Context c) {
        ctx = c.getApplicationContext();
        AudioAttributes aa = new AudioAttributes.Builder()
                .setUsage(AudioAttributes.USAGE_GAME)
                .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                .build();
        pool = new SoundPool.Builder().setMaxStreams(10).setAudioAttributes(aa).build();
        load("whoosh1", R.raw.whoosh1);
        load("whoosh2", R.raw.whoosh2);
        load("whoosh3", R.raw.whoosh3);
        load("slash", R.raw.slash);
        load("bone", R.raw.bone);
        load("goblin", R.raw.goblin);
        load("orc", R.raw.orc);
        load("bat", R.raw.bat);
        load("knight_hit", R.raw.knight_hit);
        load("shield_break", R.raw.shield_break);
        load("miss", R.raw.miss);
        load("hurt", R.raw.hurt);
        load("block", R.raw.block);
        load("soul", R.raw.soul);
        load("combo", R.raw.combo);
        load("wave", R.raw.wave);
        load("boss", R.raw.boss);
        load("warn", R.raw.warn);
        load("boss_down", R.raw.boss_down);
        load("cards", R.raw.cards);
        load("pick", R.raw.pick);
        load("over", R.raw.over);
        load("tick", R.raw.tick);
        load("retry", R.raw.retry);
        load("flip", R.raw.flip);
        load("shield_up", R.raw.shield_up);
        if (Build.VERSION.SDK_INT >= 31) {
            VibratorManager vm = (VibratorManager) ctx.getSystemService(Context.VIBRATOR_MANAGER_SERVICE);
            if (vm != null) vib = vm.getDefaultVibrator();
        } else {
            vib = (Vibrator) ctx.getSystemService(Context.VIBRATOR_SERVICE);
        }
    }

    private void load(String name, int res) {
        ids.put(name, pool.load(ctx, res, 1));
    }

    void play(String name, float vol, float rate) {
        if (!sound) return;
        Integer id = ids.get(name);
        if (id != null) pool.play(id, vol, vol, 1, 0, Math.max(0.5f, Math.min(2f, rate)));
    }

    void play(String name) {
        play(name, 1f, 1f);
    }

    void whoosh(float speed) {
        float v = Math.min(1f, 0.45f + speed / 16f), r = Math.min(1.5f, 0.85f + speed / 30f);
        play("whoosh" + (1 + (whooshK++ % 3)), v, r);
    }

    void buzz(int ms, int amp) {
        if (!vibrate || vib == null || !vib.hasVibrator()) return;
        int a = vib.hasAmplitudeControl() ? Math.max(1, Math.min(255, amp)) : VibrationEffect.DEFAULT_AMPLITUDE;
        vib.vibrate(VibrationEffect.createOneShot(ms, a));
    }

    void buzzPattern(long[] t, int[] amp) {
        if (!vibrate || vib == null || !vib.hasVibrator()) return;
        if (vib.hasAmplitudeControl()) vib.vibrate(VibrationEffect.createWaveform(t, amp, -1));
        else vib.vibrate(VibrationEffect.createWaveform(t, -1));
    }

    void ambient(boolean on) {
        if (on && sound) {
            if (amb == null) {
                amb = MediaPlayer.create(ctx, R.raw.ambient);
                if (amb == null) return;
                amb.setLooping(true);
                amb.setVolume(0.55f, 0.55f);
            }
            if (!amb.isPlaying()) amb.start();
        } else if (amb != null && amb.isPlaying()) {
            amb.pause();
        }
    }

    void release() {
        if (amb != null) {
            amb.release();
            amb = null;
        }
        pool.release();
    }

    /** CYD olayı → ses ve titreşim */
    void event(int code, int val) {
        switch (code) {
            case Proto.E_CUT: play("slash"); buzz(20, 120); break;
            case Proto.E_KILL:
                play("slash", 0.7f, 1.1f);
                switch (val) {
                    case Proto.N_SKEL: play("bone"); break;
                    case Proto.N_GOBLIN: play("goblin"); break;
                    case Proto.N_ORC: play("orc"); break;
                    case Proto.N_BAT: play("bat"); break;
                    default: play("knight_hit"); break;
                }
                buzz(28, 200);
                break;
            case Proto.E_SHIELD_BREAK: play("shield_break"); buzz(45, 230); break;
            case Proto.E_MISS: play("miss", 0.8f, 1f); buzz(12, 60); break;
            case Proto.E_HURT: play("hurt"); buzzPattern(new long[] {0, 90, 60, 160}, new int[] {0, 255, 0, 200}); break;
            case Proto.E_BLOCK: play(val != 0 ? "soul" : "block"); buzz(70, 255); break;
            case Proto.E_COMBO: play("combo"); buzz(18, 140); break;
            case Proto.E_WAVE: play("wave"); break;
            case Proto.E_BOSS: play("boss"); buzzPattern(new long[] {0, 300}, new int[] {0, 120}); break;
            case Proto.E_BOSS_WARN: play("warn"); buzzPattern(new long[] {0, 40, 70, 40}, new int[] {0, 180, 0, 180}); break;
            case Proto.E_BOSS_STEP: play("knight_hit", 0.8f, 1.2f); buzz(30, 200); break;
            case Proto.E_BOSS_DOWN: play("boss_down"); buzzPattern(new long[] {0, 120, 80, 300}, new int[] {0, 255, 0, 180}); break;
            case Proto.E_CARDS: play("cards"); break;
            case Proto.E_PICK: play("pick"); buzz(20, 120); break;
            case Proto.E_OVER: play("over"); buzz(400, 160); break;
            case Proto.E_CAL_OK: play("tick"); buzz(25, 150); break;
            case Proto.E_CAL_RETRY: play("retry"); buzz(120, 120); break;
            case Proto.E_GOBLIN_FLIP: play("flip", 0.7f, 1f); break;
            case Proto.E_SHIELD_UP: play("shield_up"); buzz(15, 90); break;
            case Proto.E_WHIRL:  // girdap: iki savrulma sesi üst üste, yarasa kestiyse onların sesi de
                whoosh(1f);
                play("whoosh2", 0.8f, 0.8f);
                if (val > 0) play("bat", 0.9f, 1.15f);
                buzzPattern(new long[] {0, 40, 40, 60}, new int[] {0, 160, 0, 220});
                break;
            default: break;
        }
    }
}
