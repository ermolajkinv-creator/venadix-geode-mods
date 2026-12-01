package gmd.wintersnow.launcher;

import android.content.SharedPreferences;

import org.json.*;

import java.util.*;

final class Pins {
    final SharedPreferences prefs;
    final ArrayList<String> dock, home;
    static final int DOCK_LIMIT = 5, HOME_LIMIT = 12;

    Pins(SharedPreferences p) {
        prefs = p;
        dock = read("dock");
        home = read("home");
    }

    private ArrayList<String> read(String key) {
        ArrayList<String> values = new ArrayList<>();
        try {
            JSONArray a = new JSONArray(prefs.getString(key, "[]"));
            for (int i = 0; i < a.length(); i++) {
                String v = a.optString(i, "");
                if (!v.isEmpty() && !values.contains(v)) values.add(v);
            }
        } catch (JSONException ignored) {
        }
        return values;
    }

    void save() {
        prefs.edit()
                .putString("dock", new JSONArray(dock).toString())
                .putString("home", new JSONArray(home).toString())
                .apply();
    }

    void seed(Collection<Library.App> apps, android.os.UserHandle current) {
        if (prefs.getBoolean("seeded", false) || apps.isEmpty()) return;
        ArrayList<Library.App> local = new ArrayList<>();
        for (Library.App a : apps) if (current.equals(a.info.getUser())) local.add(a);
        if (local.isEmpty()) return;
        String[][] roles = {
            {"com.samsung.android.dialer", "com.google.android.dialer", "com.android.dialer"},
            {
                "com.google.android.apps.messaging",
                "com.samsung.android.messaging",
                "com.android.messaging"
            },
            {"com.android.chrome", "com.sec.android.app.sbrowser", "org.mozilla.firefox"},
            {
                "com.sec.android.app.camera",
                "com.google.android.GoogleCamera",
                "com.android.camera2",
                "com.android.camera"
            }
        };
        for (String[] role : roles) {
            boolean found = false;
            for (String pkg : role) {
                for (Library.App a : local)
                    if (a.pkg().equals(pkg)) {
                        dock.add(a.key);
                        found = true;
                        break;
                    }
                if (found) break;
            }
        }
        for (Library.App a : local) {
            if (dock.size() >= 4) break;
            if (!dock.contains(a.key)) dock.add(a.key);
        }
        String[] preferred = {
            "com.android.vending",
            "com.sec.android.gallery3d",
            "com.google.android.apps.photos",
            "com.google.android.youtube",
            "com.google.android.apps.maps",
            "com.android.settings"
        };
        for (String pkg : preferred) {
            if (home.size() >= 4) break;
            for (Library.App a : local)
                if (a.pkg().equals(pkg) && !dock.contains(a.key)) {
                    home.add(a.key);
                    break;
                }
        }
        for (Library.App a : local) {
            if (home.size() >= 4) break;
            if (!home.contains(a.key) && !dock.contains(a.key)) home.add(a.key);
        }
        prefs.edit()
                .putString("dock", new JSONArray(dock).toString())
                .putString("home", new JSONArray(home).toString())
                .putBoolean("seeded", true)
                .apply();
    }

    int visible(List<String> list, Map<String, Library.App> apps) {
        int n = 0;
        for (String id : list) if (apps.containsKey(id)) n++;
        return n;
    }

    boolean toggle(boolean inDock, String key, Map<String, Library.App> apps) {
        ArrayList<String> list = inDock ? dock : home;
        if (!list.remove(key)) {
            if (visible(list, apps) >= (inDock ? DOCK_LIMIT : HOME_LIMIT)) return false;
            list.add(key);
        }
        save();
        return true;
    }

    boolean place(
            ArrayList<String> source,
            boolean inDock,
            String key,
            String before,
            Map<String, Library.App> apps) {
        ArrayList<String> dest = inDock ? dock : home;
        if (!apps.containsKey(key)) return false;
        if (!dest.contains(key) && visible(dest, apps) >= (inDock ? DOCK_LIMIT : HOME_LIMIT))
            return false;
        if (source != null && source != dest) source.remove(key);
        if (!key.equals(before)) {
            dest.remove(key);
            int i = dest.indexOf(before);
            dest.add(i < 0 ? dest.size() : i, key);
        }
        save();
        return true;
    }

    boolean move(List<String> list, String key, int offset, Map<String, Library.App> apps) {
        int from = list.indexOf(key);
        if (from < 0) return false;
        int to = from + offset;
        while (to >= 0 && to < list.size() && !apps.containsKey(list.get(to))) to += offset;
        if (to < 0 || to >= list.size()) return false;
        Collections.swap(list, from, to);
        save();
        return true;
    }
}
