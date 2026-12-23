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
 *   AkisKopru uret dosya sn | kodla ham çıktı sözcük | yolla port ham
 */
class AkisKopru {
    public static void main(String[] a) throws Exception {
        if (a[0].equals("uret")) uret(a[1], Integer.parseInt(a[2]));
        else if (a[0].equals("kodla")) kodla(a[1], a[2], Integer.parseInt(a[3]));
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
