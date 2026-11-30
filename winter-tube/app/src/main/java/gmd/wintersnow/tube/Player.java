package gmd.wintersnow.tube;

import android.content.*;
import android.net.Uri;
import android.os.*;
import android.view.*;
import android.webkit.*;
import android.widget.*;
import java.io.*;
import java.util.Locale;
import org.json.*;

final class Player {
  final TubeActivity a;
  final WebView web;
  final ProgressBar progress;
  final Handler timer = new Handler(Looper.getMainLooper());
  final String css, shorts, script;
  Videos.Clip current;
  String address = Videos.HOME;
  private String failedUrl;
  boolean active;
  private int cycle;
  private WebMessagePort port;
  private boolean connected;
  private final Runnable tick = this::probe;

  Player(TubeActivity a, FrameLayout host) {
    this.a = a;
    css = asset("winter.css");
    shorts = asset("shorts.css");
    script = asset("player.js");
    web = new WebView(a);
    web.setBackgroundColor(Looks.BASE);
    WebSettings settings = web.getSettings();
    settings.setJavaScriptEnabled(true);
    settings.setDomStorageEnabled(true);
    settings.setAllowFileAccess(false);
    settings.setAllowContentAccess(false);
    settings.setMixedContentMode(WebSettings.MIXED_CONTENT_NEVER_ALLOW);
    settings.setMediaPlaybackRequiresUserGesture(false);
    WebView.setWebContentsDebuggingEnabled(false);
    CookieManager.getInstance().setAcceptThirdPartyCookies(web, false);
    host.addView(web, new FrameLayout.LayoutParams(-1, -1));
    progress = new ProgressBar(a, null, android.R.attr.progressBarStyleHorizontal);
    progress.setMax(100);
    progress.setProgressTintList(android.content.res.ColorStateList.valueOf(a.accent()));
    host.addView(progress, new FrameLayout.LayoutParams(-1, a.d(3), Gravity.TOP));
    web.setWebViewClient(
        new WebViewClient() {
          public boolean shouldOverrideUrlLoading(WebView w, WebResourceRequest r) {
            if (!r.isForMainFrame()) return false;
            Uri u = r.getUrl();
            if (Videos.site(u) || Videos.consent(u)) return false;
            Videos.Clip shortLink = Videos.parse(u.toString());
            if (shortLink != null) {
              load(shortLink.url());
              return true;
            }
            if (Videos.safeHttps(u)
                && (r.hasGesture() || "accounts.google.com".equalsIgnoreCase(u.getHost())))
              a.offerExternal(u);
            return true;
          }

          public void onPageStarted(WebView w, String url, android.graphics.Bitmap icon) {
            disconnect();
            failedUrl = null;
            a.hideError();
            navigation(url);
            progress.setVisibility(View.VISIBLE);
          }

          public void doUpdateVisitedHistory(WebView w, String url, boolean reload) {
            navigation(url);
            apply();
          }

          public void onPageFinished(WebView w, String url) {
            if (isCurrent(url) && failedUrl == null) {
              apply();
              connect(url);
              readTitle();
            }
            progress.setVisibility(View.GONE);
          }

          @Override
          public void onReceivedError(WebView w, WebResourceRequest r, WebResourceError e) {
            if (r.isForMainFrame()) failed(r.getUrl().toString());
          }

          @Override
          public void onReceivedHttpError(
              WebView w, WebResourceRequest r, WebResourceResponse response) {
            if (r.isForMainFrame() && response.getStatusCode() >= 400)
              failed(r.getUrl().toString());
          }

          @Override
          public boolean onRenderProcessGone(WebView view, RenderProcessGoneDetail detail) {
            a.rebuildPlayer();
            return true;
          }
        });
    web.setWebChromeClient(
        new WebChromeClient() {
          public void onProgressChanged(WebView w, int value) {
            progress.setProgress(value);
            progress.setVisibility(value < 100 && failedUrl == null ? View.VISIBLE : View.GONE);
          }

          public void onReceivedTitle(WebView w, String name) {
            readTitle();
          }

          public void onShowCustomView(View view, CustomViewCallback cb) {
            a.full(view, cb);
          }

          public void onHideCustomView() {
            a.exitFull();
          }
        });
  }

  private String asset(String file) {
    try (InputStream s = a.getAssets().open(file);
        BufferedReader r = new BufferedReader(new InputStreamReader(s, "UTF-8"))) {
      StringBuilder b = new StringBuilder();
      String line;
      while ((line = r.readLine()) != null) b.append(line).append('\n');
      return b.toString();
    } catch (IOException e) {
      throw new IllegalStateException(e);
    }
  }

  private boolean isCurrent(String url) {
    return url != null && url.equals(web.getUrl());
  }

  void load(String url) {
    Uri u = Uri.parse(url);
    if (!Videos.site(u) && !Videos.consent(u)) return;
    a.hideError();
    failedUrl = null;
    navigation(url);
    web.loadUrl(url);
  }

  void retry() {
    load(failedUrl == null ? address : failedUrl);
  }

  private void failed(String url) {
    if (!Videos.site(Uri.parse(url)) && !Videos.consent(Uri.parse(url))) return;
    if (!url.equals(address) && !isCurrent(url)) return;
    failedUrl = url;
    progress.setVisibility(View.GONE);
    a.errorPage();
  }

