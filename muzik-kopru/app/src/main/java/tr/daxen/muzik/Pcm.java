package tr.daxen.muzik;

import android.media.MediaCodec;
import android.media.MediaFormat;

import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;

/** Sıkıştırılmış ses → örnekler (telefonun kendi çözücüsü) → 44,1 kHz çerçeveler → kart. Tek iş parçacığında kullanılır. */
final class Pcm {
    interface Gate {
        /** Bir çerçeve; yer yoksa bekler. false: durduruldu */
        boolean frame(short[] pcm, long ms) throws InterruptedException;
    }

    private final MediaCodec codec;
    private final Gate gate;
    final Pace pace;
    private final MediaCodec.BufferInfo info = new MediaCodec.BufferInfo();
    private int ch;
    private short[] buf = new short[0];
    private boolean stopped;
    boolean ended;
    long posMs;

    Pcm(MediaFormat f, Pace pace, Gate gate) throws IOException {
        this.gate = gate;
        this.pace = pace;
        ch = f.getInteger(MediaFormat.KEY_CHANNEL_COUNT);
        pace.rate(f.getInteger(MediaFormat.KEY_SAMPLE_RATE));
        codec = MediaCodec.createDecoderByType(f.getString(MediaFormat.KEY_MIME));
        codec.configure(f, null, null, 0);
        codec.start();
    }

    interface Fill {
        /** Tampona yazar; dönen boy, <0: bitti */
        int fill(ByteBuffer b);

        long us();
    }

    /** Bir parça ver, çıkanı yolla. false: durduruldu */
    boolean feed(Fill in, boolean once) throws InterruptedException {
        while (!stopped && !ended) {
            int i = codec.dequeueInputBuffer(5000);
            if (i >= 0) {
                ByteBuffer b = codec.getInputBuffer(i);
                b.clear();
                int n = in.fill(b);
                codec.queueInputBuffer(i, 0, Math.max(0, n), n < 0 ? 0 : in.us(), n < 0 ? MediaCodec.BUFFER_FLAG_END_OF_STREAM : 0);
                drain(0);
                if (n < 0) while (!ended && !stopped) drain(10000);
                if (once) break;
            } else drain(5000);
        }
        return !stopped;
    }

    private void drain(long wait) throws InterruptedException {
        for (int o; (o = codec.dequeueOutputBuffer(info, wait)) != MediaCodec.INFO_TRY_AGAIN_LATER; wait = 0) {
            if (o == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED) {
                MediaFormat f = codec.getOutputFormat();
                ch = f.getInteger(MediaFormat.KEY_CHANNEL_COUNT);
                pace.rate(f.getInteger(MediaFormat.KEY_SAMPLE_RATE));
            }
            if (o < 0) continue;
            int n = info.size / 2;
            if (n > 0) {
                if (buf.length < n) buf = new short[n];
                ByteBuffer b = codec.getOutputBuffer(o);
                b.position(info.offset);
                b.order(ByteOrder.nativeOrder()).asShortBuffer().get(buf, 0, n);
            }
            boolean end = (info.flags & MediaCodec.BUFFER_FLAG_END_OF_STREAM) != 0;
            codec.releaseOutputBuffer(o, false);
            posMs = info.presentationTimeUs / 1000;
            if (n > 0) pace.feed(buf, 0, n / ch, ch, (pcm, at) -> {
                try {
                    if (!stopped && !gate.frame(pcm, posMs)) stopped = true;
                } catch (InterruptedException e) {
                    stopped = true;
                }
                return !stopped;
            });
            if (end) ended = true;
            if (stopped || ended) return;
        }
    }

    /** Yer değişti: çözücüdeki eski ses atılır */
    void flush() {
        codec.flush();
        ended = false;
    }

    void close() {
        try {
            codec.stop();
        } catch (IllegalStateException ignored) {
        }
        codec.release();
    }
}
