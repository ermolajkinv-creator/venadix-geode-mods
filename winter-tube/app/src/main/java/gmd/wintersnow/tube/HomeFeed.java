package gmd.wintersnow.tube;

import android.graphics.Color;
import android.os.*;
import android.text.TextUtils;
import android.view.*;
import android.widget.*;
import java.util.*;
import java.util.concurrent.*;
import org.schabi.newpipe.extractor.*;
import org.schabi.newpipe.extractor.stream.StreamInfoItem;

final class HomeFeed extends LinearLayout {
  static final class Entry {
    final Videos.Clip clip;
    final String channel;
    final long duration;

    Entry(String id, String title, String channel, long duration) {
      clip = new Videos.Clip(id, title, 0);
      this.channel = channel;
      this.duration = duration;
    }
  }

  private final TubeActivity a;
  private final LinearLayout chips;
  private final TextView message;
  private final Button retry, website;
  private final ProgressBar busy;
  private final ListView list;
  private final ArrayList<Entry> entries = new ArrayList<>();
  private final ExecutorService worker = Executors.newSingleThreadExecutor();
  private Future<?> job;
  private int generation;
  String query = "";
  private static final String[] TOPICS = {
    "Все", "В тренде", "Игры", "Музыка", "Наука"
  };

  HomeFeed(TubeActivity activity) {
    super(activity);
    a = activity;
    setOrientation(VERTICAL);
    HorizontalScrollView bar = new HorizontalScrollView(a);
    bar.setHorizontalScrollBarEnabled(false);
    chips = new LinearLayout(a);
    chips.setPadding(a.d(12), a.d(4), a.d(6), a.d(8));
    bar.addView(chips);
    addView(bar);
    busy = new ProgressBar(a, null, android.R.attr.progressBarStyleHorizontal);
    busy.setIndeterminate(true);
    addView(busy, new LayoutParams(-1, a.d(3)));
    message = Looks.label(a, "", 16, Looks.MUTED, false);
    message.setPadding(a.d(16), a.d(8), a.d(16), a.d(8));
    addView(message);
    retry = new Button(a);
    retry.setText("Повторить");
    retry.setOnClickListener(v -> show(query));
    addView(retry, new LayoutParams(-2, -2));
    website = new Button(a);
    website.setText("Открыть в YouTube");
    website.setOnClickListener(
        v ->
            a.openSite(
                query.isEmpty() || query.equals(TOPICS[1]) ? Videos.HOME : Videos.search(query)));
    addView(website, new LayoutParams(-2, -2));
    list = new ListView(a);
    list.setDivider(null);
    list.setSelector(android.R.color.transparent);
    list.setAdapter(adapter);
    list.setOnItemClickListener((p, v, i, id) -> a.play(entries.get(i).clip));
    list.setOnItemLongClickListener(
        (p, v, i, id) -> {
          a.homeMenu(entries.get(i).clip);
          return true;
        });
    addView(list, new LayoutParams(-1, 0, 1));
    show("");
  }

  void show(String q) {
    query = q;
    int token = ++generation;
    if (job != null) job.cancel(true);
    refreshChips();
    load(q, token);
  }

  void refreshChips() {
    String q = query;
    chips.removeAllViews();
    for (String topic : TOPICS) {
      String key = topic.equals(TOPICS[0]) ? "" : topic;
      boolean selected = key.equals(q);
      TextView t = Looks.label(a, topic, 14, selected ? Looks.ON : Looks.TEXT, true);
      t.setBackground(Looks.tap(a, selected ? Looks.TEXT : Looks.TILE, 8));
      t.setPadding(a.d(16), 0, a.d(16), 0);
      t.setGravity(Gravity.CENTER);
      t.setSelected(selected);
      t.setOnClickListener(v -> show(key));
      LayoutParams p = new LayoutParams(-2, a.d(34));
      p.rightMargin = a.d(6);
      chips.addView(t, p);
    }
  }

  private void load(String q, int token) {
    entries.clear();
    adapter.notifyDataSetChanged();
    retry.setVisibility(GONE);
    website.setVisibility(GONE);
    message.setVisibility(VISIBLE);
    if (q.isEmpty()) {
      busy.setVisibility(GONE);
      message.setText("Подборка Blender Studio");
      entries.add(new Entry("YE7VzlLtp-4", "Big Buck Bunny", "Blender Foundation", 596));
      entries.add(new Entry("eRsGyueVLvQ", "Sintel", "Blender Foundation", 888));
      entries.add(new Entry("R6MlUcmOul8", "Tears of Steel", "Blender Foundation", 734));
      adapter.notifyDataSetChanged();
      list.setSelection(0);
    }
    if (!q.isEmpty()) {
      busy.setVisibility(VISIBLE);
      message.setText(q);
    }
    job =
        worker.submit(
            () -> {
              ArrayList<Entry> rows = new ArrayList<>();
              boolean failed = false;
              try {
                YouTube.init();
                ListExtractor<?> extractor =
                    q.isEmpty() || q.equals(TOPICS[1])
                        ? ServiceList.YouTube.getKioskList().getDefaultKioskExtractor()
                        : ServiceList.YouTube.getSearchExtractor(
                            q, Collections.singletonList("videos"), "");
                extractor.fetchPage();
                for (Object item : extractor.getInitialPage().getItems()) {
                  if (!(item instanceof StreamInfoItem)) continue;
                  StreamInfoItem s = (StreamInfoItem) item;
                  Videos.Clip c = Videos.parse(s.getUrl());
                  if (c != null)
                    rows.add(new Entry(c.id, s.getName(), s.getUploaderName(), s.getDuration()));
                }
              } catch (Exception e) {
                failed = true;
              }
              boolean error = failed;
              a.runOnUiThread(
                  () -> {
                    if (token != generation || a.isDestroyed()) return;
                    busy.setVisibility(GONE);
                    if (q.isEmpty()) {
                      if (!rows.isEmpty()) {
                        entries.clear();
                        entries.addAll(rows);
                        adapter.notifyDataSetChanged();
                        message.setText("Популярное на YouTube");
                      }
                      return;
                    }
                    if (error) {
                      message.setText("Не удалось загрузить видео по запросу «" + q + "»");
                      retry.setVisibility(VISIBLE);
                      website.setVisibility(VISIBLE);
                    } else {
                      entries.addAll(rows);
                      adapter.notifyDataSetChanged();
                      list.setSelection(0);
                      message.setText(
                          rows.isEmpty() ? "По запросу «" + q + "» ничего не найдено" : q);
                    }
                  });
            });
  }

