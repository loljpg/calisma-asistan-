package tr.daxen.golgekilici;

import android.content.Context;
import android.content.res.AssetFileDescriptor;
import android.media.AudioAttributes;
import android.media.MediaPlayer;
import android.media.SoundPool;
import android.net.Uri;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.os.VibratorManager;

import java.util.HashMap;
import java.util.HashSet;
import java.util.Map;
import java.util.Set;

/**
 * Sesler (SoundPool: düşük gecikme), müzik ve titreşim. Efektler ve titreşim her görevden çağrılabilir;
 * müzik (music, setTracks) yalnız arayüz görevinden.
 *
 * Müzik: fon (menü ve dalgalar) ve şövalye (giriş sinematiği ve şövalye dalgası). Oyuncu telefonundaki bir
 * dosyayı seçebilir (Müzik düğmesi); seçmezse fon yerleşik ortam sesidir, şövalye müziği yoksa fon sürer.
 * Geçişler yumuşaktır (yarım saniyelik çapraz geçiş). Dosyalar uygulamaya kopyalanmaz, telefonda kalır.
 */
final class Sfx {
    static final int M_OFF = 0, M_BG = 1, M_BOSS = 2;
    private final SoundPool pool;
    private final Map<String, Integer> ids = new HashMap<>();
    private final Set<Integer> ready = new HashSet<>();
    private final Context ctx;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private MediaPlayer cur;
    private String curKey;
    private float curVol;
    private Uri bgUri, bossUri;
    private int userChest = -1;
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
        pool.setOnLoadCompleteListener((sp, id, status) -> {
            if (status == 0) synchronized (ready) {
                ready.add(id);
            }
        });
        load("whoosh1", R.raw.whoosh1);
        load("whoosh2", R.raw.whoosh2);
        load("whoosh3", R.raw.whoosh3);
        load("slash", R.raw.slash);
        load("bone", R.raw.bone);
        load("goblin", R.raw.goblin);
        load("orc", R.raw.orc);
        load("bat", R.raw.bat);
        load("knight_hit", R.raw.knight_hit);
        load("stomp", R.raw.stomp);
        load("boss_hit", R.raw.boss_hit);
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
        load("chest", R.raw.chest);
        load("coin", R.raw.coin);
        load("fire_ring", R.raw.fire_ring);
        load("slam", R.raw.slam);
        load("parry", R.raw.parry);
        load("bow", R.raw.bow);
        load("buy", R.raw.buy);
        load("region", R.raw.region);
        load("ice", R.raw.ice);
        load("zap", R.raw.zap);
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

    /** Sandık açılışı: oyuncunun seçtiği ses yüklendiyse o, yoksa yerleşik */
    private volatile long chestAt;

    void chest() {
        chestAt = android.os.SystemClock.uptimeMillis();
        if (!sound) return;
        boolean ok;
        synchronized (ready) {
            ok = userChest > 0 && ready.contains(userChest);
        }
        if (ok) pool.play(userChest, 1f, 1f, 1, 0, 1f);
        else play("chest");
    }

    void setChest(Uri u) {
        if (userChest > 0) pool.unload(userChest);
        userChest = -1;
        if (u == null) return;
        try (AssetFileDescriptor afd = ctx.getContentResolver().openAssetFileDescriptor(u, "r")) {
            if (afd != null) userChest = pool.load(afd, 1);  // SoundPool tanıtıcıyı kopyalar; kapatmak güvenli
        } catch (Exception e) {
            userChest = -1;
        }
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

    // ---------------------------------------------------------------- müzik
    private int wantMode = M_OFF, fadeGen;
    private String failed;  // çalınamayan dosya (bir kez uyarılır)

    /** Seçilen dosyalar değişti: çalan parça yeniden kurulur */
    void setTracks(Uri bg, Uri boss) {
        bgUri = bg;
        bossUri = boss;
        int m = wantMode;
        stopNow();
        music(m);
    }

    /** İstenen müzik: M_OFF (sus, kaldığı yerde bekler), M_BG fon, M_BOSS şövalye (yoksa fon sürer) */
    void music(int mode) {
        wantMode = mode;
        if (!sound || mode == M_OFF) {
            if (cur != null && cur.isPlaying()) fade(cur, curVol, 0, false);
            return;
        }
        Uri u = mode == M_BOSS && bossUri != null ? bossUri : bgUri;
        String key = u != null ? u.toString() : "yerlesik";
        if (cur != null && key.equals(curKey)) {
            if (!cur.isPlaying()) {
                cur.start();
                fade(cur, 0, curVol, false);
            }
            return;
        }
        MediaPlayer np = u != null ? open(u) : null;
        float vol = 0.5f;
        if (np == null) {
            if (u != null && !key.equals(failed)) {
                failed = key;
                android.widget.Toast.makeText(ctx, "Müzik dosyası çalınamadı; yerleşik ses çalıyor", android.widget.Toast.LENGTH_LONG)
                        .show();
            }
            key = "yerlesik";
            if (cur != null && key.equals(curKey)) {
                if (!cur.isPlaying()) cur.start();
                return;
            }
            np = MediaPlayer.create(ctx, R.raw.ambient);
            vol = 0.55f;
            if (np == null) return;
        }
        np.setLooping(true);
        np.setVolume(0, 0);
        np.start();
        if (cur != null) fade(cur, cur.isPlaying() ? curVol : 0, 0, true);  // eski parça söner ve bırakılır
        cur = np;
        curKey = key;
        curVol = vol;
        fade(np, 0, vol, false);
    }

    private MediaPlayer open(Uri u) {
        try {
            MediaPlayer mp = new MediaPlayer();
            mp.setAudioAttributes(new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_GAME)
                    .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build());
            mp.setDataSource(ctx, u);
            mp.prepare();
            return mp;
        } catch (Exception e) {
            return null;
        }
    }

