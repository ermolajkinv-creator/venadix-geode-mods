package gmd.wintersnow.browser;

import android.content.Context;
import android.content.SharedPreferences;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;
import org.mozilla.geckoview.ContentBlocking;
import org.mozilla.geckoview.GeckoResult;
import org.mozilla.geckoview.GeckoRuntime;
import org.mozilla.geckoview.GeckoRuntimeSettings;
import org.mozilla.geckoview.GeckoSession;
import org.mozilla.geckoview.GeckoSessionSettings;
import org.mozilla.geckoview.WebRequestError;
import org.mozilla.geckoview.AllowOrDeny;

import java.util.ArrayList;
import java.util.List;
import java.util.UUID;

/** All changes and Gecko delegates run on the Android UI thread. */
final class Browser {
    interface Screen {
        void detachPage();
        void refresh();
    }
    static final class Tab {
        final String contextId;
        String url, title;
        String homeDraft = "";
        ChatSession chat;
        GeckoSession session;
        boolean back, forward, failed, loading;
        int progress;

        Tab(String contextId, String url, String title) {
            this.contextId = contextId;
            this.url = url;
            this.title = title;
        }
        boolean isPrivate() { return contextId != null; }
        String label() { if (chat != null) return "ИИ"; return !title.isEmpty() ? title : url.isEmpty() ? "Новая вкладка" : Address.host(url); }
    }

    static final class Visit {
        final String url, title;
        String homeDraft = "";
        Visit(String url, String title) { this.url = url; this.title = title; }
    }

    private static final int HISTORY_LIMIT = 150;
    private final Context app;
    private final SharedPreferences store;
    final ArrayList<Tab> normal = new ArrayList<>();
    final ArrayList<Tab> hidden = new ArrayList<>();
    final ArrayList<Visit> history = new ArrayList<>();
    Tab current;
    private Tab normalReturn;
    private String privateContext;
    private GeckoRuntime runtime;
    Screen screen;

    Browser(Context app) {
        this.app = app;
        store = app.getSharedPreferences("ordinary-browser", Context.MODE_PRIVATE);
        try {
            JSONObject data = new JSONObject(store.getString("state", "{}"));
            JSONArray tabs = data.optJSONArray("tabs");
            if (tabs != null) for (int i = 0; i < tabs.length(); i++) {
                JSONObject t = tabs.optJSONObject(i);
                if (t == null) continue;
                String url = t.optString("url");
                if (t.optBoolean("chat")) {
                    Tab tab = new Tab(null,"","");
                    tab.chat = new ChatSession();
                    normal.add(tab);
                } else if (url.isEmpty() || Address.web(url)) normal.add(new Tab(null, url, t.optString("title")));
            }
            JSONArray visits = data.optJSONArray("history");
            if (visits != null) for (int i = 0; i < Math.min(visits.length(), HISTORY_LIMIT); i++) {
                JSONObject v = visits.optJSONObject(i);
                if (v != null && Address.web(v.optString("url"))) history.add(new Visit(v.optString("url"), v.optString("title")));
            }
            if (!normal.isEmpty()) current = normal.get(Math.max(0, Math.min(data.optInt("selected"), normal.size()-1)));
        } catch (JSONException ignored) { /* Start on a new tab if the old file cannot be read. */ }
        if (current == null) { current = new Tab(null, "", ""); normal.add(current); }
        normalReturn = current;
    }

    private void saveOrdinary() {
        try {
            JSONArray tabs = new JSONArray(), visits = new JSONArray();
            for (Tab t : normal) tabs.put(new JSONObject().put("url",t.url).put("title",t.title).put("chat",t.chat!=null));
            for (Visit v : history) visits.put(new JSONObject().put("url",v.url).put("title",v.title));
            JSONObject data = new JSONObject().put("tabs",tabs).put("history",visits)
                    .put("selected", Math.max(0,normal.indexOf(normalReturn)));
            store.edit().putString("state",data.toString()).apply();
        } catch (JSONException e) { throw new IllegalStateException(e); }
    }