  void close() {
    generation++;
    worker.shutdownNow();
  }

  private final BaseAdapter adapter =
      new BaseAdapter() {
        public int getCount() {
          return entries.size();
        }

        public Entry getItem(int i) {
          return entries.get(i);
        }

        public long getItemId(int i) {
          return i;
        }

        public View getView(int i, View old, ViewGroup parent) {
          Card card = old instanceof Card ? (Card) old : new Card();
          card.bind(getItem(i));
          return card;
        }
      };

  private final class Card extends LinearLayout {
    final ImageView cover;
    final TextView clock, name, by, avatar;
    final ImageButton more;
    Entry entry;

    Card() {
      super(a);
      setOrientation(VERTICAL);
      setPadding(0, 0, 0, a.d(12));
      FrameLayout thumb =
          new FrameLayout(a) {
            @Override
            protected void onMeasure(int w, int h) {
              int width = MeasureSpec.getSize(w);
              super.onMeasure(
                  w,
                  MeasureSpec.makeMeasureSpec(
                      Math.min(width * 9 / 16, a.d(330)), MeasureSpec.EXACTLY));
            }
          };
      thumb.setBackground(Looks.bg(a, Looks.TILE, 0));
      thumb.setClipToOutline(true);
      cover = new ImageView(a);
      cover.setScaleType(ImageView.ScaleType.CENTER_CROP);
      thumb.addView(cover, new FrameLayout.LayoutParams(-1, -1));
      clock = Looks.label(a, "", 12, Color.WHITE, true);
      clock.setBackground(Looks.bg(a, 0xd0181922, 5));
      clock.setPadding(a.d(5), a.d(2), a.d(5), a.d(2));
      FrameLayout.LayoutParams corner =
          new FrameLayout.LayoutParams(-2, -2, Gravity.BOTTOM | Gravity.RIGHT);
      corner.setMargins(0, 0, a.d(8), a.d(8));
      thumb.addView(clock, corner);
      addView(thumb, new LayoutParams(-1, -2));
      LinearLayout row = new LinearLayout(a);
      row.setGravity(Gravity.CENTER_VERTICAL);
      row.setPadding(a.d(12), a.d(5), 0, 0);
      addView(row);
      avatar = Looks.label(a, "", 16, Looks.TEXT, true);
      avatar.setGravity(Gravity.CENTER);
      avatar.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
      row.addView(avatar, new LayoutParams(a.d(36), a.d(36)));
      LinearLayout txt = new LinearLayout(a);
      txt.setOrientation(VERTICAL);
      txt.setPadding(a.d(12), a.d(6), a.d(4), a.d(4));
      row.addView(txt, new LayoutParams(0, -2, 1));
      name = Looks.label(a, "", 16, Looks.TEXT, true);
      name.setMaxLines(2);
      name.setEllipsize(TextUtils.TruncateAt.END);
      txt.addView(name);
      by = Looks.label(a, "", 14, Looks.MUTED, false);
      by.setPadding(0, a.d(3), 0, 0);
      txt.addView(by);
      more =
          Looks.button(a, "more", "Действия с видео", Looks.TEXT, 0, () -> a.homeMenu(entry.clip));
      more.setFocusable(false);
      row.addView(more, new LayoutParams(a.d(48), a.d(48)));
      setDescendantFocusability(FOCUS_BLOCK_DESCENDANTS);
      setOnClickListener(v -> a.play(entry.clip));
    }

    void bind(Entry value) {
      entry = value;
      name.setText(value.clip.title);
      String channel = value.channel == null ? "" : value.channel.trim();
      by.setText(channel);
      avatar.setText(channel.isEmpty() ? "•" : channel.substring(0, channel.offsetByCodePoints(0, 1)));
      avatar.setBackground(Looks.bg(a, Color.HSVToColor(new float[] {
          Math.floorMod(channel.hashCode(), 360), 0.48f, 0.41f}), 18));
      long sec = value.duration;
      clock.setVisibility(sec > 0 ? VISIBLE : GONE);
      clock.setText(
          sec >= 3600
              ? String.format(Locale.ROOT, "%d:%02d:%02d", sec / 3600, (sec / 60) % 60, sec % 60)
              : String.format(Locale.ROOT, "%d:%02d", sec / 60, sec % 60));
      a.info.image(value.clip.id, cover);
    }
  }
}
