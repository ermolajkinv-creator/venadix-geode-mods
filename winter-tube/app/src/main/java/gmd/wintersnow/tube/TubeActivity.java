package gmd.wintersnow.tube;

import gmd.wintersnow.integration.WinterIntegration;
import android.animation.ValueAnimator;
import android.app.*;
import android.content.*;
import android.content.res.*;
import android.net.Uri;
import android.os.*;
import android.text.TextUtils;
import android.view.*;
import android.view.inputmethod.*;
import android.webkit.*;
import android.widget.*;
import androidx.core.graphics.Insets;
import androidx.core.view.*;
import com.google.android.material.bottomnavigation.BottomNavigationView;
import com.google.android.material.bottomsheet.*;
import com.google.android.material.button.MaterialButton;
import com.google.android.material.materialswitch.MaterialSwitch;
import com.google.android.material.navigation.NavigationBarView;
import com.google.android.material.navigationrail.NavigationRailView;
import java.util.*;

public final class TubeActivity extends Activity {
  static final int FEED = 1, QUEUE = 2, SAVED = 3, SHORTS = 4, SUBS = 5;
  SharedPreferences pref;
  Videos videos;
  Player player;
  MediaInfo info;
  String playing;
  private LinearLayout shell, body, column, header, watch, collection;
  private FrameLayout outer, screens, webPane, local;
  private NavigationBarView nav;
  private View failure, fullscreen;
  private WebChromeClient.CustomViewCallback fullCallback;
  private BottomSheetDialog dialog;
  private ListView listView;
  private ClipAdapter adapter;
  private int tab = FEED, palette;
  private boolean wide, resumed, showingPlayer;
  HomeFeed home;
  private LinearLayout downloadStatus;
  private TextView downloadText;
  private final SharedPreferences.OnSharedPreferenceChangeListener statusListener =
      (prefs, key) -> {
        if ("lastDownload".equals(key) && downloadText != null) renderDownloadStatus();
      };

  private void renderDownloadStatus() {
    String status = pref.getString("lastDownload", "");
    downloadText.setText(status);
    downloadStatus.setVisibility(status.isEmpty() ? View.GONE : View.VISIBLE);
  }

  private Videos.Clip pendingDownload;
  private boolean pendingAudio;
  private static final int CREATE_MEDIA = 714;

  int accent() {
    return palette == 0 ? WinterIntegration.accent(this,true,Looks.COLORS[0]) : Looks.COLORS[palette];
  }

  int d(int n) {
    return Looks.dp(this, n);
  }

  private LinearLayout vertical() {
    LinearLayout v = new LinearLayout(this);
    v.setOrientation(LinearLayout.VERTICAL);
    return v;
  }

  private LinearLayout row() {
    LinearLayout v = new LinearLayout(this);
    v.setGravity(Gravity.CENTER_VERTICAL);
    return v;
  }

  private LinearLayout.LayoutParams lp(int w, int h) {
    return new LinearLayout.LayoutParams(w < 0 ? w : d(w), h < 0 ? h : d(h));
  }

  private void pad(View v, int x, int y) {
    v.setPadding(d(x), d(y), d(x), d(y));
  }

  private void toast(String msg) {
    Toast.makeText(this, msg, Toast.LENGTH_SHORT).show();
  }

  private MaterialButton pill(String title, boolean filled, Runnable action) {
    MaterialButton b = new MaterialButton(this);
    b.setText(title);
    b.setTextSize(14);
    b.setAllCaps(false);
    b.setMinWidth(0);
    b.setMinimumWidth(0);
    b.setCornerRadius(d(26));
    b.setTextColor(filled ? Looks.ON : Looks.TEXT);
    b.setBackgroundTintList(ColorStateList.valueOf(filled ? accent() : Looks.TILE));
    b.setOnClickListener(v -> action.run());
    return b;
  }

  private TextView title(String s, int size) {
    TextView v = Looks.label(this, s, size, Looks.TEXT, true);
    v.setLetterSpacing(-.035f);
    return v;
  }

