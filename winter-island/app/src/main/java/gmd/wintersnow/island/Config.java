package gmd.wintersnow.island;

import android.content.Context;
import android.content.SharedPreferences;

final class Config {
    static final String CAPSULE = "capsule", NOTCH = "notch", DROP = "drop";
    static final int MIN_WIDTH = 18, MAX_WIDTH = 340, MIN_HEIGHT = 10, MAX_HEIGHT = 160;
    final SharedPreferences store;
    final String shape;
    final int width, height, x, y;
    final boolean always, enabled;

    Config(Context context) {
        store = context.getSharedPreferences("island", Context.MODE_PRIVATE);
        shape = store.getString("shape", CAPSULE);
        width = clamp(store.getInt("width", 100), MIN_WIDTH, MAX_WIDTH);
        height = clamp(store.getInt("height", 30), MIN_HEIGHT, MAX_HEIGHT);
        x = clamp(store.getInt("x", 50), 0, 100);
        y = clamp(store.getInt("y", 1), 0, 100);
        always = store.getBoolean("always", true);
        enabled = store.getBoolean("enabled", false);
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
