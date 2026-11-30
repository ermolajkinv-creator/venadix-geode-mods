package gmd.wintersnow.launcher;

import android.app.*;
import android.appwidget.*;
import android.content.*;
import android.os.*;
import android.util.SizeF;
import android.view.*;
import android.widget.*;

import org.json.*;

import java.util.*;

final class Widgets {
    static final int BIND = 81, CONFIGURE = 82;
    final HomeActivity a;
    final AppWidgetHost host;
    final AppWidgetManager manager;
    final ArrayList<Integer> ids = new ArrayList<>();
    final HashMap<Integer, AppWidgetHostView> views = new HashMap<>();
    private boolean listening;

    Widgets(HomeActivity a) {
        this.a = a;
        host = new AppWidgetHost(a, 971);
        manager = AppWidgetManager.getInstance(a);
        try {
            JSONArray data = new JSONArray(a.prefs.getString("widgets", "[]"));
            for (int i = 0; i < data.length(); i++) ids.add(data.getInt(i));
        } catch (JSONException ignored) {
        }
    }

    void start() {
        if (!listening)
            try {
                host.startListening();
                listening = true;
            } catch (RuntimeException ignored) {
            }
    }

    void stop() {
        if (listening)
            try {
                host.stopListening();
            } catch (RuntimeException ignored) {
            } finally {
                listening = false;
            }
    }

    List<AppWidgetProviderInfo> providers() {
        ArrayList<AppWidgetProviderInfo> result = new ArrayList<>();
        UserManager users = a.getSystemService(UserManager.class);
        for (UserHandle user : users.getUserProfiles())
            try {
                result.addAll(manager.getInstalledProvidersForProfile(user));
            } catch (RuntimeException ignored) {
            }
        result.removeIf(
                p -> (p.widgetCategory & AppWidgetProviderInfo.WIDGET_CATEGORY_HOME_SCREEN) == 0);
        result.sort((l, r) -> label(l).compareToIgnoreCase(label(r)));
        return result;
    }

    String label(AppWidgetProviderInfo p) {
        String n = p.loadLabel(a.getPackageManager());
        return n == null ? p.provider.getShortClassName() : n;
    }

    int pending() {
        return a.prefs.getInt("pendingWidget", -1);
    }

    void cancelPending() {
        int id = pending();
        if (id >= 0) discard(id);
    }

    void add(AppWidgetProviderInfo p) {
        if (pending() != -1) {
            a.message("Сначала заверши добавление виджета");
            return;
        }
        int id = host.allocateAppWidgetId();
        a.prefs.edit().putInt("pendingWidget", id).apply();
        try {
            if (manager.bindAppWidgetIdIfAllowed(id, p.getProfile(), p.provider, null))
                configure(id);
            else
                a.startActivityForResult(
                        new Intent(AppWidgetManager.ACTION_APPWIDGET_BIND)
                                .putExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, id)
                                .putExtra(AppWidgetManager.EXTRA_APPWIDGET_PROVIDER, p.provider)
                                .putExtra(
                                        AppWidgetManager.EXTRA_APPWIDGET_PROVIDER_PROFILE,
                                        p.getProfile()),
                        BIND);
        } catch (RuntimeException e) {
            discard(id);
            a.message("Android не разрешил добавить виджет");
        }
    }

    private void configure(int id) {
        AppWidgetProviderInfo p = manager.getAppWidgetInfo(id);
        if (p == null) {
            discard(id);
            return;
        }
        if (p.configure != null) {
            try {
                host.startAppWidgetConfigureActivityForResult(a, id, 0, CONFIGURE, null);
            } catch (RuntimeException e) {
                discard(id);
                a.message("Не удалось открыть настройки виджета");
            }
        } else finish(id);
    }

    void result(int request, int result, Intent data) {
        int id = pending();
        if (id < 0) return;
        if (result != Activity.RESULT_OK
                || (data != null
                        && data.getIntExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, id) != id)) {
            discard(id);
            return;
        }
        if (request == BIND) configure(id);
        else finish(id);
    }

    private void discard(int id) {
        host.deleteAppWidgetId(id);
        a.prefs.edit().remove("pendingWidget").apply();
    }

    private void finish(int id) {
        if (manager.getAppWidgetInfo(id) == null) {
            discard(id);
            return;
        }
        if (!ids.contains(id)) ids.add(id);
        a.prefs
                .edit()
                .remove("pendingWidget")
                .putString("widgets", new JSONArray(ids).toString())
                .apply();
        a.renderHome();
    }

    void remove(int id) {
        ids.remove(Integer.valueOf(id));
        views.remove(id);
        host.deleteAppWidgetId(id);
        a.prefs
                .edit()
                .putString("widgets", new JSONArray(ids).toString())
                .remove("height:" + id)
                .apply();
        a.renderHome();
    }

    int height(int id, AppWidgetProviderInfo p) {
        int fallback =
                p == null
                        ? 108
                        : Math.round(p.minHeight / a.getResources().getDisplayMetrics().density);
        return a.prefs.getInt("height:" + id, Math.min(300, Math.max(92, fallback)));
    }

    void height(int id, int change) {
        a.prefs
                .edit()
                .putInt(
                        "height:" + id,
                        Math.min(
                                400,
                                Math.max(72, height(id, manager.getAppWidgetInfo(id)) + change)))
                .apply();
        a.renderHome();
    }

    void mount(int id, LinearLayout parent) {
        AppWidgetProviderInfo p = manager.getAppWidgetInfo(id);
        if (p == null) return;
        AppWidgetHostView view = views.get(id);
        if (view == null) {
            try {
                view = host.createView(a, id, p);
            } catch (RuntimeException unavailable) {
                return;
            }
            views.put(id, view);
            view.addOnLayoutChangeListener(
                    (v, l, t, r, b, ol, ot, or, ob) -> {
                        if (r - l <= 0 || b - t <= 0 || (r - l == or - ol && b - t == ob - ot))
                            return;
                        float density = a.getResources().getDisplayMetrics().density;
                        int w = Math.max(1, Math.round((r - l) / density));
                        int h = Math.max(1, Math.round((b - t) / density));
                        AppWidgetHostView box = (AppWidgetHostView) v;
                        if (Build.VERSION.SDK_INT >= 31)
                            box.updateAppWidgetSize(
                                    null, Collections.singletonList(new SizeF(w, h)));
                        else box.updateAppWidgetSize(null, w, h, w, h);
                    });
        }
        if (view.getParent() instanceof ViewGroup) ((ViewGroup) view.getParent()).removeView(view);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, a.d(height(id, p)));
        lp.bottomMargin = a.d(8);
        parent.addView(view, lp);
    }
}