  @Override
  public void onCreate(Bundle b) {
    super.onCreate(b);
    Looks.palette(this);
    androidx.core.view.WindowInsetsControllerCompat bars = new androidx.core.view.WindowInsetsControllerCompat(getWindow(),getWindow().getDecorView());
    bars.setAppearanceLightStatusBars(!WinterIntegration.dark(this));
    bars.setAppearanceLightNavigationBars(!WinterIntegration.dark(this));
    pref = getSharedPreferences("tube", MODE_PRIVATE);
    videos = new Videos(pref);
    info = new MediaInfo();
    palette = Math.max(0, Math.min(Looks.NAMES.length - 1, pref.getInt("palette", 0)));
    if (b != null) {
      showingPlayer = b.getBoolean("showingPlayer");
      Videos.Clip pending = Videos.parse(b.getString("downloadUrl"));
      if (pending != null)
        pendingDownload = new Videos.Clip(pending.id, b.getString("downloadTitle", ""), 0);
      pendingAudio = b.getBoolean("audioOnly");
      tab = b.getInt("tab", FEED);
      if (tab < FEED || tab > SUBS) tab = FEED;
      playing = b.getString("playing");
      if (Videos.find(videos.queue, playing) < 0) playing = null;
    }
    outer = new FrameLayout(this);
    outer.setBackgroundColor(Looks.BASE);
    shell = vertical();
    outer.addView(shell, new FrameLayout.LayoutParams(-1, -1));
    WindowCompat.setDecorFitsSystemWindows(getWindow(), false);
    if (Build.VERSION.SDK_INT >= 29) {
      getWindow().setNavigationBarContrastEnforced(false);
      getWindow().setStatusBarContrastEnforced(false);
    }
    ViewCompat.setOnApplyWindowInsetsListener(
        shell,
        (v, in) -> {
          Insets i =
              in.getInsets(
                  WindowInsetsCompat.Type.systemBars()
                      | WindowInsetsCompat.Type.displayCutout()
                      | WindowInsetsCompat.Type.ime());
          v.setPadding(i.left, i.top, i.right, i.bottom);
          return in;
        });
    body = row();
    shell.addView(body, new LinearLayout.LayoutParams(-1, 0, 1));
    column = vertical();
    body.addView(column, new LinearLayout.LayoutParams(0, -1, 1));
    header = row();
    pad(header, 12, 0);
    column.addView(header, lp(-1, 54));
    header();
    screens = new FrameLayout(this);
    column.addView(screens, new LinearLayout.LayoutParams(-1, 0, 1));
    webPane = new FrameLayout(this);
    screens.addView(webPane, new FrameLayout.LayoutParams(-1, -1));
    home = new HomeFeed(this);
    screens.addView(home, new FrameLayout.LayoutParams(-1, -1));
    if (b != null && !b.getString("query", "").isEmpty()) home.show(b.getString("query"));
    local = new FrameLayout(this);
    local.setBackgroundColor(Looks.BASE);
    screens.addView(local, new FrameLayout.LayoutParams(-1, -1));
    downloadStatus = row();
    pad(downloadStatus, 12, 0);
    downloadStatus.setBackgroundColor(Looks.SURFACE);
    downloadText = Looks.label(this, "", 13, Looks.TEXT, false);
    downloadText.setMaxLines(3);
    downloadText.setEllipsize(TextUtils.TruncateAt.END);
    downloadStatus.addView(downloadText, new LinearLayout.LayoutParams(0, -2, 1));
    downloadStatus.addView(
        Looks.button(
            this,
            "close",
            "Скрыть статус",
            Looks.MUTED,
            0,
            () -> pref.edit().remove("lastDownload").apply()),
        lp(48, 48));
    column.addView(downloadStatus, lp(-1, -2));
    renderDownloadStatus();
    pref.registerOnSharedPreferenceChangeListener(statusListener);
    watch = row();
    pad(watch, 10, 0);
    column.addView(watch, lp(-1, 52));
    navigation(getResources().getConfiguration().screenWidthDp >= 640);
    setContentView(outer);
    ViewCompat.requestApplyInsets(shell);
    shell.addOnLayoutChangeListener(
        (v, l, t, r, bt, ol, ot, or, ob) -> {
          boolean now = (r - l - shell.getPaddingLeft() - shell.getPaddingRight()) >= d(640);
          if (now != wide)
            shell.post(
                () -> {
                  if (!isDestroyed() && now != wide) navigation(now);
                });
        });
    player = new Player(this, webPane);
    boolean restored =
        b != null
            && b.getBundle("browser") != null
            && player.web.restoreState(b.getBundle("browser")) != null;
    if (restored) {
      String url = player.web.getUrl();
      if (url != null) {
        player.address = url;
        player.current = Videos.parse(url);
      }
    }
    if (!restored && showingPlayer && b != null) player.load(b.getString("url", Videos.HOME));
    switchTab(tab, false);
    if (b == null) receive(getIntent());
  }

  private void header() {
    header.removeAllViews();
    ImageView mark = new ImageView(this);
    mark.setImageResource(R.drawable.winter_play);
    header.addView(mark, lp(34, 26));
    TextView word = title("WinterTube", 22);
    pad(word, 5, 0);
    header.addView(word, new LinearLayout.LayoutParams(0, -2, 1));
    header.addView(
        Looks.button(this, "search", "Искать видео", Looks.TEXT, 0, () -> input(false)),
        lp(46, 46));
    View gap = new View(this);
    header.addView(gap, lp(6, 1));
    header.addView(
        Looks.button(this, "settings", "Настройки", Looks.TEXT, 0, this::settings),
        lp(46, 46));
  }

