package gmd.wintersnow.tube;

import static org.junit.Assert.*;
import static org.robolectric.Shadows.shadowOf;

import android.app.*;
import android.content.*;
import android.graphics.*;
import android.net.Uri;
import android.os.*;
import android.view.*;
import android.webkit.*;
import android.widget.*;
import com.google.android.material.navigationrail.NavigationRailView;
import java.io.*;
import java.util.ArrayList;
import org.junit.*;
import org.junit.runner.RunWith;
import org.robolectric.*;
import org.robolectric.android.controller.ActivityController;
import org.robolectric.annotation.*;
import org.robolectric.shadows.ShadowDialog;

@RunWith(RobolectricTestRunner.class)
@Config(
    sdk = {28, 35},
    qualifiers = "ru-rRU-w412dp-h850dp-port-mdpi")
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public class TubeTest {
  static final String A = "UzX8yTTFZC0", B = "AB23c4DEf_9";
  ActivityController<TubeActivity> ctrl;
  TubeActivity a;

  @After
  public void close() {
    if (ctrl != null) ctrl.pause().stop().destroy();
  }

  void start(Intent intent) {
    ctrl = Robolectric.buildActivity(TubeActivity.class, intent).setup();
    a = ctrl.get();
  }

  void start() {
    start(new Intent(Intent.ACTION_MAIN));
  }

  static void clickText(View base, String s) {
    ArrayList<View> found = new ArrayList<>();
    base.findViewsWithText(found, s, View.FIND_VIEWS_WITH_TEXT);
    assertFalse(s, found.isEmpty());
    View v = found.get(0);
    while (!v.isClickable() && v.getParent() instanceof View) v = (View) v.getParent();
    assertTrue(s, v.isClickable());
    v.performClick();
  }

  static void sheetAction(String title) {
    clickText(ShadowDialog.getLatestDialog().getWindow().getDecorView(), title);
  }

  static <T extends View> T child(View v, Class<T> cls) {
    if (cls.isInstance(v)) return cls.cast(v);
    if (v instanceof ViewGroup) {
      ViewGroup set = (ViewGroup) v;
      for (int i = 0; i < set.getChildCount(); i++) {
        T result = child(set.getChildAt(i), cls);
        if (result != null) return result;
      }
    }
    return null;
  }

  View base() {
    return a.findViewById(android.R.id.content);
  }

  static View desc(View v, String label) {
    if (label.equals(v.getContentDescription())) return v;
    if (v instanceof ViewGroup)
      for (int i = 0; i < ((ViewGroup) v).getChildCount(); i++) {
        View r = desc(((ViewGroup) v).getChildAt(i), label);
        if (r != null) return r;
      }
    return null;
  }

  @Test
  public void normalizesYoutubeLinksAndPreservesTime() {
    Videos.Clip clip = Videos.shared("Посмотри ролик https://youtu.be/" + A + "?t=1m4s.");
    assertEquals(A, clip.id);
    assertEquals(64, clip.start);
    assertEquals(B, Videos.parse("https://www.youtube.com/shorts/" + B).id);
    assertNull(Videos.parse("https://www.youtube.com.invalid/watch?v=" + A));
    assertNull(Videos.parse("https://m.youtube.com@bad.invalid/watch?v=" + A));
    assertNull(Videos.parse("file:///watch?v=" + A));
    assertNull(Videos.parse("https://m.youtube.com/watch?v=wrong"));
  }

  @Test
  public void sharedClipSavedAndRestored() {
    start(
        new Intent(Intent.ACTION_SEND)
            .setType("text/plain")
            .putExtra(Intent.EXTRA_TEXT, "https://youtu.be/" + A));
    sheetAction("Сохранить");
    assertEquals(A, new Videos(a.pref).saved.get(0).id);
    a.onNewIntent(
        new Intent(Intent.ACTION_SEND)
            .setType("text/plain")
            .putExtra(Intent.EXTRA_TEXT, "https://youtu.be/" + A));
    sheetAction("Сохранить");
    assertEquals(1, a.videos.saved.size());
  }

  @Test
  public void manualAndEndedAdvanceUseSameQueue() {
    start();
    Videos.Clip c = new Videos.Clip(A, "Первое", 0), next = new Videos.Clip(B, "Второе", 15);
    a.videos.add(a.videos.queue, c);
    a.videos.add(a.videos.queue, next);
    a.playQueue(c);
    assertEquals(A, a.playing);
    desc(base(), "Следующее видео").performClick();
    assertEquals(B, a.playing);
    assertEquals(next.url(), shadowOf(a.player.web).getLastLoadedUrl());
    assertEquals(1, new Videos(a.pref).queue.size());
    a.advance();
    assertNull(a.playing);
    assertTrue(a.videos.queue.isEmpty());
  }

  @Test
  public void searchSettingsAndRetry() {
    start();
    desc(base(), "Искать видео").performClick();
    EditText ed = child(ShadowDialog.getLatestDialog().getWindow().getDecorView(), EditText.class);
    ed.setText("geometry dash зима");
    sheetAction("Найти");
    assertEquals("geometry dash зима", a.home.query);
    assertTrue(a.home.isShown());
    assertFalse(a.player.web.isShown());
    desc(base(), "Настройки").performClick();
    sheetAction("Сирень");
    sheetAction("Скорость видео");
    sheetAction("2×");
    assertEquals(6, a.rateIndex());
    sheetAction("Скрывать подборки Shorts");
    assertEquals(1, a.pref.getInt("palette", 0));
    assertTrue(a.pref.getBoolean("shorts", false));
    ShadowDialog.getLatestDialog().dismiss();
    a.openSite(Videos.search("geometry dash зима"));
    a.errorPage();
    clickText(base(), "Повторить");
    assertEquals(Videos.search("geometry dash зима"), shadowOf(a.player.web).getLastLoadedUrl());
  }

  @Test
  public void fullscreenBackAndCollection() {
    start();
    final boolean[] hidden = {false};
    View film = new View(a);
    a.full(film, () -> hidden[0] = true);
    assertNotNull(film.getParent());
    a.onBackPressed();
    assertTrue(hidden[0]);
    assertNull(film.getParent());
    a.switchTab(TubeActivity.QUEUE, false);
    assertFalse(a.player.web.isShown());
    a.onBackPressed();
    assertTrue(a.home.isShown());
  }

  @Test
  public void downloadFromPlayerSelectsAnMp4Document() {
    start();
    a.play(new Videos.Clip(A, "Тест / 1", 0));
    desc(base(), "Скачать").performClick();
    sheetAction("Скачать MP4");
    Intent picker = shadowOf(a).getNextStartedActivityForResult().intent;
    assertEquals(Intent.ACTION_CREATE_DOCUMENT, picker.getAction());
    assertEquals("video/mp4", picker.getType());
    assertEquals("Тест   1.mp4", picker.getStringExtra(Intent.EXTRA_TITLE));
    a.onActivityResult(714, Activity.RESULT_CANCELED, null);
    assertNull(shadowOf(a).getNextStartedService());
  }

  @Test
  public void shareOffersAudioDocument() {
    start(new Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, "https://youtu.be/" + A));
    sheetAction("Скачать аудио M4A");
    Intent picker = shadowOf(a).getNextStartedActivityForResult().intent;
    assertEquals("audio/mp4", picker.getType());
    assertTrue(picker.getStringExtra(Intent.EXTRA_TITLE).endsWith(".m4a"));
  }

  @Test
  public void homeNavigationOpensShortsSubscriptionsAndLibrary() {
    start();
    com.google.android.material.navigation.NavigationBarView bar =
        child(base(), com.google.android.material.navigation.NavigationBarView.class);
    bar.setSelectedItemId(TubeActivity.SHORTS);
    assertEquals(Videos.HOME + "shorts/", shadowOf(a.player.web).getLastLoadedUrl());
    bar.setSelectedItemId(TubeActivity.SUBS);
    assertEquals(Videos.HOME + "feed/subscriptions", shadowOf(a.player.web).getLastLoadedUrl());
    bar.setSelectedItemId(TubeActivity.SAVED);
    clickText(base(), "Очередь");
    assertTrue(desc(base(), "Добавить ссылку").isShown());
    bar.setSelectedItemId(TubeActivity.FEED);
    assertTrue(a.home.isShown());
  }

  @Test
  public void bottomTabsReserveSpaceBetweenIconsAndLabels() {
    start();
    com.google.android.material.bottomnavigation.BottomNavigationView nav =
        child(base(), com.google.android.material.bottomnavigation.BottomNavigationView.class);
    androidx.core.view.WindowInsetsCompat bars = new androidx.core.view.WindowInsetsCompat.Builder()
        .setInsets(androidx.core.view.WindowInsetsCompat.Type.navigationBars(),
            androidx.core.graphics.Insets.of(0, 0, 0, 28)).build();
    androidx.core.view.ViewCompat.dispatchApplyWindowInsets(nav, bars);
    assertEquals(0, nav.getPaddingBottom());
    int w = View.MeasureSpec.makeMeasureSpec(412, View.MeasureSpec.EXACTLY);
    int h = View.MeasureSpec.makeMeasureSpec(nav.getLayoutParams().height, View.MeasureSpec.EXACTLY);
    nav.measure(w, h);
    nav.layout(0, 0, 412, nav.getMeasuredHeight());
    for (int i = 0; i < nav.getMenu().size(); i++) {
      View tab = nav.findViewById(nav.getMenu().getItem(i).getItemId());
      ImageView icon = child(tab, ImageView.class);
      int[] iconPos = new int[2];
      icon.getLocationInWindow(iconPos);
      ArrayList<View> labels = new ArrayList<>();
      tab.findViewsWithText(labels, nav.getMenu().getItem(i).getTitle(), View.FIND_VIEWS_WITH_TEXT);
      TextView label = null;
      for (View candidate : labels)
        if (candidate instanceof TextView && candidate.isShown()) label = (TextView) candidate;
      assertNotNull(label);
      int[] labelPos = new int[2];
      label.getLocationInWindow(labelPos);
      assertTrue("Icon overlaps " + label.getText(), iconPos[1] + icon.getHeight() <= labelPos[1]);
    }
  }

  @Test
  public void documentPickerSurvivesRecreation() {
    start();
    a.download(new Videos.Clip(A, "Зимний ролик", 0), true);
    ctrl.recreate();
    a = ctrl.get();
    Uri dest = Uri.parse("content://documents/movies/winter");
    a.onActivityResult(714, Activity.RESULT_OK, new Intent().setData(dest));
    Intent job = shadowOf(a).getNextStartedService();
    assertNotNull(job);
    assertEquals(dest, job.getData());
    assertEquals(A, Videos.parse(job.getStringExtra("url")).id);
    assertEquals("Зимний ролик", job.getStringExtra("title"));
    assertTrue(job.getBooleanExtra("audioOnly", false));
  }

  @Test
  @Config(qualifiers = "ru-rRU-w760dp-h740dp-port-mdpi")
  public void unfoldedUsesRail() {
    start();
    assertNotNull(child(base(), NavigationRailView.class));
  }

  @Test
  public void offlineQueueScreenPreview() throws Exception {
    start();
    a.switchTab(TubeActivity.QUEUE, false);
    View stage = ((ViewGroup) base()).getChildAt(0);
    stage.measure(
        View.MeasureSpec.makeMeasureSpec(412, View.MeasureSpec.EXACTLY),
        View.MeasureSpec.makeMeasureSpec(850, View.MeasureSpec.EXACTLY));
    stage.layout(0, 0, 412, 850);
    shadowOf(Looper.getMainLooper()).idleFor(java.time.Duration.ofMillis(500));
    assertTrue(desc(base(), "Добавить ссылку").isShown());
    String file = System.getenv("WINTER_TUBE_PREVIEW");
    if (Build.VERSION.SDK_INT == 35 && file != null) {
      Bitmap bmp = Bitmap.createBitmap(412, 850, Bitmap.Config.ARGB_8888);
      stage.draw(new Canvas(bmp));
      try (OutputStream out = new FileOutputStream(file)) {
        assertTrue(bmp.compress(Bitmap.CompressFormat.PNG, 100, out));
      }
    }
  }
}
