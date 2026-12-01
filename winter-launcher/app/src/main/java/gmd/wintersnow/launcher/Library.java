package gmd.wintersnow.launcher;

import android.content.*;
import android.content.pm.*;
import android.graphics.*;
import android.graphics.drawable.*;
import android.os.*;
import android.util.LruCache;
import android.widget.ImageView;

import org.json.*;

import java.text.Collator;
import java.util.*;
import java.util.concurrent.*;

/** LauncherActivities include the actual component and profile, even when packages share labels. */
final class Library {
    static final class App {
        final LauncherActivityInfo info;
        final String key, label;

        App(LauncherActivityInfo i, long serial) {
            info = i;
            key = serial + "|" + i.getComponentName().flattenToString();
            label = i.getLabel().toString();
        }

        String pkg() {
            return info.getComponentName().getPackageName();
        }
    }

    final Context ctx;
    final LauncherApps launcher;
    final UserManager users;
    final Handler main = new Handler(Looper.getMainLooper());
    final ExecutorService query = Executors.newSingleThreadExecutor();
    final ExecutorService images = Executors.newFixedThreadPool(2);
    final LruCache<String, Bitmap> icons =
            new LruCache<String, Bitmap>(8 * 1024 * 1024) {
                protected int sizeOf(String key, Bitmap bmp) {
                    return bmp.getAllocationByteCount();
                }
            };
    final LinkedHashMap<String, App> byKey = new LinkedHashMap<>();
    final HashMap<String, ArrayList<java.lang.ref.WeakReference<ImageView>>> waiting =
            new HashMap<>();
    private boolean closed, registered;
    private int generation, iconGeneration;
    private final Runnable changed;
    private final Runnable delayed = this::load;
    final LauncherApps.Callback packages =
            new LauncherApps.Callback() {
                public void onPackageAdded(String p, UserHandle u) {
                    schedule();
                }

                public void onPackageChanged(String p, UserHandle u) {
                    schedule();
                }

                public void onPackageRemoved(String p, UserHandle u) {
                    schedule();
                }

                public void onPackagesAvailable(String[] p, UserHandle u, boolean replacing) {
                    schedule();
                }

                public void onPackagesUnavailable(String[] p, UserHandle u, boolean replacing) {
                    schedule();
                }
            };

    Library(Context c, Runnable callback) {
        ctx = c.getApplicationContext();
        changed = callback;
        launcher = ctx.getSystemService(LauncherApps.class);
        users = ctx.getSystemService(UserManager.class);
    }

    void start() {
        try {
            launcher.registerCallback(packages, main);
            registered = true;
        } catch (RuntimeException ignored) {
        }
        load();
    }

    void schedule() {
        if (closed) return;
        iconGeneration++;
        icons.evictAll();
        waiting.clear();
        main.removeCallbacks(delayed);
        main.postDelayed(delayed, 120);
    }

    void load() {
        if (closed) return;
        final int revision = ++generation;
        query.execute(
                () -> {
                    ArrayList<App> found = new ArrayList<>();
                    for (UserHandle user : users.getUserProfiles()) {
                        try {
                            long id = users.getSerialNumberForUser(user);
                            for (LauncherActivityInfo entry :
                                    launcher.getActivityList(null, user)) {
                                if (!ctx.getPackageName()
                                        .equals(entry.getComponentName().getPackageName()))
                                    found.add(new App(entry, id));
                            }
                        } catch (SecurityException | IllegalStateException unavailable) {
                        }
                    }
                    Collator collator = Collator.getInstance();
                    collator.setStrength(Collator.PRIMARY);
                    found.sort(
                            (a, b) -> {
                                int cmp = collator.compare(a.label, b.label);
                                return cmp != 0 ? cmp : a.key.compareTo(b.key);
                            });
                    main.post(
                            () -> {
                                if (closed || revision != generation) return;
                                byKey.clear();
                                for (App a : found) byKey.put(a.key, a);
                                changed.run();
                            });
                });
    }

