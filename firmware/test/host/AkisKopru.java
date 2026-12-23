package tr.daxen.muzik;

import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.InetAddress;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.file.Files;
import java.nio.file.Paths;

/**
 * Telefon uygulamasının Android'siz parçaları bilgisayarda (run.sh akis).
 *   AkisKopru uret dosya sn | kodla ham çıktı sözcük | yolla port ham | hat port | parca
 */
class AkisKopru {
    public static void main(String[] a) throws Exception {
        if (a[0].equals("uret")) uret(a[1], Integer.parseInt(a[2]));
        else if (a[0].equals("kodla")) kodla(a[1], a[2], Integer.parseInt(a[3]));
        else if (a[0].equals("hat")) hat(Integer.parseInt(a[1]));
        else if (a[0].equals("parca")) parca();
        else yolla(Integer.parseInt(a[1]), a[2]);
    }

    /** Sınama müziği: akor, bas, zil benzeri gürültü; vuruşlu */
    static void uret(String to, int sec) throws Exception {
        int n = sec * 44100;
        ByteBuffer o = ByteBuffer.allocate(n * 4).order(ByteOrder.LITTLE_ENDIAN);
        java.util.Random r = new java.util.Random(7);
        double[] f = {220, 277.2, 329.6, 440, 554.4, 659.3};
        double hp = 0;
        for (int i = 0; i < n; i++) {
            double t = i / 44100.0, b = t * 2 % 1, l = 0, rr = 0;
            int bar = (int) (t / 2) % 4;
            double k = new double[]{1, 0.891, 0.749, 1.122}[bar];
            for (int j = 0; j < f.length; j++) {
                double s = Math.sin(2 * Math.PI * f[j] * k * t) * 1500 * Math.exp(-b * 1.5);
                l += s * (j % 2 == 0 ? 1 : 0.5);
                rr += s * (j % 2 == 0 ? 0.5 : 1);
            }
            double bass = Math.sin(2 * Math.PI * 55 * k * t) * 6000 * Math.exp(-b * 4);
            double w = r.nextGaussian() * 1500 * Math.exp(-((t * 4) % 1) * 25), h = w - hp;
            hp = w;
            o.putShort((short) Math.max(-32768, Math.min(32767, l + bass + h)));
            o.putShort((short) Math.max(-32768, Math.min(32767, rr + bass - h * 0.4)));
        }
        Files.write(Paths.get(to), o.array());
    }

    static short[] pcm(String p) throws Exception {
        byte[] b = Files.readAllBytes(Paths.get(p));
        short[] s = new short[b.length / 2];
        ByteBuffer.wrap(b).order(ByteOrder.LITTLE_ENDIAN).asShortBuffer().get(s);
        return s;
    }

    static void kodla(String from, String to, int max) throws Exception {
        short[] s = pcm(from), pad = new short[512];
        Encoder e = new Encoder();
        int fr = s.length / 512;
        ByteBuffer o = ByteBuffer.allocate((fr + 1) * 65 * 4).order(ByteOrder.LITTLE_ENDIAN);
        for (int i = 0; i <= fr; i++) {
            int n = i < fr ? e.frame(s, i * 512, max) : e.frame(pad, 0, max);
            o.putInt(n);
            for (int k = 0; k < n; k++) o.putInt(e.out[k]);
        }
        Files.write(Paths.get(to), java.util.Arrays.copyOf(o.array(), o.position()));
    }

    static int[] renkli() {  // sol yarı kırmızı, sağ yarı mavi kapak
        int[] px = new int[4096];
        for (int i = 0; i < 4096; i++) px[i] = i % 64 < 32 ? 0xFFC82828 : 0xFF2850C8;
        return px;
    }

