#!/usr/bin/env python3
"""Gölge Kılıcı sesleri: hepsi burada üretilir (kayıt ya da dış dosya yok).
Çıktı: app/src/main/res/raw/*.wav (22 050 Hz, 16 bit, tek kanal).
   python3 tools/sesler.py
Yalnız numpy ve scipy.signal kullanır; aynı tohumla her seferinde aynı dosyalar çıkar."""
import os
import wave

import numpy as np
from scipy import signal

SR = 22050
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "app", "src", "main", "res", "raw")
rng = np.random.default_rng(7)


def t_(d):
    return np.arange(int(SR * d)) / SR


def env(n, a=0.005, d=0.1, curve=4.0):
    """Hızlı yükselen, üstel sönen zarf (saniye)."""
    t = np.arange(n) / SR
    e = np.minimum(1.0, t / max(a, 1e-4)) * np.exp(-np.maximum(0, t - a) * curve / max(d, 1e-4))
    return e


def noise(d):
    return rng.uniform(-1, 1, int(SR * d))


def bp(x, lo, hi, order=2):
    b, a = signal.butter(order, [lo / (SR / 2), hi / (SR / 2)], "band")
    return signal.lfilter(b, a, x)


def lp(x, f, order=2):
    b, a = signal.butter(order, f / (SR / 2), "low")
    return signal.lfilter(b, a, x)


def hp(x, f, order=2):
    b, a = signal.butter(order, f / (SR / 2), "high")
    return signal.lfilter(b, a, x)


def sweep_noise(d, f0, f1, q=3.0):
    """Frekansı kayan bant geçiren gürültü (savurma sesi)."""
    n = int(SR * d)
    x = noise(d)
    out = np.zeros(n)
    hop = 256
    zi = None
    for i in range(0, n, hop):
        f = f0 + (f1 - f0) * (i / n)
        lo, hi = f / (1 + 1 / q), f * (1 + 1 / q)
        b, a = signal.butter(2, [max(30, lo) / (SR / 2), min(hi, SR / 2 - 100) / (SR / 2)], "band")
        if zi is None:
            zi = signal.lfilter_zi(b, a) * 0
        y, zi = signal.lfilter(b, a, x[i:i + hop], zi=zi)
        out[i:i + hop] = y
    return out


def tone(f, d, shape="sin"):
    t = t_(d)
    ph = 2 * np.pi * np.cumsum(np.broadcast_to(f, t.shape) if np.ndim(f) else np.full(t.shape, f)) / SR
    if shape == "sin":
        return np.sin(ph)
    if shape == "saw":
        return 2 * ((ph / (2 * np.pi)) % 1) - 1
    if shape == "sq":
        return np.sign(np.sin(ph))
    return np.sin(ph)


def metal(f0, d, partials=(1, 2.76, 5.4, 8.93), decay=6.0):
    """Çan/metal: uyumsuz kısmi sesler."""
    t = t_(d)
    x = np.zeros_like(t)
    for i, p in enumerate(partials):
        x += np.sin(2 * np.pi * f0 * p * t + rng.uniform(0, 6)) * np.exp(-t * decay * (1 + i * 0.6)) / (1 + i)
    return x


def fm(fc, fmod, idx, d):
    t = t_(d)
    return np.sin(2 * np.pi * fc * t + idx * np.sin(2 * np.pi * fmod * t))


def fit(x, n):
    if len(x) >= n:
        return x[:n]
    return np.concatenate([x, np.zeros(n - len(x))])


def mix(*xs):
    n = max(len(x) for x in xs)
    return sum(fit(x, n) for x in xs)


def save(name, x, peak=0.9):
    x = np.asarray(x, dtype=np.float64)
    x = x - np.mean(x)
    m = np.max(np.abs(x)) or 1
    x = x / m * peak
    fade = min(len(x), int(SR * 0.004))
    x[-fade:] *= np.linspace(1, 0, fade)
    pcm = (np.clip(x, -1, 1) * 32767).astype("<i2")
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm.tobytes())
    return len(pcm) * 2