  private void navigation(boolean rail) {
    if (nav != null && nav.getParent() instanceof ViewGroup)
      ((ViewGroup) nav.getParent()).removeView(nav);
    wide = rail;
    if (rail) {
      nav = new NavigationRailView(this);
      body.addView(nav, 0, lp(84, -1));
    } else {
      nav = new BottomNavigationView(this);
      // The shell already reserves the system bar inset. Applying it again here
      // squeezes labels into their icons on gesture-navigation devices.
      ViewCompat.setOnApplyWindowInsetsListener(nav, (view, insets) -> insets);
      nav.setItemPaddingTop(d(6));
      nav.setItemPaddingBottom(d(5));
      int labelSpace = Math.round(16 * Math.max(1f, getResources().getConfiguration().fontScale));
      shell.addView(nav, lp(-1, 48 + labelSpace));
    }
    nav.setBackgroundColor(Looks.SURFACE);
    nav.setLabelVisibilityMode(NavigationBarView.LABEL_VISIBILITY_LABELED);
    int[][] states = {{android.R.attr.state_checked}, {}};
    nav.setItemIconTintList(new ColorStateList(states, new int[] {Looks.TEXT, Looks.MUTED}));
    nav.setItemTextColor(new ColorStateList(states, new int[] {Looks.TEXT, Looks.MUTED}));
    nav.setItemActiveIndicatorEnabled(false);
    nav.getMenu().add(0, FEED, 0, "Главная").setIcon(Looks.icon(this, "feed", Looks.TEXT));
    nav.getMenu().add(0, SHORTS, 1, "Shorts").setIcon(Looks.icon(this, "shorts", Looks.TEXT));
    nav.getMenu().add(0, SUBS, 2, "Подписки").setIcon(Looks.icon(this, "subs", Looks.TEXT));
    nav.getMenu().add(0, SAVED, 3, "Вы").setIcon(Looks.icon(this, "person", Looks.TEXT));
    nav.getMenu().findItem(tab == QUEUE ? SAVED : tab).setChecked(true);
    nav.setOnItemSelectedListener(it -> {
      selectSection(it.getItemId());
      return true;
    });
    nav.setOnItemReselectedListener(it -> selectSection(it.getItemId()));
  }

  private void selectSection(int id) {
    if (id == FEED) {
      goHome();
    } else if (id == SHORTS || id == SUBS) {
      stopQueue();
      showingPlayer = true;
      switchTab(id, true);
      player.load(Videos.HOME + (id == SHORTS ? "shorts/" : "feed/subscriptions"));
    } else {
      switchTab(SAVED, true);
    }
  }

  private boolean library() {
    return tab == QUEUE || tab == SAVED;
  }

  void switchTab(int id, boolean animate) {
    if (id < FEED || id > SUBS) id = FEED;
    boolean changed = id != tab;
    tab = id;
    nav.getMenu().findItem(tab == QUEUE ? SAVED : tab).setChecked(true);
    boolean browser = !library() && showingPlayer;
    home.setVisibility(tab == FEED && !showingPlayer ? View.VISIBLE : View.GONE);
    webPane.setVisibility(browser ? View.VISIBLE : View.GONE);
    local.setVisibility(library() ? View.VISIBLE : View.GONE);
    if (library()) collection();
    updateVideoBar();
    if (changed && animate && ValueAnimator.areAnimatorsEnabled()) {
      View v = library() ? local : browser ? webPane : home;
      v.animate().cancel();
      v.setTranslationY(d(9));
      v.setAlpha(.67f);
      v.animate().translationY(0).alpha(1).setDuration(150).start();
    }
  }

  private List<Videos.Clip> items() {
    return tab == SAVED ? videos.saved : videos.queue;
  }

  private void collection() {
    local.removeAllViews();
    collection = vertical();
    int max = wide ? d(800) : -1;
    if (wide && local.getWidth() > 0) max = Math.min(max, local.getWidth());
    local.addView(collection, new FrameLayout.LayoutParams(max, -1, Gravity.CENTER));
    pad(collection, 16, 6);
    boolean saved = tab == SAVED;
    collection.addView(pill(saved ? "Очередь" : "Сохранённые видео", false,
        () -> switchTab(saved ? QUEUE : SAVED, true)), lp(-2, 48));
    List<Videos.Clip> entries = items();
    LinearLayout lead = row();
    collection.addView(lead, lp(-1, 64));
    TextView title = title(saved ? "Сохранено" : "Очередь", 32);
    lead.addView(title, new LinearLayout.LayoutParams(0, -2, 1));
    if (!entries.isEmpty()) {
      TextView counter = Looks.label(this, String.valueOf(entries.size()), 14, accent(), true);
      pad(counter, 12, 6);
      counter.setBackground(Looks.bg(this, Looks.TILE, 20));
      lead.addView(counter);
    }
    lead.addView(
        Looks.button(this, "plus", "Добавить ссылку", accent(), 0, () -> input(true)), lp(46, 46));
    listView = null;
    adapter = null;
    if (entries.isEmpty()) {
      LinearLayout center = vertical();
      center.setGravity(Gravity.CENTER);
      collection.addView(center, new LinearLayout.LayoutParams(-1, 0, 1));
      center.addView(new Looks.Reel(this, accent(), saved), lp(-1, 152));
      TextView heading = title(saved ? "Сохранить на потом" : "Что смотрим дальше?", 22);
      heading.setGravity(Gravity.CENTER);
      center.addView(heading);
      TextView hint =
          Looks.label(
              this,
              saved
                  ? "Здесь будут ролики, которые ты сохранишь."
                  : "Добавь ссылку или выбери ролик в ленте.",
              15,
              Looks.MUTED,
              false);
      hint.setGravity(Gravity.CENTER);
      pad(hint, 4, 10);
      center.addView(hint);
      center.addView(pill("Добавить ссылку", true, () -> input(true)), lp(-2, 56));
    } else {
      if (!saved)
        collection.addView(
            pill(
                playing == null ? "Смотреть очередь" : "К текущему видео",
                true,
                () -> {
                  if (playing == null) playQueue(videos.queue.get(0));
                  else {
                    switchTab(FEED, true);
                    if (player.current == null || !playing.equals(player.current.id)) {
                      int ix = Videos.find(videos.queue, playing);
                      if (ix >= 0) playQueue(videos.queue.get(ix));
                    }
                  }
                }),
            lp(-1, 54));
      listView = new ListView(this);
      listView.setDivider(null);
      listView.setClipToPadding(false);
      listView.setVerticalScrollBarEnabled(false);
      adapter = new ClipAdapter();
      listView.setAdapter(adapter);
      collection.addView(listView, new LinearLayout.LayoutParams(-1, 0, 1));
    }
  }