    /** Telefonun bütün konuşma katmanı (Core) kartın gerçek koduna karşı: akis_ui.cpp kopru */
    static void hat(int port) throws Exception {
        DatagramSocket sock = new DatagramSocket();
        InetAddress to = InetAddress.getLoopbackAddress();
        final int[] mode = {0}, req = {0};  // 0 susuyor, 1..: çalan şarkı
        final int[] ms = new int[60];
        final String[] tx = new String[60];
        for (int i = 0; i < 60; i++) {
            ms[i] = 500 + i * 900;
            tx[i] = "Satır " + i + ": güneş doğar, çiçekler açar, şarkı söyler";
        }
        final java.util.ArrayDeque<int[]> jobs = new java.util.ArrayDeque<>();
        final Core core = new Core(new Core.Host() {
            public void send(byte[] b, int n, int who) {
                try {
                    sock.send(new DatagramPacket(b, n, to, port));
                } catch (Exception ignored) {
                }
            }

            public void saveKey(int key) {
            }

            public void command(int op, byte[] d) {
                System.out.println("telefon: komut " + op + " " + d.length + " bayt");
                jobs.add(new int[]{op, d.length > 0 ? d[0] & 255 : 0, d.length > 1 ? d[1] & 255 : 0});
                if (op == Wire.OP_FIND && !new String(d, 2, d.length - 2, java.nio.charset.StandardCharsets.UTF_8).equals("günaydın şarkısı")) mode[0] = -9;
            }

            public void linkChanged() {
            }
        }, 0, 3, "Deneme telefonu");
        sock.setSoTimeout(3);
        byte[] buf = new byte[2048];
        DatagramPacket p = new DatagramPacket(buf, buf.length);
        long t0 = System.nanoTime(), song0 = 0;
        long i = 0, n0 = 0;
        short[] pcm = new short[512];
        while (true) {
            long now = (System.nanoTime() - t0) / 1000000;
            if (now > 60000 || now > 8000 && !core.linked()) break;  // kart tarafı bitince bağ kopar
            if (core.ready() && mode[0] == 0) {
                mode[0] = 1;
                jobs.add(new int[]{Wire.OP_PICK, 0, 0});
            }
            while (!jobs.isEmpty()) {
                int[] j = jobs.poll();
                if (j[0] == Wire.OP_FIND) {
                    core.list(j[1], 0, new java.util.ArrayList<>());
                    java.util.List<Wire.Row> r = new java.util.ArrayList<>();
                    for (int k = 0; k < 5; k++) r.add(new Wire.Row(0, "Sonuç " + k, "Sanatçı " + k));
                    core.list(j[1], 1, r);
                } else if (j[0] == Wire.OP_PICK) {
                    int g = core.newGen();
                    core.sender.restart(g);
                    song0 = now;
                    i = n0 = 0;
                    core.meta(3, 0, "Şarkı " + g, "Sanatçı", "Deneme", "", 200000, 0, now);
                    core.lyrics(g, ms, tx);
                    core.cover(g, Names.cover(renkli()));
                } else if (j[0] == Wire.OP_PAUSE) {
                    mode[0] = 2;
                    core.sender.flush(true);
                } else if (j[0] == Wire.OP_PLAY) {
                    mode[0] = 1;
                    song0 = now;
                    i = 0;
                }
            }
            if (mode[0] == 1)
                for (; i * 256.0 / 44.1 < now - song0 + 200; i++) {
                    for (int k = 0; k < 256; k++) pcm[2 * k] = pcm[2 * k + 1] = (short) (9000 * Math.sin((i * 256 + k) * 2 * Math.PI * 440 / 44100));
                    core.sender.frame(pcm, 0, i * 2560 / 441);
                }
            core.tick(now);
            try {
                p.setLength(buf.length);
                sock.receive(p);
                core.rx(buf, p.getLength(), now);
            } catch (java.net.SocketTimeoutException ignored) {
            }
        }
        System.out.println("telefon: bağ " + core.state + ", " + core.sender.sent + " ses paketi, " + core.sender.resent + " yeniden");
        if (mode[0] != 1) System.exit(1);
    }

    static void ol(boolean ok, String ne) {
        if (ok) return;
        System.out.println("HATA AkisKopru: " + ne);
        System.exit(1);
    }