    private GeckoRuntime engine() {
        if (runtime == null) {
            ContentBlocking.Settings protection = new ContentBlocking.Settings.Builder()
                    .antiTracking(ContentBlocking.AntiTracking.STRICT)
                    .cookieBehavior(ContentBlocking.CookieBehavior.ACCEPT_FIRST_PARTY_AND_ISOLATE_OTHERS)
                    .cookieBehaviorPrivateMode(ContentBlocking.CookieBehavior.ACCEPT_FIRST_PARTY_AND_ISOLATE_OTHERS)
                    .enhancedTrackingProtectionLevel(ContentBlocking.EtpLevel.STRICT).build();
            runtime = GeckoRuntime.create(app, new GeckoRuntimeSettings.Builder()
                    .contentBlocking(protection).remoteDebuggingEnabled(false).consoleOutput(false).build());
        }
        return runtime;
    }

    boolean isPrivate() { return privateContext != null; }
    List<Tab> tabs() { return isPrivate() ? hidden : normal; }

    void mode(boolean enterPrivate) {
        if (enterPrivate == isPrivate()) return;
        detach();
        if (enterPrivate) {
            normalReturn = current;
            privateContext = UUID.randomUUID().toString();
            current = new Tab(privateContext,"","");
            hidden.add(current);
        } else {
            // Invalidate ownership before closing: queued callbacks from a discarded tab are ignored.
            String expired = privateContext;
            ArrayList<Tab> discard = new ArrayList<>(hidden);
            hidden.clear();
            privateContext = null;
            current = normalReturn;
            for (Tab t : discard) closeSession(t);
            if (runtime != null) runtime.getStorageController().clearDataForSessionContext(expired);
        }
        activate();
    }

    private void detach() {
        if (screen != null) screen.detachPage();
        if (current.session != null && current.session.isOpen()) current.session.setActive(false);
    }
    void activate() {
        if (!current.url.isEmpty() && current.session == null && !current.failed) navigate(current.url);
        else changed();
    }
    private void changed() { if (screen != null) screen.refresh(); }
    void select(Tab next) {
        if (next == current || !tabs().contains(next)) return;
        detach(); current = next;
        if (!next.isPrivate()) { normalReturn = next; saveOrdinary(); }
        activate();
    }
    void newTab() {
        Tab tab = new Tab(privateContext,"","");
        tabs().add(tab);
        select(tab);
    }
    private Tab normalPage, privatePage;

    void openChat() {
        if (current.chat != null) return;
        if (isPrivate()) privatePage = current; else normalPage = current;
        for (Tab tab : tabs()) {
            if (tab.chat != null) { select(tab); return; }
        }
        Tab tab = new Tab(privateContext,"","");
        tab.chat = new ChatSession();
        tabs().add(tab);
        select(tab);
    }

    void returnToPages() {
        if (current.chat == null) return;
        Tab previous = isPrivate() ? privatePage : normalPage;
        if (previous != null && tabs().contains(previous)) { select(previous); return; }
        for (Tab tab : tabs()) {
            if (tab.chat == null) { select(tab); return; }
        }
        newTab();
    }

    private void closeSession(Tab t) {
        t.homeDraft = "";
        if (t == normalPage) normalPage = null;
        if (t == privatePage) privatePage = null;
        if (t.chat != null) t.chat.clear();
        GeckoSession s = t.session;
        t.session = null;
        if (s != null && s.isOpen()) {
            s.setNavigationDelegate(null); s.setProgressDelegate(null); s.setContentDelegate(null);
            s.close();
        }
    }
    void close(Tab t) {
        List<Tab> list = tabs();
        int at = list.indexOf(t);
        if (at < 0) return;
        if (t.isPrivate() && list.size() == 1) { mode(false); return; }
        if (t == current) detach();
        list.remove(at);
        closeSession(t);
        if (t == current) {
            if (list.isEmpty()) list.add(new Tab(null,"",""));
            current = list.get(Math.min(at,list.size()-1));
            if (!current.isPrivate()) normalReturn = current;
        }
        if (!t.isPrivate()) saveOrdinary();
        activate();
    }

