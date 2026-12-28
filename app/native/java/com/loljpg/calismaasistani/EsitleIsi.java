package com.loljpg.calismaasistani;

import android.app.job.JobParameters;
import android.app.job.JobService;

/** Uygulama kapalıyken: sistem uygun gördükçe, en sık 15 dakikada bir. */
public class EsitleIsi extends JobService {
    @Override
    public boolean onStartJob(JobParameters p) {
        new Thread(() -> {
            Esitle.calis(getApplicationContext());
            jobFinished(p, false);
        }, "daxen-takvim").start();
        return true;
    }

    @Override
    public boolean onStopJob(JobParameters p) {
        return false;  // yarım kalan tur bir sonrakinde tamamlanır
    }
}