    /** Android'siz küçük parçalar: ad sadeleştirme, LRC, MP3 çerçeveleri, radyo adları, hız uydurma */
    static void parca() {
        ol(Names.clean("Kuzu Kuzu (Official Video)").equals("Kuzu Kuzu"), "clean 1");
        ol(Names.clean("Gülpembe [Lyric Video] feat. Biri").equals("Gülpembe"), "clean 2");
        ol(Names.clean("(Official Video)").equals("(Official Video)"), "clean 3");
        ol(Names.clean("Bohemian Rhapsody - 2011 Remaster").equals("Bohemian Rhapsody") && Names.clean("Aşk - Yalan").equals("Aşk - Yalan"), "clean 4");
        ol(java.util.Arrays.equals(Names.split("netd müzik", "Tarkan - Kuzu Kuzu (Official Video)"), new String[]{"Tarkan", "Kuzu Kuzu"}), "split 1");
        ol(java.util.Arrays.equals(Names.split("Barış Manço - Topic", "Gülpembe"), new String[]{"Barış Manço", "Gülpembe"}), "split 2");
        ol(Names.fold("IŞIK Çiçeği (2)").equals("isikcicegi2") && Names.fold("İstanbul").equals("istanbul"), "fold");
        Names.Lrc l = Names.lrc("[ti:Ad]\n[00:12.50]İki\r\n[00:01.2][01:00.005]Bir\nzamansız\n[00:20]\n");
        ol(l != null && l.ms.length == 4 && l.ms[0] == 1200 && l.ms[1] == 12500 && l.ms[2] == 20000 && l.ms[3] == 60005, "lrc zaman");
        ol(l.text[0].equals("Bir") && l.text[1].equals("İki") && l.text[2].isEmpty() && Names.lrc("düz söz\nsatır") == null, "lrc yazı");
        // MP3: 128 kbps 44,1 kHz (417/418 bayt), başta çöp, ortasında kesik; parça parça
        java.io.ByteArrayOutputStream o = new java.io.ByteArrayOutputStream();
        java.util.Random r = new java.util.Random(3);
        for (int i = 0; i < 700; i++) o.write(r.nextInt(255));
        for (int i = 0; i < 50; i++) {
            int pad = i % 3 == 0 ? 1 : 0, len = 417 + pad;
            byte[] f = new byte[len];
            for (int k = 4; k < len; k++) f[k] = (byte) (r.nextInt(255));
            f[0] = (byte) 0xFF;
            f[1] = (byte) 0xFB;
            f[2] = (byte) (0x90 | pad << 1);
            f[3] = 0x40;
            o.write(f, 0, i == 25 ? 100 : len);
        }
        byte[] all = o.toByteArray();
        final int[] cnt = {0, 0};
        Mp3Frames m = new Mp3Frames();
        for (int i = 0; i < all.length; i += 333)
            m.feed(all, i, Math.min(333, all.length - i), (b, off, len) -> {
                cnt[0]++;
                if (len != 417 && len != 418) cnt[1]++;
            });
        ol(cnt[0] >= 46 && cnt[0] <= 49 && cnt[1] == 0 && m.rate == 44100 && m.channels == 2 && m.kbps == 128, "mp3 " + cnt[0] + " " + cnt[1]);
        // Radyo: her 100 baytta bir ad
        final StringBuilder names = new StringBuilder();
        final int[] audio = {0};
        java.io.ByteArrayOutputStream q = new java.io.ByteArrayOutputStream();
        String[] ad = {"StreamTitle='Biri - D'accord';StreamUrl='';", "", "StreamTitle='Çiçek';"};
        for (String s : ad) {
            q.write(new byte[100], 0, 100);
            byte[] t = s.getBytes(java.nio.charset.StandardCharsets.UTF_8);
            q.write((t.length + 15) / 16);
            q.write(java.util.Arrays.copyOf(t, (t.length + 15) / 16 * 16), 0, (t.length + 15) / 16 * 16);
        }
        q.write(new byte[50], 0, 50);
        Icy icy = new Icy(100);
        byte[] qb = q.toByteArray();
        for (int i = 0; i < qb.length; i += 7)
            icy.feed(java.util.Arrays.copyOfRange(qb, i, Math.min(qb.length, i + 7)), Math.min(7, qb.length - i), new Icy.Out() {
                public void audio(byte[] b, int off, int n) {
                    audio[0] += n;
                }

                public void title(String s) {
                    names.append(s).append('|');
                }
            });
        ol(audio[0] == 350 && names.toString().equals("Biri - D'accord|Çiçek|"), "icy " + audio[0] + " " + names);
        // Hız: 48 kHz sinüs 44,1'e; sonra ‰1 kayan saat bekleyen sesi hedefte tutar
        Pace pace = new Pace();
        pace.rate(48000);
        short[] in = new short[960];
        final double[] err = {0, 0};
        final long[] k = {0};
        for (int b = 0; b < 200; b++) {
            for (int i = 0; i < 480; i++) in[2 * i] = in[2 * i + 1] = (short) (10000 * Math.sin((b * 480 + i) * 2 * Math.PI * 1000 / 48000));
            pace.feed(in, 0, 480, 2, (pcm, src) -> {
                for (int i = 0; i < 256; i++, k[0]++) {
                    double t = (k[0] * 48000 / 44100.0 - 2) / 48000, w = 10000 * Math.sin(2 * Math.PI * 1000 * t);
                    if (k[0] > 500) {
                        err[0] += (pcm[2 * i] - w) * (pcm[2 * i] - w);
                        err[1]++;
                    }
                }
                return true;
            });
        }
        double e = Math.sqrt(err[0] / err[1]);
        ol(e < 60 && Math.abs(k[0] - 200 * 480 * 44100L / 48000) < 300, "pace " + e + " " + k[0]);
        Pace d = new Pace();
        d.rate(44100);
        final double[] wait = {800};
        short[] z = new short[882];
        for (int b = 0; b < 360000; b++) {  // bir saat, 10 ms'lik parçalar; kart ‰1 hızlı tüketir
            d.trim(wait[0], 800);
            d.feed(z, 0, 441, 2, (pcm, src) -> {
                wait[0] += 256 / 44.1;
                return true;
            });
            wait[0] -= 10.01;
            ol(wait[0] > 200 && wait[0] < 1400, "kayma " + wait[0]);
        }
        System.out.println("telefonun küçük parçaları: tamam");
    }

