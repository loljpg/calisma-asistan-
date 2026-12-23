package tr.daxen.muzik;

import android.annotation.SuppressLint;
import android.media.AudioAttributes;
import android.media.AudioFormat;
import android.media.AudioPlaybackCaptureConfiguration;
import android.media.AudioRecord;
import android.media.projection.MediaProjection;

/** Telefonda çalan müziğin sesini alır (Android'in ses paylaşımı). Paylaşımı kapatan uygulamadan sessizlik gelir. */
final class Capture extends Thread {
    interface Out {
        void captured(short[] pcm, int frames);

        void captureFailed(String why);
    }

    private final MediaProjection mp;
    private final Out out;
    private volatile boolean stop;

    Capture(MediaProjection mp, Out out) {
        super("yakala");
        this.mp = mp;
        this.out = out;
    }

    void end() {
        stop = true;
    }

    @SuppressLint("MissingPermission")
    @Override
    public void run() {
        android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_URGENT_AUDIO);
        AudioRecord r = null;
        try {
            AudioFormat f = new AudioFormat.Builder().setEncoding(AudioFormat.ENCODING_PCM_16BIT).setSampleRate(44100).setChannelMask(AudioFormat.CHANNEL_IN_STEREO).build();
            r = new AudioRecord.Builder()
                    .setAudioFormat(f)
                    .setBufferSizeInBytes(Math.max(44100 * 4 / 2, 4 * AudioRecord.getMinBufferSize(44100, AudioFormat.CHANNEL_IN_STEREO, AudioFormat.ENCODING_PCM_16BIT)))
                    .setAudioPlaybackCaptureConfig(new AudioPlaybackCaptureConfiguration.Builder(mp)
                            .addMatchingUsage(AudioAttributes.USAGE_MEDIA)
                            .addMatchingUsage(AudioAttributes.USAGE_UNKNOWN)
                            .build())
                    .build();
            r.startRecording();
            short[] b = new short[2 * 882];  // 20 ms
            while (!stop) {
                int n = r.read(b, 0, b.length, AudioRecord.READ_BLOCKING);
                if (n < 0) throw new IllegalStateException("okuma " + n);
                if (n > 1) out.captured(b, n / 2);
            }
        } catch (RuntimeException e) {
            if (!stop) out.captureFailed(e.getMessage() == null ? e.getClass().getSimpleName() : e.getMessage());
        } finally {
            if (r != null) {
                try {
                    r.stop();
                } catch (IllegalStateException ignored) {
                }
                r.release();
            }
        }
    }
}