    void navigate(String url) {
        if (!Address.web(url)) return;
        if (current.chat != null) newTab();
        Tab t = current;
        t.failed = false; t.loading = true; t.progress = 0;
        if (t.session == null) {
            GeckoSessionSettings.Builder settings = new GeckoSessionSettings.Builder()
                    .useTrackingProtection(true).usePrivateMode(t.isPrivate());
            if (t.isPrivate()) settings.contextId(t.contextId);
            GeckoSession s = new GeckoSession(settings.build());
            t.session = s;
            delegates(t,s);
            s.open(engine());
        }
        if (!t.url.equals(url)) t.title = "";
        t.url = url;
        if (!t.isPrivate()) saveOrdinary();
        changed();
        t.session.loadUri(url);
    }
    void revisit() {
        if (current.url.isEmpty()) return;
        if (current.failed || current.session == null) navigate(current.url);
        else current.session.reload();
    }
    private boolean owns(Tab t, GeckoSession s) {
        return t.session == s && (!t.isPrivate() || t.contextId.equals(privateContext));
    }
    private void record(Tab t) {
        if (t.isPrivate() || !Address.web(t.url)) return;
        for (int i = history.size()-1; i >= 0; i--) if (history.get(i).url.equals(t.url)) history.remove(i);
        history.add(0, new Visit(t.url,t.label()));
        if (history.size() > HISTORY_LIMIT) history.remove(history.size()-1);
        saveOrdinary();
    }
    void clearHistory() {
        if (isPrivate()) return;
        history.clear();
        saveOrdinary();
        changed();
    }

    private void delegates(Tab t, GeckoSession s) {
        s.setNavigationDelegate(new GeckoSession.NavigationDelegate() {
            @Override public GeckoResult<AllowOrDeny> onLoadRequest(GeckoSession session, LoadRequest request) {
                if (!owns(t,s) || !Address.web(request.uri)) return GeckoResult.deny();
                if (request.target == TARGET_WINDOW_NEW) {
                    if (request.hasUserGesture && current == t) {
                        newTab(); navigate(request.uri);
                    }
                    return GeckoResult.deny();
                }
                return GeckoResult.allow();
            }
            @Override public void onLocationChange(GeckoSession session, String url,
                    List<GeckoSession.PermissionDelegate.ContentPermission> permissions, Boolean gesture) {
                if (!owns(t,s) || !Address.web(url)) return;
                if (!url.equals(t.url)) t.title = "";
                t.url = url;
                if (!t.isPrivate()) saveOrdinary();
                if (t == current) changed();
            }
            @Override public void onCanGoBack(GeckoSession session, boolean value) {
                if (owns(t,s)) { t.back = value; if (t == current) changed(); }
            }
            @Override public void onCanGoForward(GeckoSession session, boolean value) {
                if (owns(t,s)) { t.forward = value; if (t == current) changed(); }
            }
            @Override public GeckoResult<String> onLoadError(GeckoSession session,String uri,WebRequestError error) {
                if (owns(t,s)) { t.failed = true; t.loading = false; if (t == current) changed(); }
                return null;
            }
        });
        s.setContentDelegate(new GeckoSession.ContentDelegate() {
            @Override public void onTitleChange(GeckoSession session,String title) {
                if (!owns(t,s)) return;
                t.title = title == null ? "" : title;
                if (!t.isPrivate()) {
                    if (!history.isEmpty() && history.get(0).url.equals(t.url))
                        history.set(0,new Visit(t.url,t.label()));
                    saveOrdinary();
                }
                if (t == current) changed();
            }
            private void lost() {
                if (!owns(t,s)) return;
                if (t == current) detach();
                closeSession(t);
                t.failed = true; t.loading = false; t.back = false; t.forward = false;
                if (t == current) changed();
            }
            @Override public void onCrash(GeckoSession session) { lost(); }
            @Override public void onKill(GeckoSession session) { lost(); }
        });
        s.setProgressDelegate(new GeckoSession.ProgressDelegate() {
            @Override public void onPageStart(GeckoSession session,String url) {
                if (!owns(t,s)) return;
                t.loading = true; t.progress = 0;
                if (t == current) changed();
            }
            @Override public void onProgressChange(GeckoSession session,int progress) {
                if (owns(t,s)) { t.progress = progress; if (t == current) changed(); }
            }
            @Override public void onPageStop(GeckoSession session,boolean ok) {
                if (!owns(t,s)) return;
                t.loading = false;
                if (ok && !t.failed) record(t);
                if (t == current) changed();
            }
        });
    }
}
