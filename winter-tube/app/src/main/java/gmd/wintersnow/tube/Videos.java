package gmd.wintersnow.tube;

import android.content.SharedPreferences;
import android.net.Uri;

import org.json.*;

import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.regex.*;

final class Videos {
    static final String HOME = "https://m.youtube.com/";
    private static final Pattern ID = Pattern.compile("[A-Za-z0-9_-]{11}");
    private static final Pattern LINK =
            Pattern.compile("https?://[^\\s<>]+", Pattern.CASE_INSENSITIVE);
    private static final Pattern CLOCK =
            Pattern.compile("(?:(\\d{1,4})h)?(?:(\\d{1,5})m)?(?:(\\d{1,8})s?)?");

    static boolean safeHttps(Uri u) {
        return u != null
                && "https".equalsIgnoreCase(u.getScheme())
                && u.getUserInfo() == null
                && (u.getPort() == -1 || u.getPort() == 443);
    }

    static boolean site(Uri u) {
        if (!safeHttps(u)) return false;
        String h = u.getHost();
        return "m.youtube.com".equalsIgnoreCase(h)
                || "youtube.com".equalsIgnoreCase(h)
                || "www.youtube.com".equalsIgnoreCase(h);
    }

    static boolean consent(Uri u) {
        return safeHttps(u)
                && ("consent.youtube.com".equalsIgnoreCase(u.getHost())
                        || "consent.google.com".equalsIgnoreCase(u.getHost()));
    }

    static boolean id(String s) {
        return s != null && ID.matcher(s).matches();
    }

    static String search(String q) {
        return Uri.parse(HOME + "results")
                .buildUpon()
                .appendQueryParameter("search_query", q)
                .build()
                .toString();
    }

    static String watch(String id, int start) {
        return HOME + "watch?v=" + id + (start > 0 ? "&t=" + start : "");
    }

    static final class Clip {
        final String id, title;
        final int start;

        Clip(String id, String title, int start) {
            this.id = id;
            this.title = title == null ? "" : title.trim();
            this.start = Math.max(0, start);
        }

        String display() {
            return title.isEmpty() ? "Видео · " + id : title;
        }

        String url() {
            return watch(id, start);
        }
    }

    static Clip parse(String text) {
        if (text == null) return null;
        Uri u = Uri.parse(text);
        if (!safeHttps(u)) return null;
        List<String> seg = u.getPathSegments();
        String id = null;
        if ("youtu.be".equalsIgnoreCase(u.getHost()) && seg.size() == 1) id = seg.get(0);
        else if (site(u) && seg.size() == 1 && "watch".equals(seg.get(0)))
            id = u.getQueryParameter("v");
        else if (site(u)
                && seg.size() == 2
                && ("shorts".equals(seg.get(0))
                        || "live".equals(seg.get(0))
                        || "embed".equals(seg.get(0)))) id = seg.get(1);
        if (!id(id)) return null;
        String t = u.getQueryParameter("t");
        if (t == null) t = u.getQueryParameter("start");
        if (t == null && u.getFragment() != null && u.getFragment().startsWith("t="))
            t = u.getFragment().substring(2);
        int start = 0;
        if (t != null) {
            Matcher m = CLOCK.matcher(t.toLowerCase(Locale.ROOT));
            if (m.matches())
                for (int i = 1; i <= 3; i++)
                    if (m.group(i) != null)
                        start += Integer.parseInt(m.group(i)) * (i == 1 ? 3600 : i == 2 ? 60 : 1);
        }
        return new Clip(id, "", start);
    }

    static Clip shared(String text) {
        if (text == null) return null;
        Matcher m = LINK.matcher(text);
        while (m.find()) {
            String raw = m.group().replaceAll("[.,!?;)\\]»]+$", "");
            Clip c = parse(raw);
            if (c != null) return c;
        }
        return null;
    }

    final SharedPreferences prefs;
    final ArrayList<Clip> queue, saved;

    Videos(SharedPreferences prefs) {
        this.prefs = prefs;
        queue = read("queue");
        saved = read("saved");
    }

    private ArrayList<Clip> read(String key) {
        ArrayList<Clip> out = new ArrayList<>();
        try {
            JSONArray a = new JSONArray(prefs.getString(key, "[]"));
            for (int i = 0; i < a.length(); i++) {
                JSONObject o = a.optJSONObject(i);
                if (o == null) continue;
                String id = o.optString("id", "");
                if (id(id) && find(out, id) < 0)
                    out.add(new Clip(id, o.optString("name", ""), o.optInt("start", 0)));
            }
        } catch (JSONException ignored) {
        }
        return out;
    }

    static int find(List<Clip> list, String id) {
        for (int i = 0; i < list.size(); i++) if (list.get(i).id.equals(id)) return i;
        return -1;
    }

    private String json(List<Clip> list) {
        JSONArray a = new JSONArray();
        for (Clip c : list)
            try {
                a.put(new JSONObject().put("id", c.id).put("name", c.title).put("start", c.start));
            } catch (JSONException e) {
                throw new IllegalStateException(e);
            }
        return a.toString();
    }

    void persist() {
        prefs.edit().putString("queue", json(queue)).putString("saved", json(saved)).apply();
    }

    boolean add(List<Clip> list, Clip c) {
        if (find(list, c.id) >= 0) return false;
        if (list == saved) list.add(0, c);
        else list.add(c);
        persist();
        return true;
    }

    void remove(List<Clip> list, String id) {
        int i = find(list, id);
        if (i >= 0) {
            list.remove(i);
            persist();
        }
    }

    void first(String id) {
        int i = find(queue, id);
        if (i > 0) {
            queue.add(0, queue.remove(i));
            persist();
        }
    }

    void title(String id, String title) {
        if (title == null || title.trim().isEmpty()) return;
        if (fill(queue, id, title) | fill(saved, id, title)) persist();
    }

    private boolean fill(List<Clip> list, String id, String name) {
        int i = find(list, id);
        if (i < 0 || name.equals(list.get(i).title)) return false;
        list.set(i, new Clip(id, name, list.get(i).start));
        return true;
    }
}