  private class ClipAdapter extends BaseAdapter {
    public int getCount() {
      return items().size();
    }

    public Videos.Clip getItem(int i) {
      return items().get(i);
    }

    public long getItemId(int i) {
      return i;
    }

    public View getView(int i, View recycled, ViewGroup p) {
      ClipRow r = recycled instanceof ClipRow ? (ClipRow) recycled : new ClipRow();
      r.bind(getItem(i), i);
      return r;
    }
  }

  private class ClipRow extends LinearLayout {
    final ImageView thumbnail;
    final TextView name, meta;
    Videos.Clip clip;

    ClipRow() {
      super(TubeActivity.this);
      setGravity(Gravity.CENTER_VERTICAL);
      setMinimumHeight(d(87));
      setBackground(Looks.tap(TubeActivity.this, Looks.BASE, 16));
      thumbnail = new ImageView(TubeActivity.this);
      thumbnail.setScaleType(ImageView.ScaleType.CENTER_CROP);
      thumbnail.setBackground(Looks.bg(TubeActivity.this, Looks.TILE, 12));
      thumbnail.setClipToOutline(true);
      addView(thumbnail, lp(94, 57));
      LinearLayout labels = vertical();
      pad(labels, 10, 0);
      addView(labels, new LinearLayout.LayoutParams(0, -2, 1));
      name = Looks.label(TubeActivity.this, "", 15, Looks.TEXT, true);
      name.setMaxLines(2);
      name.setEllipsize(TextUtils.TruncateAt.END);
      labels.addView(name);
      meta = Looks.label(TubeActivity.this, "", 12, Looks.MUTED, false);
      labels.addView(meta);
      addView(
          Looks.button(
              TubeActivity.this, "more", "Действия с видео", Looks.MUTED, 0, () -> clipMenu(clip)),
          lp(46, 46));
      setOnClickListener(
          v -> {
            if (tab == QUEUE) playQueue(clip);
            else play(clip);
          });
    }

    void bind(Videos.Clip c, int ix) {
      clip = c;
      name.setText(c.display());
      meta.setText(
          tab == QUEUE
              ? (c.id.equals(playing) ? "Сейчас в очереди" : (ix + 1) + " в очереди")
              : "YouTube");
      info.image(c.id, thumbnail);
    }
  }

  void updateVideoBar() {
    if (watch == null) return;
    watch.removeAllViews();
    Videos.Clip c = player == null ? null : player.current;
    if (c == null || library() || !showingPlayer) {
      watch.setVisibility(View.GONE);
      return;
    }
    watch.setVisibility(View.VISIBLE);
    watch.setBackgroundColor(Looks.SURFACE);
    boolean queued = Videos.find(videos.queue, c.id) >= 0,
        saved = Videos.find(videos.saved, c.id) >= 0;
    MaterialButton add =
        pill(
            queued ? "В очереди" : "В очередь",
            false,
            () -> {
              if (queued) switchTab(QUEUE, true);
              else add(videos.queue, c);
            });
    add.setIcon(Looks.icon(this, queued ? "check" : "queue", accent()));
    add.setIconTint(ColorStateList.valueOf(accent()));
    add.setIconSize(d(18));
    watch.addView(add, new LinearLayout.LayoutParams(0, d(48), 1));
    watch.addView(
        Looks.button(
            this,
            "saved",
            saved ? "Убрать из сохранённых" : "Сохранить",
            saved ? accent() : Looks.TEXT,
            0,
            () -> {
              if (saved) {
                videos.remove(videos.saved, c.id);
                updateVideoBar();
              } else add(videos.saved, c);
            }),
        lp(46, 46));
    watch.addView(
        Looks.button(this, "share", "Поделиться видео", Looks.TEXT, 0, () -> share(c)), lp(46, 46));
    watch.addView(
        Looks.button(this, "download", "Скачать", Looks.TEXT, 0, () -> downloadAction(sheet("Скачать"), c)), lp(46, 46));
    if (playing != null)
      watch.addView(
          Looks.button(this, "next", "Следующее видео", accent(), 0, this::advance), lp(46, 46));
  }