    /** Ses düzeyini 0,5 sn'de değiştirir; sonunda isteğe göre durdurur (0'a inince duraklatır) ya da bırakır */
    private void fade(MediaPlayer mp, float from, float to, boolean release) {
        final long t0 = android.os.SystemClock.uptimeMillis();
        final int gen = release ? 0 : ++fadeGen;
        ui.post(new Runnable() {
            @Override
            public void run() {
                float k = Math.min(1f, (android.os.SystemClock.uptimeMillis() - t0) / 500f);
                try {
                    if (!release && (mp != cur || gen != fadeGen)) return;  // bu arada başka geçiş başladı
                    float v = from + (to - from) * k;
                    mp.setVolume(v, v);
                    if (k < 1) {
                        ui.postDelayed(this, 40);
                        return;
                    }
                    if (release) mp.release();
                    else if (to == 0 && mp.isPlaying() && (wantMode == M_OFF || !sound)) mp.pause();
                } catch (IllegalStateException ignored) {
                }
            }
        });
    }

    private void stopNow() {
        if (cur != null) {
            try {
                cur.release();
            } catch (Exception ignored) {
            }
            cur = null;
            curKey = null;
        }
    }

    void release() {
        stopNow();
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
                    case Proto.N_GUARD: play("orc", 0.8f, 1.2f); play("shield_break", 0.5f, 1.3f); break;
                    case Proto.N_ARCHER: play("bone", 0.9f, 1.15f); break;
                    case Proto.N_BOLT: break;  // ok: savuşturma sesi ayrıca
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
            case Proto.E_BOSS:  // şövalye geliyor: boru ve uzun, giderek güçlenen gümbürtü
                play("boss");
                buzzPattern(new long[] {0, 220, 120, 260, 120, 420}, new int[] {0, 110, 0, 170, 0, 255});
                break;
            case Proto.E_STOMP:  // ağır adım (sinematikte ekran sarsılır): güçlü kısa vuruş
                play("stomp", val != 0 ? 1f : 0.6f, 1f);
                buzz(val != 0 ? 110 : 45, val != 0 ? 255 : 150);
                break;
            case Proto.E_BOSS_HIT:  // şövalyenin darbesi: kalkanla tok, yarayla uzun sarsıntı
                play("boss_hit", val != 0 ? 0.8f : 1f, val != 0 ? 1.15f : 0.9f);
                if (val != 0) buzzPattern(new long[] {0, 140, 50, 90}, new int[] {0, 255, 0, 180});
                else buzzPattern(new long[] {0, 260, 60, 200, 60, 140}, new int[] {0, 255, 0, 230, 0, 160});
                break;
            case Proto.E_INRANGE: buzz(8, 70); break;  // düşman kesme çizgisini geçti: hafif tık
            case Proto.E_BOSS_WARN: play("warn"); buzzPattern(new long[] {0, 40, 70, 40}, new int[] {0, 180, 0, 180}); break;
            case Proto.E_BOSS_STEP: play("knight_hit", 0.8f, 1.2f); buzz(30, 200); break;
            case Proto.E_BOSS_DOWN:  // şövalye düştü: uzun, sönen gümbürtü
                play("boss_down");
                buzzPattern(new long[] {0, 160, 60, 420, 80, 260, 80, 140}, new int[] {0, 255, 0, 230, 0, 160, 0, 90});
                break;
            case Proto.E_CARDS: play("cards"); break;
            case Proto.E_PICK:  // seçim CYD'de yapıldıysa sandık sesi burada; telefonda seçildiyse zaten çaldı
                if (android.os.SystemClock.uptimeMillis() - chestAt > 1500) {
                    chest();
                    buzz(20, 120);
                }
                break;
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
            case Proto.E_GOLD: play("coin", Math.min(1f, 0.55f + val / 40f), 1f); break;
            case Proto.E_SOULSTONE: play("soul", 0.8f, 1.35f); play("coin", 0.5f, 0.8f); buzz(20, 120); break;
            case Proto.E_RING:  // alev halkası
                play("fire_ring");
                buzzPattern(new long[] {0, 60, 30, 120, 30, 80}, new int[] {0, 160, 0, 230, 0, 140});
                break;
            case Proto.E_SLAM:  // yer sarsıntısı: güçlü, uzun gümbürtü
                play("slam");
                buzzPattern(new long[] {0, 180, 40, 120}, new int[] {0, 255, 0, 160});
                break;
            case Proto.E_PARRY: play("parry"); buzz(25, 200); break;
            case Proto.E_SHOOT: play("bow", 0.8f, 1f); break;
            case Proto.E_SHOP: play("buy", 0.7f, 0.8f); break;
            case Proto.E_BUY: play("buy"); play("coin", 0.6f, 1f); buzz(20, 150); break;
            case Proto.E_REGION: play("region"); buzzPattern(new long[] {0, 200, 100, 300}, new int[] {0, 90, 0, 140}); break;
            case Proto.E_ELITE: play("warn", 0.7f, 0.7f); buzz(40, 140); break;
            case Proto.E_ARMOR_HIT: play("shield_break", 0.8f, 1.15f); buzz(35, 200); break;
            case Proto.E_FREEZE: play("ice"); break;
            case Proto.E_CHAIN: play("zap"); buzz(30, 180); break;
            case Proto.E_SPELL_READY: play("tick", 0.6f, val == 0 ? 1.25f : 0.9f); buzz(10, 90); break;
            default: break;
        }
    }
}