def build():
    os.makedirs(OUT, exist_ok=True)
    total = 0
    # Savurma: üç çeşit (telefon kendi algısıyla anında çalar)
    for i, (d, f0, f1) in enumerate(((0.26, 500, 2600), (0.22, 700, 3200), (0.30, 380, 2000))):
        n = int(SR * d)
        x = sweep_noise(d, f0, f1, q=2.2) * np.sin(np.linspace(0, np.pi, n)) ** 1.5
        total += save("whoosh%d" % (i + 1), x, 0.8)
    # Kesme (deneme ekranı ve genel vuruş): keskin metal sıyırma
    d = 0.22
    x = mix(hp(noise(d), 2500) * env(int(SR * d), 0.002, 0.05), metal(1800, d, decay=18) * 0.5)
    total += save("slash", x)
    # İskelet: kemik çatırtısı (kısa tık dizisi + kuru tok)
    d = 0.45
    x = np.zeros(int(SR * d))
    for k in range(9):
        at = int(SR * (0.02 + k * 0.035 + rng.uniform(0, 0.02)))
        c = bp(noise(0.03), 900, 3800) * env(int(SR * 0.03), 0.001, 0.008)
        x[at:at + len(c)] += c * (1 - k / 11)
    x += lp(noise(d), 300) * env(len(x), 0.002, 0.06) * 0.7
    total += save("bone", x)
    # Goblin: tiz cıyaklama (FM, perde düşer)
    d = 0.35
    f = np.linspace(950, 520, int(SR * d))
    x = np.sin(2 * np.pi * np.cumsum(f) / SR + 3 * np.sin(2 * np.pi * 37 * t_(d))) * env(len(f), 0.01, 0.15)
    x = mix(x, bp(noise(d), 1500, 4000) * env(len(f), 0.002, 0.03) * 0.5)
    total += save("goblin", x)
    # Ork: kalın hırıltı
    d = 0.6
    f = np.linspace(110, 70, int(SR * d))
    x = signal.sawtooth(2 * np.pi * np.cumsum(f) / SR) * env(len(f), 0.03, 0.3)
    x = lp(x * (1 + 0.6 * bp(noise(d), 20, 60)), 900) + lp(noise(d), 400) * env(len(f), 0.01, 0.2) * 0.6
    total += save("orc", x)
    # Yarasa: kısa ciyak
    d = 0.16
    f = np.linspace(3200, 2100, int(SR * d))
    x = np.sin(2 * np.pi * np.cumsum(f) / SR) * env(len(f), 0.003, 0.05) * (0.6 + 0.4 * np.sin(2 * np.pi * 60 * t_(d)))
    total += save("bat", x, 0.7)
    # Şövalye zırhına vuruş: ağır metal
    d = 0.7
    x = mix(metal(310, d, decay=5), metal(470, d, decay=7) * 0.6, lp(noise(0.05), 2000) * 0.8)
    total += save("knight_hit", x)
    # Kalkan kırıldı: tahta çatırtısı + metal tıngırtı
    d = 0.6
    wood = bp(noise(d), 200, 1800) * env(int(SR * d), 0.001, 0.12)
    x = mix(wood, metal(900, d, decay=9) * 0.35)
    total += save("shield_break", x)
    # Iska: boğuk havalı
    d = 0.25
    x = lp(sweep_noise(d, 600, 250, q=1.5), 900) * np.sin(np.linspace(0, np.pi, int(SR * d)))
    total += save("miss", x, 0.5)
    # Hasar: tok darbe + alçak ton
    d = 0.6
    x = mix(lp(noise(0.12), 250) * env(int(SR * 0.12), 0.001, 0.05), tone(np.linspace(140, 60, int(SR * d)), d) * env(int(SR * d), 0.005, 0.25) * 0.9)
    total += save("hurt", x)
    # Engel: kılıç kalkana: parlak çınlama
    d = 0.9
    x = mix(metal(1250, d, decay=4.5), metal(1870, d, decay=6) * 0.5, hp(noise(0.03), 3000) * 0.6)
    total += save("block", x)
    # Ruh kalkanı: büyülü çan
    d = 1.0
    x = mix(*(fm(f, f * 1.5, 1.2, d) * np.exp(-t_(d) * 3) for f in (660, 990, 1320)))
    total += save("soul", x, 0.7)
    # Kombo: yükselen üç nota
    x = np.concatenate([fm(f, f * 2, 0.8, 0.09) * env(int(SR * 0.09), 0.002, 0.08) for f in (660, 880, 1175)])
    total += save("combo", x, 0.7)
    # Dalga: savaş davulu ve boru
    d = 1.4
    drum = np.zeros(int(SR * d))
    for at in (0.0, 0.32, 0.64):
        k = int(SR * at)
        dd = tone(np.linspace(90, 45, int(SR * 0.35)), 0.35) * env(int(SR * 0.35), 0.002, 0.12)
        drum[k:k + len(dd)] += dd
    horn = signal.sawtooth(2 * np.pi * 147 * t_(d)) * np.minimum(1, t_(d) / 0.25) * np.exp(-t_(d) * 1.4)
    total += save("wave", mix(drum, lp(horn, 700) * 0.5))
    # Şövalye geliyor: derin boru + gürleme
    d = 2.0
    horn = sum(signal.sawtooth(2 * np.pi * f * t_(d)) for f in (73, 110, 146.8)) / 3
    horn = lp(horn, 600) * np.minimum(1, t_(d) / 0.4) * np.exp(-np.maximum(0, t_(d) - 1.2) * 3)
    total += save("boss", mix(horn, lp(noise(d), 90) * 0.8))
    # Kılıç kalkıyor: yükselen metal sürtünme (uyarı)
    d = 0.5
    x = sweep_noise(d, 1500, 5000, q=6) * np.linspace(0.2, 1, int(SR * d)) + metal(2200, d, decay=3) * 0.3
    total += save("warn", x, 0.8)
    # Şövalye yıkıldı: çöküş
    d = 1.6
    x = mix(metal(220, d, decay=2.5), metal(330, d, decay=3), lp(noise(d), 500) * env(int(SR * d), 0.01, 0.6))
    total += save("boss_down", x)
    # Kartlar geldi: ışıltı
    d = 0.9
    x = np.zeros(int(SR * d))
    for k, f in enumerate((1319, 1568, 1976, 2637, 2093)):
        at = int(SR * k * 0.07)
        s = fm(f, f * 3, 0.5, 0.5) * np.exp(-t_(0.5) * 7)
        x[at:at + len(s)] += s[:len(x) - at]
    total += save("cards", x, 0.6)
    # Kart seçildi
    d = 0.25
    total += save("pick", mix(fm(988, 1976, 1, d) * np.exp(-t_(d) * 12), hp(noise(0.02), 2000) * 0.3), 0.7)
    # Oyun bitti: inen karanlık akor
    d = 2.2
    x = sum(signal.sawtooth(2 * np.pi * f * t_(d)) * np.exp(-t_(d) * 1.2) for f in (110, 130.8, 155.6))
    x = lp(x, np.linspace(1200, 300, 2)[0]) * np.minimum(1, t_(d) / 0.05)
    total += save("over", mix(x, tone(np.linspace(220, 110, int(SR * d)), d) * np.exp(-t_(d) * 1.5) * 0.5), 0.8)
    # Kalibrasyon: onay tıkı ve yeniden dene vızıltısı
    total += save("tick", fm(1760, 880, 0.7, 0.12) * np.exp(-t_(0.12) * 30), 0.6)
    total += save("retry", signal.square(2 * np.pi * 180 * t_(0.25)) * env(int(SR * 0.25), 0.005, 0.15) * 0.5, 0.5)
    # Goblinin oku değişti: kıkırtı
    d = 0.3
    x = np.zeros(int(SR * d))
    for k in range(3):
        at = int(SR * k * 0.08)
        s = np.sin(2 * np.pi * np.cumsum(np.linspace(1100, 800, int(SR * 0.06))) / SR) * env(int(SR * 0.06), 0.003, 0.03)
        x[at:at + len(s)] += s
    total += save("flip", x, 0.55)
    # Kalkan kalktı: kısa metal sürtünme
    total += save("shield_up", mix(bp(noise(0.15), 2000, 6000) * env(int(SR * 0.15), 0.01, 0.06), metal(1600, 0.15, decay=20) * 0.3), 0.5)
    # Ortam: rüzgâr uğultusu, uzak damla ve alçak dron (döngü, 8 sn; uçları birleşir)
    d = 8.0
    n = int(SR * d)
    wind = lp(noise(d), 380) * (0.6 + 0.4 * np.sin(2 * np.pi * t_(d) / d * 2))
    drone = (np.sin(2 * np.pi * 55 * t_(d)) + 0.5 * np.sin(2 * np.pi * 82.4 * t_(d))) * 0.25
    drops = np.zeros(n)
    for at in (1.3, 3.9, 6.2):
        k = int(SR * at)
        s = fm(1400 + rng.uniform(-200, 200), 700, 2, 0.25) * np.exp(-t_(0.25) * 25) * 0.25
        drops[k:k + len(s)] += s
    amb = wind + drone + drops
    cf = int(SR * 0.5)  # döngü yumuşak bağlansın: başı sona karışır
    amb[:cf] = amb[:cf] * np.linspace(0, 1, cf) + amb[-cf:] * np.linspace(1, 0, cf)
    amb = amb[:-cf]
    total += save("ambient", amb, 0.35)
    # Şövalyenin ağır adımı: tok yer sarsıntısı + zırh şıngırtısı (giriş sinematiğinde ekranla birlikte; sona eklendi: önceki seslerin rastgele dizisi değişmesin)
    d = 0.5
    n = int(SR * d)
    x = mix(lp(noise(d), 120) * env(n, 0.002, 0.18) * 1.2, tone(np.linspace(70, 38, n), d) * env(n, 0.003, 0.2),
            metal(640, d, decay=14) * 0.18)
    total += save("stomp", x)
    # Şövalyenin darbesi indi: ağır metal çarpması + gümbürtü
    d = 0.9
    n = int(SR * d)
    x = mix(metal(310, d, decay=5) * 0.7, metal(520, d, decay=7) * 0.5, lp(noise(d), 260) * env(n, 0.001, 0.25),
            tone(np.linspace(90, 40, n), d) * env(n, 0.002, 0.35))
    total += save("boss_hit", x)
    # Sandık açıldı (güçlendirme seçimi): kilit tıkı, menteşe gıcırtısı, yükselen parıltı
    d = 1.4
    n = int(SR * d)
    x = np.zeros(n)
    click = mix(hp(noise(0.03), 2500) * env(int(SR * 0.03), 0.001, 0.01), metal(2400, 0.03, decay=40) * 0.4)
    x[:len(click)] += click
    cd = 0.38
    cn = int(SR * cd)
    f = np.linspace(330, 560, cn) + 35 * np.sin(2 * np.pi * 11 * t_(cd))
    creak = bp(tone(f, cd, "saw"), 500, 2800) * np.minimum(1, t_(cd) / 0.03) * np.exp(-t_(cd) * 4) * 0.45
    at = int(SR * 0.06)
    x[at:at + cn] += creak
    for k, fr in enumerate((1047, 1319, 1568, 2093, 2637)):
        at = int(SR * (0.34 + k * 0.065))
        s = fm(fr, fr * 2, 0.6, 0.7) * np.exp(-t_(0.7) * 6) * 0.42
        x[at:at + len(s)] += s[:n - at]
    total += save("chest", x, 0.75)
    # 4. tur sesleri (sona eklendi: önceki seslerin rastgele dizisi değişmesin)
    # Altın: iki parlak sikke şıngırtısı
    d = 0.35
    x = np.zeros(int(SR * d))
    for k, f0 in enumerate((2637, 3520)):
        at = int(SR * k * 0.07)
        s = metal(f0, 0.25, partials=(1, 2.4, 3.9), decay=16) * 0.8
        x[at:at + len(s)] += s[:len(x) - at]
    total += save("coin", x, 0.55)
    # Alev halkası: yükselen kükreme ve çıtırtı
    d = 0.9
    n = int(SR * d)
    roar = sweep_noise(d, 180, 900, q=1.2) * np.sin(np.linspace(0, np.pi, n)) ** 0.7
    crack = np.zeros(n)
    for k in range(14):
        at = int(SR * rng.uniform(0.05, 0.75))
        c = hp(noise(0.012), 2500) * env(int(SR * 0.012), 0.001, 0.004)
        crack[at:at + len(c)] += c * 0.6
    total += save("fire_ring", mix(roar, lp(noise(d), 140) * env(n, 0.05, 0.4) * 0.8, crack), 0.85)
    # Yer sarsıntısı: derin gümbürtü ve taş çatırtısı
    d = 0.8
    n = int(SR * d)
    x = mix(tone(np.linspace(55, 28, n), d) * env(n, 0.003, 0.35) * 1.3, lp(noise(d), 180) * env(n, 0.002, 0.3),
            bp(noise(0.25), 400, 2200) * env(int(SR * 0.25), 0.01, 0.1) * 0.4)
    total += save("slam", x)
    # Savuşturma: ok kılıca çarpıp seker (kısa yüksek çınlama)
    d = 0.45
    x = mix(metal(2100, d, decay=9), metal(3150, d, decay=12) * 0.5, hp(noise(0.015), 4000) * 0.7)
    total += save("parry", x, 0.75)
    # Yay: kiriş tıngırtısı ve ıslık
    d = 0.4
    n = int(SR * d)
    twang = tone(np.linspace(180, 150, n), d, "saw") * env(n, 0.001, 0.08)
    hiss = sweep_noise(d, 2400, 1200, q=4) * np.sin(np.linspace(0, np.pi, n)) * 0.5
    total += save("bow", mix(lp(twang, 1500), hiss), 0.6)
    # Satın alma: örs çınlaması ve sikke
    d = 0.8
    x = mix(metal(880, d, decay=4), metal(1320, d, decay=6) * 0.4, hp(noise(0.02), 3000) * 0.5)
    total += save("buy", x, 0.75)
    # Yeni bölge: uzak boru ve yükselen dron
    d = 2.2
    td = t_(d)
    horn = sum(signal.sawtooth(2 * np.pi * f * td) for f in (98, 146.8, 196)) / 3
    horn = lp(horn, 900) * np.minimum(1, td / 0.6) * np.exp(-np.maximum(0, td - 1.4) * 3)
    total += save("region", mix(horn, lp(noise(d), 200) * np.minimum(1, td / 1.0) * 0.4), 0.7)
    # Buz: kristal çatlaması
    d = 0.7
    x = np.zeros(int(SR * d))
    for k, f0 in enumerate((2960, 3950, 2350, 4700)):
        at = int(SR * k * 0.045)
        s = fm(f0, f0 * 1.41, 0.8, 0.45) * np.exp(-t_(0.45) * 9) * 0.5
        x[at:at + len(s)] += s[:len(x) - at]
    x += hp(noise(d), 3500) * env(len(x), 0.001, 0.05) * 0.5
    total += save("ice", x, 0.6)
    # Şimşek: elektrik vızıltısı ve çatırtı
    d = 0.45
    n = int(SR * d)
    buzzw = signal.square(2 * np.pi * 120 * t_(d)) * 0.3
    x = mix(hp(noise(d), 1800) * env(n, 0.001, 0.12), bp(buzzw, 100, 3000) * env(n, 0.002, 0.2))
    total += save("zap", x, 0.7)
    print("sesler: %.0f KB" % (total / 1024))


if __name__ == "__main__":
    build()