  private void add(List<Videos.Clip> list, Videos.Clip c) {
    if (videos.add(list, c)) {
      toast(list == videos.queue ? "Добавлено в очередь" : "Сохранено");
      if (c.title.isEmpty()) info.title(c.id, this::videoTitle);
    } else toast(list == videos.queue ? "Уже в очереди" : "Уже сохранено");
    if (library()) collection();
    updateVideoBar();
  }

  void videoTitle(String id, String name) {
    videos.title(id, name);
    if (adapter != null) adapter.notifyDataSetChanged();
  }

  private void share(Videos.Clip c) {
    startActivity(
        Intent.createChooser(
            new Intent(Intent.ACTION_SEND)
                .setType("text/plain")
                .putExtra(Intent.EXTRA_TEXT, c.url()),
            "Поделиться видео"));
  }

  void stopQueue() {
    playing = null;
    if (player != null) player.schedule();
  }

  void goHome() {
    stopQueue();
    if (showingPlayer && player != null) {
      player.web.stopLoading();
      player.web.loadUrl("about:blank");
      player.web.clearHistory();
      player.current = null;
    }
    showingPlayer = false;
    switchTab(FEED, true);
  }

  void openSite(String url) {
    stopQueue();
    showingPlayer = true;
    switchTab(FEED, true);
    player.load(url);
  }

  void play(Videos.Clip clip) {
    openSite(clip.url());
    player.current = clip;
    updateVideoBar();
  }

  void playQueue(Videos.Clip clip) {
    videos.first(clip.id);
    playing = clip.id;
    showingPlayer = true;
    switchTab(FEED, true);
    player.load(clip.url());
    player.schedule();
  }

  void advance() {
    if (playing == null) return;
    videos.remove(videos.queue, playing);
    stopQueue();
    if (!videos.queue.isEmpty()) playQueue(videos.queue.get(0));
    else {
      toast("Очередь закончилась");
      if (library()) collection();
      updateVideoBar();
    }
  }

  private LinearLayout sheet(String name) {
    if (dialog != null) dialog.dismiss();
    BottomSheetDialog current = new BottomSheetDialog(this);
    dialog = current;
    ScrollView scroll = new ScrollView(this);
    LinearLayout base = vertical();
    pad(base, 18, 14);
    base.setBackground(Looks.bg(this, Looks.SURFACE, 28));
    scroll.addView(base);
    View handle = new View(this);
    handle.setBackground(Looks.bg(this, Looks.LINE, 2));
    LinearLayout.LayoutParams grip = lp(34, 4);
    grip.gravity = Gravity.CENTER;
    grip.bottomMargin = d(9);
    base.addView(handle, grip);
    LinearLayout bar = row();
    base.addView(bar, lp(-1, -2));
    TextView head = title(name, 25);
    head.setMaxLines(2);
    head.setEllipsize(TextUtils.TruncateAt.END);
    bar.addView(head, new LinearLayout.LayoutParams(0, -2, 1));
    bar.addView(
        Looks.button(this, "close", "Закрыть", Looks.MUTED, Looks.TILE, current::dismiss),
        lp(46, 46));
    current.setContentView(scroll);
    current.getBehavior().setMaxWidth(d(600));
    current.getBehavior().setState(BottomSheetBehavior.STATE_EXPANDED);
    current.setOnDismissListener(
        x -> {
          if (dialog == current) dialog = null;
        });
    current.show();
    return base;
  }

  private void action(LinearLayout box, String glyph, String name, Runnable r) {
    LinearLayout v = row();
    pad(v, 12, 6);
    v.setMinimumHeight(d(53));
    v.setFocusable(true);
    v.setBackground(Looks.tap(this, Looks.TILE, 17));
    v.setOnClickListener(it -> r.run());
    LinearLayout.LayoutParams p = lp(-1, -2);
    p.topMargin = d(6);
    box.addView(v, p);
    ImageView icon = new ImageView(this);
    icon.setImageDrawable(Looks.icon(this, glyph, accent()));
    v.addView(icon, lp(24, 24));
    TextView text = Looks.label(this, name, 16, Looks.TEXT, true);
    pad(text, 13, 0);
    v.addView(text, new LinearLayout.LayoutParams(0, -2, 1));
  }

  static final double[] RATES = {0, 0.75, 1, 1.25, 1.5, 1.75, 2};

  int rateIndex() {
    return Math.max(0, Math.min(RATES.length - 1, pref.getInt("speed", 0)));
  }

  String rateLabel(int index) {
    return index == 0
        ? "Как в YouTube"
        : java.text.NumberFormat.getNumberInstance().format(RATES[index]) + "×";
  }

  private void speeds() {
    LinearLayout box = sheet("Скорость видео");
    for (int i = 0; i < RATES.length; i++) {
      int index = i;
      action(
          box,
          i == rateIndex() ? "check" : "play",
          rateLabel(i),
          () -> {
            pref.edit().putInt("speed", index).apply();
            home.refreshChips();
            player.apply();
            settings();
          });
    }
  }