    void icon(App app, ImageView dst, int tint) {
        dst.setImageDrawable(null);
        int density = ctx.getResources().getDisplayMetrics().densityDpi;
        String id = iconGeneration + "/" + density + "/" + tint + "/" + app.key;
        dst.setTag(id);
        Bitmap cached = icons.get(id);
        if (cached != null) {
            dst.setImageBitmap(cached);
            return;
        }
        ArrayList<java.lang.ref.WeakReference<ImageView>> listeners = waiting.get(id);
        if (listeners != null) {
            listeners.add(new java.lang.ref.WeakReference<>(dst));
            return;
        }
        listeners = new ArrayList<>();
        listeners.add(new java.lang.ref.WeakReference<>(dst));
        waiting.put(id, listeners);
        final int epoch = iconGeneration;
        images.execute(
                () -> {
                    Bitmap result = null;
                    try {
                        Drawable d =
                                tint == 0
                                        ? app.info.getBadgedIcon(density)
                                        : themedIcon(app, density, tint);
                        int s = Math.max(48, Math.min(216, Math.round(52 * density / 160f)));
                        result = Bitmap.createBitmap(s, s, Bitmap.Config.ARGB_8888);
                        d.setBounds(0, 0, s, s);
                        d.draw(new Canvas(result));
                    } catch (RuntimeException ignored) {
                    }
                    final Bitmap bmp = result;
                    main.post(
                            () -> {
                                ArrayList<java.lang.ref.WeakReference<ImageView>> refs =
                                        waiting.remove(id);
                                if (closed || bmp == null || epoch != iconGeneration) return;
                                icons.put(id, bmp);
                                if (refs != null)
                                    for (java.lang.ref.WeakReference<ImageView> ref : refs) {
                                        ImageView v = ref.get();
                                        if (v != null && id.equals(v.getTag()))
                                            v.setImageBitmap(bmp);
                                    }
                            });
                });
    }

    private Drawable themedIcon(App app, int density, int tint) {
        Drawable raw = app.info.getIcon(density);
        if (raw == null) return app.info.getBadgedIcon(density);
        Drawable.ConstantState state = raw.getConstantState();
        raw = (state == null ? raw : state.newDrawable(ctx.getResources())).mutate();
        int dark = Color.rgb(Color.red(tint) / 6, Color.green(tint) / 6, Color.blue(tint) / 6);
        if (Build.VERSION.SDK_INT >= 33
                && raw instanceof AdaptiveIconDrawable
                && ((AdaptiveIconDrawable) raw).getMonochrome() != null) {
            Drawable glyph = ((AdaptiveIconDrawable) raw).getMonochrome().mutate();
            glyph.setTint(dark);
            raw = new AdaptiveIconDrawable(new ColorDrawable(tint), glyph);
        } else {
            // Map luminance into the selected palette while retaining transparency and detail.
            float[] matrix = new float[20];
            int[] shifts = {16, 8, 0};
            for (int i = 0; i < 3; i++) {
                int lo = (dark >> shifts[i]) & 255, hi = (tint >> shifts[i]) & 255;
                float range = (hi - lo) / 255f;
                matrix[i * 5] = .2126f * range;
                matrix[i * 5 + 1] = .7152f * range;
                matrix[i * 5 + 2] = .0722f * range;
                matrix[i * 5 + 4] = lo;
            }
            matrix[18] = 1;
            raw.setColorFilter(new ColorMatrixColorFilter(matrix));
        }
        // Apply the OS work/profile badge after colorization.
        return ctx.getPackageManager().getUserBadgedIcon(raw, app.info.getUser());
    }

    void close() {
        closed = true;
        main.removeCallbacks(delayed);
        if (registered) launcher.unregisterCallback(packages);
        waiting.clear();
        query.shutdownNow();
        images.shutdownNow();
        icons.evictAll();
    }
}
