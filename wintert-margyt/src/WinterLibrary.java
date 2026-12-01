package cat.narezany.margyt;

import android.content.Context;
import android.content.SharedPreferences;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.net.URI;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/** Local to this Android installation. Access from the main thread. */
final class WinterLibrary {
    static final int LIMIT = 500;
    static final String LINK = "link", TEMPLATE = "template";
    final SharedPreferences prefs;
    WinterLibrary(Context context) {
        prefs = context.getSharedPreferences("winter-workspace-v1", Context.MODE_PRIVATE);
    }
    static String clean(String input) {
        try {
            URI uri = new URI(input.trim());
            String host = uri.getHost();
            if (host == null || !"https".equalsIgnoreCase(uri.getScheme()) || uri.getRawUserInfo() != null
                    || uri.getPort() != -1) return null;
            host = host.toLowerCase(Locale.ROOT);
            if (!(host.equals("tiktok.com") || host.endsWith(".tiktok.com"))) return null;
            String path = uri.getRawPath();
            if (path == null || path.length() < 2) return null;
            List<String> keep = new ArrayList<>();
            String query = uri.getRawQuery();
            if (query != null) for (String part : query.split("&")) {
                String key = part.split("=", 2)[0].toLowerCase(Locale.ROOT);
                if (key.isEmpty() || key.startsWith("utm_") || key.startsWith("share_") ||
                        key.equals("_t") || key.equals("_r") || key.equals("is_from_webapp") ||
                        key.equals("sender_device") || key.equals("sender_web_id") ||
                        key.equals("enter_from") || key.equals("tt_from")) continue;
                keep.add(part);
            }
            return "https://" + host + path + (keep.isEmpty() ? "" : "?" + android.text.TextUtils.join("&", keep));
        } catch (Exception invalid) { return null; }
    }
    static JSONObject record(String id, String kind, String title, String value, String note, boolean starred)
            throws JSONException {
        if (!LINK.equals(kind) && !TEMPLATE.equals(kind)) throw new JSONException("Неизвестный тип записи");
        title = title.trim(); value = value.trim(); note = note.trim();
        if (LINK.equals(kind)) {
            value = clean(value);
            if (value == null) throw new JSONException("Вставь HTTPS-ссылку на TikTok");
        }
        if (value.isEmpty()) throw new JSONException("Добавь текст шаблона");
        if (title.length() > 160 || value.length() > 4096 || note.length() > 2000)
            throw new JSONException("Сократи название, текст или заметку");
        if (id.isEmpty() || id.length() > 80) throw new JSONException("Неверный идентификатор");
        return new JSONObject().put("id", id).put("kind",kind).put("title",title).put("value",value)
                .put("note",note).put("starred",starred);
    }
    List<JSONObject> read() throws JSONException {
        JSONArray array = new JSONArray(prefs.getString("entries","[]"));
        List<JSONObject> rows = new ArrayList<>();
        for (int i=0; i<array.length(); i++) rows.add(array.getJSONObject(i));
        return rows;
    }
    void save(List<JSONObject> rows) throws JSONException {
        if (rows.size() > LIMIT) throw new JSONException("Можно сохранить до 500 записей");
        prefs.edit().putString("entries",new JSONArray(rows).toString()).apply();
    }
    static JSONObject entry(JSONObject raw) throws JSONException {
        return record(raw.getString("id"),raw.getString("kind"),raw.getString("title"),
                raw.getString("value"),raw.getString("note"),raw.getBoolean("starred"));
    }
    static String key(JSONObject row) {
        return LINK.equals(row.optString("kind")) ? "link:" + row.optString("value") : "template:" + row.optString("id");
    }
    void put(JSONObject item) throws JSONException {
        List<JSONObject> rows=read();
        for (int i=0; i<rows.size(); i++) {
            JSONObject old=rows.get(i);
            if (old.getString("id").equals(item.getString("id"))) {
                rows.set(i,item); saveUnique(rows); return;
            }
        }
        rows.add(0,item); saveUnique(rows);
    }
    private void saveUnique(List<JSONObject> rows) throws JSONException {
        java.util.Set<String> keys = new java.util.HashSet<>();
        for (JSONObject row : rows)
            if (!keys.add(key(row))) throw new JSONException("Такая ссылка уже в коллекции");
        save(rows);
    }
    void remove(String id) throws JSONException {
        List<JSONObject> rows=read();
        for (int i=rows.size()-1;i>=0;i--) if (id.equals(rows.get(i).getString("id"))) rows.remove(i);
        save(rows);
    }
    String exportJson() throws JSONException {
        return new JSONObject().put("format","wintert.library").put("version",1)
                .put("entries",new JSONArray(read())).toString(2);
    }
    int merge(String input) throws JSONException {
        JSONObject root=new JSONObject(input);
        if (!"wintert.library".equals(root.getString("format")) || root.getInt("version")!=1)
            throw new JSONException("Нужна резервная копия коллекции WinterT версии 1");
        JSONArray array=root.getJSONArray("entries");
        if (array.length()>LIMIT) throw new JSONException("Слишком много записей");
        List<JSONObject> current=read();
        java.util.Set<String> ids=new java.util.HashSet<>(), keys=new java.util.HashSet<>();
        for (JSONObject row:current) {ids.add(row.getString("id")); keys.add(key(row));}
        int before=current.size();
        for (int i=0;i<array.length();i++) {
            JSONObject row=entry(array.getJSONObject(i));
            if (ids.contains(row.getString("id")) || keys.contains(key(row))) continue;
            current.add(row); ids.add(row.getString("id")); keys.add(key(row));
        }
        save(current); return current.size()-before;
    }
}