  private void settings() {
    LinearLayout box = sheet("Настройки");
    action(box,"settings","Оформление и ИИ", () -> WinterIntegration.menu(this,"",this::recreate));
    TextView theme = Looks.label(this, "Цвет интерфейса", 14, Looks.MUTED, false);
    pad(theme, 3, 12);
    box.addView(theme);
    LinearLayout shades = row();
    box.addView(shades, lp(-1, -2));
    for (int i = 0; i < Looks.NAMES.length; i++) {
      int index = i;
      TextView t =
          Looks.label(this, Looks.NAMES[i], 13, i == palette ? Looks.ON : Looks.TEXT, true);
      t.setGravity(Gravity.CENTER);
      t.setBackground(Looks.tap(this, i == palette ? Looks.COLORS[i] : Looks.TILE, 22));
      t.setSelected(i == palette);
      t.setFocusable(true);
      LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(0, d(48), 1);
      p.setMarginEnd(d(3));
      shades.addView(t, p);
      t.setOnClickListener(
          v -> {
            palette = index;
            pref.edit().putInt("palette", index).apply();
            header();
            navigation(wide);
            switchTab(tab, false);
            home.refreshChips();
            player.apply();
            settings();
          });
    }
    String result = pref.getString("lastDownload", "");
    if (!result.isEmpty()) {
      TextView last = Looks.label(this, result, 14, Looks.MUTED, false);
      pad(last, 8, 10);
      box.addView(last);
    }
    action(box, "play", "Скорость видео · " + rateLabel(rateIndex()), this::speeds);
    toggle(box, "Зимняя тема ленты", "skin", false);
    toggle(box, "Скрывать подборки Shorts", "shorts", false);
  }

  private void toggle(LinearLayout box, String title, String key, boolean fallback) {
    MaterialSwitch sw = new MaterialSwitch(this);
    sw.setText(title);
    sw.setTextColor(Looks.TEXT);
    sw.setTextSize(15);
    sw.setChecked(pref.getBoolean(key, fallback));
    pad(sw, 12, 4);
    sw.setMinHeight(d(54));
    sw.setBackground(Looks.bg(this, Looks.TILE, 17));
    LinearLayout.LayoutParams lp = lp(-1, -2);
    lp.topMargin = d(8);
    box.addView(sw, lp);
    sw.setOnCheckedChangeListener(
        (btn, on) -> {
          pref.edit().putBoolean(key, on).apply();
          player.apply();
        });
  }

  void homeMenu(Videos.Clip clip) {
    LinearLayout box = sheet(clip.display());
    action(
        box,
        "play",
        "Смотреть",
        () -> {
          dialog.dismiss();
          play(clip);
        });
    action(
        box,
        "queue",
        "В очередь",
        () -> {
          dialog.dismiss();
          add(videos.queue, clip);
        });
    action(
        box,
        "saved",
        "Сохранить",
        () -> {
          dialog.dismiss();
          add(videos.saved, clip);
        });
    downloadAction(box, clip);
  }

  private void downloadAction(LinearLayout box, Videos.Clip clip) {
    action(
        box,
        "download",
        "Скачать MP4",
        () -> {
          dialog.dismiss();
          download(clip, false);
        });
    action(box, "music", "Скачать аудио M4A", () -> {
      dialog.dismiss();
      download(clip, true);
    });
  }

  void download(Videos.Clip clip, boolean audioOnly) {
    pendingAudio = audioOnly;
    pendingDownload = clip;
    Intent picker =
        new Intent(Intent.ACTION_CREATE_DOCUMENT)
            .addCategory(Intent.CATEGORY_OPENABLE)
            .setType(audioOnly ? "audio/mp4" : "video/mp4")
            .putExtra(Intent.EXTRA_TITLE, MovieFile.filename(clip.display(), audioOnly));
    try {
      startActivityForResult(picker, CREATE_MEDIA);
    } catch (ActivityNotFoundException e) {
      pendingDownload = null;
      toast("Не удалось открыть выбор файла");
    }
  }

  @Override
  protected void onActivityResult(int request, int result, Intent data) {
    super.onActivityResult(request, result, data);
    if (request != CREATE_MEDIA) return;
    Videos.Clip c = pendingDownload;
    pendingDownload = null;
    if (result != RESULT_OK || data == null || data.getData() == null || c == null) return;
    try {
      Intent service =
          new Intent(this, DownloadService.class)
              .setData(data.getData())
              .addFlags(Intent.FLAG_GRANT_WRITE_URI_PERMISSION)
              .putExtra("url", c.url())
              .putExtra("title", c.display())
              .putExtra("audioOnly", pendingAudio);
      startForegroundService(service);
      toast("Скачивание началось");
    } catch (RuntimeException e) {
      toast("Android не разрешил начать скачивание");
    }
  }