    static void yolla(int port, String from) throws Exception {
        short[] s = pcm(from), pad = new short[512];
        DatagramSocket sock = new DatagramSocket();
        InetAddress to = InetAddress.getLoopbackAddress();
        Sender snd = new Sender((b, n) -> {
            try {
                sock.send(new DatagramPacket(b, n, to, port));
            } catch (Exception ignored) {
            }
        });
        snd.setKey(0x1234ABCD);
        snd.restart(1);
        sock.setSoTimeout(3);
        byte[] buf = new byte[2048];
        DatagramPacket p = new DatagramPacket(buf, buf.length);
        long t0 = System.nanoTime(), quiet = 0;
        int fr = s.length / 512, i = 0;
        while (true) {
            long now = (System.nanoTime() - t0) / 1000000;
            // Yakalama gerçek zamanlıdır: ses oluştukça gelir (baştaki 300 ms hemen hazır)
            for (; i < fr && i * 256.0 / 44.1 < now + 300; i++) snd.frame(s, i * 512, i * 2560L / 441);
            if (i == fr) {
                i++;
                snd.frame(pad, 0, 0);
                snd.flush(true);
            }
            snd.pump(now);
            try {
                p.setLength(buf.length);
                sock.receive(p);
                Wire.Status st = Wire.type(buf, p.getLength()) == 'f' ? Wire.Status.parse(buf, p.getLength()) : null;
                if (st != null) {
                    snd.status(st, now);
                    quiet = now;
                }
            } catch (java.net.SocketTimeoutException ignored) {
            }
            if (i > fr && now - quiet > 1200 && now > 3000 || now > 120000) break;
        }
        System.out.println("telefon: " + snd.sent + " paket, " + snd.resent + " yeniden, " + snd.kbps() + " kbps ile bitti, kesinti " + snd.under);
    }
}
