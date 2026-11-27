package gmd.wintersnow.island;

import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Point;
import android.graphics.Rect;
import android.os.Build;
import android.view.WindowManager;

final class Config {
    static final String CAPSULE = "capsule", NOTCH = "notch", DROP = "drop";
    final SharedPreferences store;
    final String shape;
    final int width, height, x, y;
    final boolean always, enabled;

    Config(Context context) {
        store = context.getSharedPreferences("island", Context.MODE_PRIVATE);
        shape = store.getString("shape", CAPSULE);
        width = Math.max(1, store.getInt("width", 100));
        height = Math.max(1, store.getInt("height", 30));
        x = clamp(store.getInt("x", 50), 0, 100);
        y = clamp(store.getInt("y", 1), 0, 100);
        always = store.getBoolean("always", true);
        enabled = store.getBoolean("enabled", false);
    }

    static Point screenPixels(WindowManager windows) {
        if (Build.VERSION.SDK_INT >= 30) {
            Rect bounds = windows.getMaximumWindowMetrics().getBounds();
            return new Point(bounds.width(), bounds.height());
        }
        Point size = new Point();
        windows.getDefaultDisplay().getRealSize(size);
        return size;
    }

    static int clamp(int value, int min, int max) {
        return Math.max(min, Math.min(max, value));
    }

    static int place(int total, int extent, int percent) {
        return Math.round(Math.max(0, total - extent) * percent / 100f);
    }

    static int percentage(float position, float space, int previous) {
        return space <= 0 ? previous : clamp(Math.round(100 * position / space), 0, 100);
    }
}