  private void clipMenu(Videos.Clip clip) {
    if (clip == null) return;
    LinearLayout box = sheet(clip.display());
    downloadAction(box, clip);
    final boolean savedTab = tab == SAVED;
    action(
        box,
        "play",
        "Смотреть",
        () -> {
          dialog.dismiss();
          if (savedTab) play(clip);
          else playQueue(clip);
        });
    if (savedTab && Videos.find(videos.queue, clip.id) < 0)
      action(
          box,
          "queue",
          "В очередь",
          () -> {
            dialog.dismiss();
            add(videos.queue, clip);
          });
    if (!savedTab && Videos.find(videos.saved, clip.id) < 0)
      action(
          box,
          "saved",
          "Сохранить",
          () -> {
            dialog.dismiss();
            add(videos.saved, clip);
          });
    if (!savedTab && Videos.find(videos.queue, clip.id) > 0)
      action(
          box,
          "up",
          "В начало очереди",
          () -> {
            dialog.dismiss();
            videos.first(clip.id);
            collection();
          });
    action(
        box,
        "share",
        "Поделиться",
        () -> {
          dialog.dismiss();
          share(clip);
        });
    action(box,"share","Скопировать ссылку",()->{
      android.content.ClipboardManager clipboard=getSystemService(android.content.ClipboardManager.class);
      if(clipboard!=null){
        clipboard.setPrimaryClip(android.content.ClipData.newPlainText("YouTube",clip.url()));
        if(android.os.Build.VERSION.SDK_INT<33)toast("Ссылка скопирована");
      }
      dialog.dismiss();
    });
    action(
        box,
        "trash",
        savedTab ? "Убрать из сохранённых" : "Убрать из очереди",
        () -> {
          dialog.dismiss();
          if (!savedTab && clip.id.equals(playing)) stopQueue();
          videos.remove(savedTab ? videos.saved : videos.queue, clip.id);
          collection();
          updateVideoBar();
        });
  }

  private void input(boolean linkOnly) {
    boolean toSaved = tab == SAVED;
    LinearLayout box = sheet(linkOnly ? "Добавить ссылку" : "Поиск");
    EditText field = new EditText(this);
    field.setTextSize(17);
    field.setSingleLine(true);
    field.setHint(linkOnly ? "Ссылка на видео YouTube" : "Запрос или ссылка на видео");
    field.setTextColor(Looks.TEXT);
    field.setHintTextColor(Looks.MUTED);
    field.setBackground(Looks.bg(this, Looks.TILE, 20));
    pad(field, 15, 0);
    field.setInputType(
        android.text.InputType.TYPE_CLASS_TEXT
            | (linkOnly
                ? android.text.InputType.TYPE_TEXT_VARIATION_URI
                : android.text.InputType.TYPE_TEXT_FLAG_CAP_SENTENCES));
    field.setImeOptions(linkOnly ? EditorInfo.IME_ACTION_DONE : EditorInfo.IME_ACTION_SEARCH);
    LinearLayout.LayoutParams p = lp(-1, 56);
    p.topMargin = d(12);
    box.addView(field, p);
    Runnable submit =
        () -> {
          String q = field.getText().toString().trim();
          Videos.Clip c = Videos.shared(q);
          if (q.isEmpty() || linkOnly && c == null) {
            field.setError(linkOnly ? "Нужна ссылка на ролик YouTube" : "Введи запрос");
            return;
          }
          dialog.dismiss();
          if (linkOnly) add(toSaved ? videos.saved : videos.queue, c);
          else if (c != null) play(c);
          else {
            stopQueue();
            goHome();
            home.show(q);
          }
        };
    box.addView(
        pill(linkOnly ? (toSaved ? "Сохранить" : "Добавить в очередь") : "Найти", true, submit),
        lp(-1, 56));
    field.setOnEditorActionListener(
        (v, id, event) -> {
          if (id == EditorInfo.IME_ACTION_SEARCH
              || id == EditorInfo.IME_ACTION_DONE
              || (event != null
                  && event.getKeyCode() == KeyEvent.KEYCODE_ENTER
                  && event.getAction() == KeyEvent.ACTION_DOWN)) {
            submit.run();
            return true;
          }
          return false;
        });
    field.requestFocus();
    field.post(
        () -> {
          if (field.isShown())
            getSystemService(InputMethodManager.class)
                .showSoftInput(field, InputMethodManager.SHOW_IMPLICIT);
        });
  }

  private void receive(Intent i) {
    if (i == null) return;
    if (Intent.ACTION_VIEW.equals(i.getAction()) && i.getData() != null) {
      Videos.Clip c = Videos.parse(i.getDataString());
      if (c != null) play(c);
      else if (Videos.site(i.getData())) {
        openSite(i.getDataString());
      }
    } else if (Intent.ACTION_SEND.equals(i.getAction())) {
      CharSequence txt = i.getCharSequenceExtra(Intent.EXTRA_TEXT);
      Videos.Clip c = Videos.shared(txt == null ? null : txt.toString());
      if (c == null) {
        toast("В сообщении нет ссылки на видео YouTube");
        return;
      }
      LinearLayout box = sheet("Видео из ссылки");
      downloadAction(box, c);
      action(
          box,
          "play",
          "Открыть видео",
          () -> {
            dialog.dismiss();
            play(c);
          });
      action(
          box,
          "queue",
          "Добавить в очередь",
          () -> {
            dialog.dismiss();
            add(videos.queue, c);
            switchTab(QUEUE, true);
          });
      action(
          box,
          "saved",
          "Сохранить",
          () -> {
            dialog.dismiss();
            add(videos.saved, c);
            switchTab(SAVED, true);
          });
    }
  }

