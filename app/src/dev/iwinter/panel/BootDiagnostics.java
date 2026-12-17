// SPDX-License-Identifier: GPL-3.0-or-later

package dev.iwinter.panel;

import android.app.Activity;
import android.app.ActivityManager;
import android.content.Context;
import android.content.SharedPreferences;
import android.os.Build;
import android.os.PowerManager;
import android.os.SystemClock;

final class BootDiagnostics {
    private Runnable refresh;
    private android.view.View anchor;

    void pause() {
        if (anchor != null) anchor.removeCallbacks(refresh);
    }

    void resume() {
        pause();
        if (refresh != null) refresh.run();
    }

    void show(Activity a) { show(a, null); }

    Dialogs.Modal show(Activity a, Runnable dismissed) {
        pause();
        Dialogs.Builder builder = Dialogs.builder(a).setTitle(R.string.diag_title)
                .setMessage("").setPositiveButton(android.R.string.ok, null);
        if (a instanceof MainActivity && Device.current(a) == Device.PHONE16)
            builder.setNegativeButton(R.string.logs_text, (d, which) -> LogShare.preview(a, null));
        SharedPreferences history = history(a);
        String previous = history.getString("previous", null);
        if (previous != null) builder.setNeutralButton(R.string.boot_previous, (d, which) ->
                Dialogs.builder(a).setTitle(R.string.boot_previous).setMessage(previous)
                        .setPositiveButton(android.R.string.ok, null)
                        .setNeutralButton(R.string.exit_clear, (dialog, button) -> {
                            synchronized (BootDiagnostics.class) {
                                if (previous.equals(history.getString("previous", null)))
                                    history.edit().remove("previous").apply();
                            }
                        }).show());
        Dialogs.Modal dialog = builder.show();
        android.view.View view = dialog.getWindow().getDecorView();
        Runnable tick = new Runnable() {
            public void run() {
                if (!dialog.isShowing() || a.isDestroyed() || a.isFinishing()) return;
                dialog.setMessage(summary(a, Kernel.stats));
                view.postDelayed(this, 1000);
            }
        };
        dialog.setOnDismissListener(d -> {
            view.removeCallbacks(tick);
            if (refresh == tick) {
                refresh = null;
                anchor = null;
            }
            if (dismissed != null) dismissed.run();
        });
        anchor = view;
        refresh = tick;
        tick.run();
        return dialog;
    }

    private static String seconds(long stamp, long base) {
        return stamp < 0 ? "—" : String.format("%.1f s", Math.max(0, stamp - base) / 1000.0);
    }

    private static SharedPreferences history(Context c) {
        return c.getSharedPreferences("boot-diagnostics", Context.MODE_PRIVATE);
    }

    // One snapshot, only on a confirmed restart. No logs, screenshots or application names.
    static synchronized void keepPrevious(Context c, String report) {
        String at = java.time.Instant.now().truncatedTo(java.time.temporal.ChronoUnit.SECONDS).toString();
        history(c).edit().putString("previous", at + "\n\n" + report).apply();
    }

    static String summary(Context a, BootStats b) {
        ActivityManager.MemoryInfo m = new ActivityManager.MemoryInfo();
        a.getSystemService(ActivityManager.class).getMemoryInfo(m);
        String heat = "—";
        if (Build.VERSION.SDK_INT >= 29) {
            int status = a.getSystemService(PowerManager.class).getCurrentThermalStatus();
            String[] levels = a.getResources().getStringArray(R.array.diag_heat);
            if (status >= 0 && status < levels.length) heat = levels[status];
        }
        String host = a.getString(R.string.diag_host, m.availMem >> 20, m.totalMem >> 20, heat);
        String boot = a.getString(R.string.diag_none);
        if (b != null) synchronized (b) {
            long now = SystemClock.elapsedRealtime();
            boot = a.getString(R.string.diag_boot,
                    b.ended() ? a.getString(R.string.diag_ended) : seconds(now, b.start),
                    seconds(b.launched, b.start), seconds(b.connected, b.start),
                    seconds(b.first, b.start), seconds(b.ready, b.start),
                    b.last < 0 ? "—" : seconds(now, b.last),
                    b.fps < 0 ? "—" : Long.toString(b.fps),
                    b.sampled < 0 ? "—" : seconds(now, b.sampled),
                    b.launched < 0 ? "—" : b.serviceGpu ? a.getString(R.string.diag_service_gpu)
                            : b.appsGpu ? a.getString(R.string.winter_gpu16_apps)
                            : b.redraw16 ? a.getString(R.string.winter_gpu16_redraw) : b.gpu ? "GPU" : "CPU",
                    b.displayHz > 0 ? Integer.toString(b.displayHz) : "—");
            BootStats.Waiting waiting = b.waiting(now);
            if (b.metalFailed())
                boot = a.getString(R.string.winter_boot16_metal_loop) + "\n\n" + boot;
            else if (waiting != null && waiting.fold())
                boot = a.getString(R.string.winter_boot16_standard_hint) + "\n\n" + boot;
            else if (waiting == BootStats.Waiting.MIXED_FIRST_ONLY)
                boot = a.getString(R.string.winter_boot16_mixed_hint) + "\n\n" + boot;
            else if (b.waitsForFrame() && !b.ended() && b.first < 0 && now - b.start >= 30_000)
                boot += "\n\n" + a.getString(b.gpu && !b.appsGpu && b.connected >= 0
                        ? R.string.winter_boot16_gpu_hint : R.string.winter_boot16_log_hint);
        }
        return boot + "\n\n" + host;
    }
}