  private void navigation(String url) {
    if (url == null || url.equals("about:blank")) return;
    address = url;
    Videos.Clip previous = current;
    Videos.Clip parsed = Videos.parse(url);
    current =
        previous != null && parsed != null && previous.id.equals(parsed.id) ? previous : parsed;
    a.updateVideoBar();
    String expected = a.playing;
    if (expected != null
        && previous != null
        && expected.equals(previous.id)
        && (current == null || !expected.equals(current.id))) {
      timer.postDelayed(
          () -> {
            if (a.player == this
                && expected.equals(a.playing)
                && (current == null || !expected.equals(current.id))) {
              a.stopQueue();
              a.updateVideoBar();
            }
          },
          1400);
    }
  }

  private void readTitle() {
    final Videos.Clip clip = current;
    if (clip == null || !Videos.site(Uri.parse(address))) return;
    // The mobile site also navigates without a top-level page load. Check the canonical ID
    // before copying a title so a previous video's name never overwrites the new one.
    web.evaluateJavascript(
        "(()=>{const e=document.querySelector('meta[property=\"og:url\"]');if(!e)return"
            + " '';try{let u=new URL(e.content);if(u.searchParams.get('v')!=="
            + JSONObject.quote(clip.id)
            + ")return '';}catch(e){return '';}return"
            + " document.querySelector('meta[property=\"og:title\"]')?.content||'';})()",
        s -> {
          if (a.isDestroyed() || current == null || !current.id.equals(clip.id)) return;
          try {
            Object val = new JSONTokener(s).nextValue();
            if (val instanceof String && !((String) val).isEmpty()) {
              current = new Videos.Clip(clip.id, (String) val, clip.start);
              a.videoTitle(clip.id, (String) val);
            }
          } catch (Exception ignored) {
          }
        });
  }

  void apply() {
    Uri uri = Uri.parse(address);
    if (!Videos.site(uri) || failedUrl != null) return;
    String theme =
        a.pref.getBoolean("skin", true)
            ? css.replace(
                "WINTER_ACCENT", String.format(Locale.ROOT, "#%06x", a.accent() & 0xffffff))
            : "";
    String chrome =
        current == null
            ? ""
            : "ytm-pivot-bar-renderer,ytm-mobile-topbar-renderer{display:none!important}";
    String styles = chrome + theme + (a.pref.getBoolean("shorts", false) ? shorts : "");
    String guard =
        "if(!['m.youtube.com','www.youtube.com','youtube.com'].includes(location.hostname))return;";
    String style =
        "(()=>{"
            + guard
            + "let n=document.getElementById('wintertube-style');if(!n){n=document.createElement('style');n.id='wintertube-style';(document.head||document.documentElement).append(n);}n.textContent="
            + JSONObject.quote(styles)
            + ";})();";
    String speed =
        "if(window.__winterTubePlayer)window.__winterTubePlayer.speed("
            + TubeActivity.RATES[a.rateIndex()]
            + ");";
    web.evaluateJavascript(style + script + speed, null);
    progress.setProgressTintList(android.content.res.ColorStateList.valueOf(a.accent()));
  }

  // A one-way completion notification scoped to the current YouTube origin.
  // Older WebViews can still report the pending event through the same page state.
  private void connect(String url) {
    Uri uri = Uri.parse(url);
    if (!Videos.site(uri) || port != null) return;
    try {
      WebMessagePort[] pair = web.createWebMessageChannel();
      if (pair == null || pair.length != 2) return;
      port = pair[0];
      port.setWebMessageCallback(
          new WebMessagePort.WebMessageCallback() {
            @Override
            public void onMessage(WebMessagePort from, WebMessage msg) {
              if (port != from || a.player != Player.this) return;
              String data = msg.getData();
              if ("ready".equals(data)) {
                connected = true;
                schedule();
              } else if (active && a.playing != null && a.playing.equals(data)) a.advance();
            }
          });
      web.postWebMessage(
          new WebMessage("wintertube-player-v1", new WebMessagePort[] {pair[1]}),
          Uri.parse("https://" + uri.getHost()));
    } catch (RuntimeException unsupported) {
      disconnect();
    }
  }

  private void disconnect() {
    connected = false;
    if (port != null) {
      port.close();
      port = null;
    }
    schedule();
  }

  void schedule() {
    cycle++;
    timer.removeCallbacks(tick);
    if (active && !connected && a.playing != null && a.player == this) timer.postDelayed(tick, 900);
  }

  private void probe() {
    if (!active || a.playing == null || a.player != this) return;
    final String expected = a.playing;
    final int rev = cycle;
    web.evaluateJavascript(
        "(()=>{let s=window.__winterTubePlayer;if(!s)return '';let"
            + " v=s.ended;s.ended='';return v;})()",
        result -> {
          if (rev != cycle || !active || a.player != this || !expected.equals(a.playing)) return;
          if (JSONObject.quote(expected).equals(result)) {
            a.advance();
            return;
          }
          if (!connected) timer.postDelayed(tick, 900);
        });
  }

  void resume() {
    active = true;
    web.onResume();
    schedule();
    if (connected && a.playing != null) timer.post(tick);
  }

  void pause() {
    active = false;
    schedule();
    web.onPause();
  }

  void destroy() {
    active = false;
    schedule();
    web.stopLoading();
    web.setWebChromeClient(null);
    web.setWebViewClient(new WebViewClient());
    abandon();
  }

  void abandon() {
    active = false;
    disconnect();
    timer.removeCallbacksAndMessages(null);
    if (web.getParent() instanceof ViewGroup) ((ViewGroup) web.getParent()).removeView(web);
    if (progress.getParent() instanceof ViewGroup)
      ((ViewGroup) progress.getParent()).removeView(progress);
    web.destroy();
  }
}