  void offerExternal(Uri u) {
    LinearLayout box = sheet("Открыть внешний сайт?");
    TextView domain = Looks.label(this, u.getHost(), 16, Looks.MUTED, false);
    pad(domain, 3, 10);
    box.addView(domain);
    action(
        box,
        "link",
        "Открыть в браузере",
        () -> {
          dialog.dismiss();
          try {
            startActivity(new Intent(Intent.ACTION_VIEW, u));
          } catch (ActivityNotFoundException e) {
            toast("Браузер недоступен");
          }
        });
  }

  void errorPage() {
    hideError();
    LinearLayout err = vertical();
    err.setGravity(Gravity.CENTER);
    pad(err, 22, 12);
    err.setBackgroundColor(Looks.BASE);
    err.addView(Looks.label(this, "Не удалось открыть YouTube", 22, Looks.TEXT, true));
    TextView line =
        Looks.label(this, "Проверь соединение и попробуй ещё раз.", 15, Looks.MUTED, false);
    line.setGravity(Gravity.CENTER);
    pad(line, 4, 10);
    err.addView(line);
    err.addView(pill("Повторить", true, () -> player.retry()), lp(-2, 56));
    failure = err;
    webPane.addView(err, new FrameLayout.LayoutParams(-1, -1));
  }

  void hideError() {
    if (failure != null) {
      webPane.removeView(failure);
      failure = null;
    }
  }

  void rebuildPlayer() {
    exitFull();
    String address = player.address;
    Player broken = player;
    player = null;
    broken.abandon();
    player = new Player(this, webPane);
    player.load(address);
    if (resumed) player.resume();
  }

  void full(View v, WebChromeClient.CustomViewCallback cb) {
    if (fullscreen != null) {
      cb.onCustomViewHidden();
      return;
    }
    fullscreen = v;
    fullCallback = cb;
    shell.setVisibility(View.GONE);
    outer.addView(v, new FrameLayout.LayoutParams(-1, -1));
    WindowInsetsControllerCompat ctrl = WindowCompat.getInsetsController(getWindow(), outer);
    ctrl.setSystemBarsBehavior(WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
    ctrl.hide(WindowInsetsCompat.Type.systemBars());
  }

  void exitFull() {
    if (fullscreen == null) return;
    outer.removeView(fullscreen);
    fullscreen = null;
    shell.setVisibility(View.VISIBLE);
    WindowCompat.getInsetsController(getWindow(), outer).show(WindowInsetsCompat.Type.systemBars());
    WebChromeClient.CustomViewCallback cb = fullCallback;
    fullCallback = null;
    if (cb != null) cb.onCustomViewHidden();
  }

  private boolean hasPreviousWebPage() {
    if (!player.web.canGoBack()) return false;
    WebBackForwardList history = player.web.copyBackForwardList();
    if (history.getCurrentIndex() < 1) return false;
    WebHistoryItem previous = history.getItemAtIndex(history.getCurrentIndex() - 1);
    return previous != null && !"about:blank".equals(previous.getUrl());
  }

  @Override
  public void onBackPressed() {
    if (fullscreen != null) exitFull();
    else if (library()) goHome();
    else if (showingPlayer && hasPreviousWebPage()) {
      stopQueue();
      player.web.goBack();
    } else if (showingPlayer) goHome();
    else if (!home.query.isEmpty()) home.show("");
    else super.onBackPressed();
  }

  @Override
  protected void onNewIntent(Intent i) {
    super.onNewIntent(i);
    setIntent(i);
    exitFull();
    receive(i);
  }

  @Override
  protected void onSaveInstanceState(Bundle b) {
    super.onSaveInstanceState(b);
    b.putInt("tab", tab);
    b.putBoolean("showingPlayer", showingPlayer);
    b.putString("query", home.query);
    if (pendingDownload != null) {
      b.putString("downloadUrl", pendingDownload.url());
      b.putString("downloadTitle", pendingDownload.title);
      b.putBoolean("audioOnly", pendingAudio);
    }
    b.putString("playing", playing);
    b.putString("url", player.address);
    Bundle history = new Bundle();
    player.web.saveState(history);
    android.os.Parcel measured = android.os.Parcel.obtain();
    try {
      measured.writeBundle(history);
      if (measured.dataSize() < 180_000) b.putBundle("browser", history);
    } finally {
      measured.recycle();
    }
  }

  @Override
  public void onConfigurationChanged(Configuration c) {
    super.onConfigurationChanged(c);
    navigation(c.screenWidthDp >= 640);
    if (library())
      local.post(
          () -> {
            if (!isDestroyed() && library()) collection();
          });
  }

  @Override
  protected void onResume() {
    super.onResume();
    resumed = true;
    if (player != null) player.resume();
  }

  @Override
  protected void onPause() {
    resumed = false;
    if (player != null) player.pause();
    super.onPause();
  }

  @Override
  protected void onDestroy() {
    if (dialog != null) dialog.dismiss();
    exitFull();
    if (player != null) player.destroy();
    pref.unregisterOnSharedPreferenceChangeListener(statusListener);
    home.close();
    info.close();
    super.onDestroy();
  }
}
