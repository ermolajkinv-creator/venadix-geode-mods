package gmd.wintersnow.launcher;

import static org.junit.Assert.*;
import static org.robolectric.Shadows.shadowOf;

import android.app.*;
import android.content.*;
import android.content.pm.*;
import android.graphics.*;
import android.graphics.drawable.*;
import android.os.*;
import android.view.*;
import android.widget.*;

import org.junit.*;
import org.junit.runner.RunWith;
import org.robolectric.*;
import org.robolectric.android.controller.ActivityController;
import org.robolectric.annotation.*;
import org.robolectric.shadow.api.Shadow;
import org.robolectric.shadows.ShadowDialog;

import java.io.*;
import java.time.ZoneId;
import java.time.ZonedDateTime;
import java.util.ArrayList;
import java.util.concurrent.TimeUnit;

@RunWith(RobolectricTestRunner.class)
@Config(
        sdk = {28, 35},
        qualifiers = "ru-rRU-w412dp-h850dp-port-mdpi",
        shadows = LauncherTest.ExampleActivity.class)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public class LauncherTest {
    @Implements(LauncherActivityInfo.class)
    public static class ExampleActivity {
        ComponentName component;
        String label;
        Drawable icon;

        @Implementation
        public ComponentName getComponentName() {
            return component;
        }

        @Implementation
        public CharSequence getLabel() {
            return label;
        }

        @Implementation
        public UserHandle getUser() {
            return android.os.Process.myUserHandle();
        }

        @Implementation
        public Drawable getIcon(int density) {
            return icon;
        }

        @Implementation
        public Drawable getBadgedIcon(int density) {
            return icon;
        }
    }

    private ActivityController<HomeActivity> controller;
    private HomeActivity a;
    private View stage;
    private static final String[][] APPS = {
        {"com.samsung.android.dialer", "Телефон", "☎", "#86e4ac"},
        {"com.google.android.apps.messaging", "Сообщения", "●", "#a2ccff"},
        {"com.android.chrome", "Браузер", "◎", "#9ce0d4"},
        {"com.sec.android.app.camera", "Камера", "▣", "#cdc0f7"},
        {"com.sec.android.gallery3d", "Галерея", "✿", "#edbace"},
        {"com.google.android.youtube", "YouTube", "▶", "#ffb5a8"},
        {"com.google.android.apps.maps", "Карты", "➤", "#b2dfc0"},
        {"com.android.settings", "Настройки", "⚙", "#d4ccfa"},
        {"com.test.player", "Музыка", "♫", "#efd2a6"}
    };

    @Before
    public void setup() throws Exception {
        SystemClock.setCurrentTimeMillis(
                ZonedDateTime.of(2026, 11, 30, 9, 41, 0, 0, ZoneId.systemDefault())
                        .toInstant()
                        .toEpochMilli());
        Context ctx = RuntimeEnvironment.getApplication();
        LauncherApps launcher = ctx.getSystemService(LauncherApps.class);
        for (String[] data : APPS) {
            LauncherActivityInfo app = Shadow.newInstanceOf(LauncherActivityInfo.class);
            ExampleActivity fixture = Shadow.extract(app);
            fixture.component = new ComponentName(data[0], data[0] + ".Main");
            fixture.label = data[1];
            Bitmap image = Bitmap.createBitmap(72, 72, Bitmap.Config.ARGB_8888);
            Canvas canvas = new Canvas(image);
            Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
            paint.setColor(Color.parseColor(data[3]));
            canvas.drawRoundRect(2, 2, 70, 70, 23, 23, paint);
            paint.setColor(0xff173141);
            paint.setTextAlign(Paint.Align.CENTER);
            paint.setTextSize(43);
            canvas.drawText(data[2], 36, 36 - (paint.ascent() + paint.descent()) / 2, paint);
            fixture.icon = new BitmapDrawable(ctx.getResources(), image);
            shadowOf(launcher).addActivity(android.os.Process.myUserHandle(), app);
        }
        ctx.getSharedPreferences("winter", 0).edit().putBoolean("motion", false).commit();
        controller = Robolectric.buildActivity(HomeActivity.class).setup();
        a = controller.get();
        stage = ((ViewGroup) a.findViewById(android.R.id.content)).getChildAt(0);
        a.lib.query.submit(() -> {}).get(10, TimeUnit.SECONDS);
        idle();
        layout(412, 850);
        for (int i = 0; i < 60 && a.lib.waiting.size() > 0; i++) {
            Thread.sleep(8);
            idle();
        }
        layout(412, 850);
    }

    @After
    public void close() {
        if (controller != null) controller.pause().stop().destroy();
    }

    private void idle() {
        shadowOf(Looper.getMainLooper()).idle();
    }

    private void layout(int w, int h) {
        stage.measure(
                View.MeasureSpec.makeMeasureSpec(w, View.MeasureSpec.EXACTLY),
                View.MeasureSpec.makeMeasureSpec(h, View.MeasureSpec.EXACTLY));
        stage.layout(0, 0, w, h);
        idle();
    }

    private View desc(View v, String label) {
        if (label.contentEquals(v.getContentDescription() == null ? "" : v.getContentDescription()))
            return v;
        if (v instanceof ViewGroup)
            for (int i = 0; i < ((ViewGroup) v).getChildCount(); i++) {
                View result = desc(((ViewGroup) v).getChildAt(i), label);
                if (result != null) return result;
            }
        return null;
    }

    private <T extends View> T child(View v, Class<T> cls) {
        if (cls.isInstance(v)) return cls.cast(v);
        if (v instanceof ViewGroup)
            for (int i = 0; i < ((ViewGroup) v).getChildCount(); i++) {
                T result = child(((ViewGroup) v).getChildAt(i), cls);
                if (result != null) return result;
            }
        return null;
    }

    private void textTap(String title) {
        ArrayList<View> found = new ArrayList<>();
        ShadowDialog.getLatestDialog()
                .getWindow()
                .getDecorView()
                .findViewsWithText(found, title, View.FIND_VIEWS_WITH_TEXT);
        found.removeIf(view -> !(view instanceof android.widget.TextView)
                || !title.contentEquals(((android.widget.TextView)view).getText()));
        assertFalse(title, found.isEmpty());
        View v = found.get(0);
        while (!v.isClickable() && v.getParent() instanceof View) v = (View) v.getParent();
        assertTrue(v.performClick());
        idle();
    }

    private void swipe(int start, int end) {
        long time = SystemClock.uptimeMillis();
        for (int i = 0; i < 5; i++) {
            MotionEvent e =
                    MotionEvent.obtain(
                            time,
                            time + i * 15,
                            i == 0
                                    ? MotionEvent.ACTION_DOWN
                                    : i == 4 ? MotionEvent.ACTION_UP : MotionEvent.ACTION_MOVE,
                            165,
                            start + (end - start) * i / 4f,
                            0);
            stage.dispatchTouchEvent(e);
            e.recycle();
        }
        idle();
    }

    @Test
    public void searchSwipeBackAndHome() {
        assertEquals(9, a.lib.byKey.size());
        swipe(500, 350);
        GridView grid = child(stage, GridView.class);
        assertNotNull(grid);
        assertTrue(grid.isShown());
        child(stage, EditText.class).setText("брау");
        assertEquals(1, grid.getCount());
        child(stage, EditText.class).setText("absent");
        assertEquals(0, grid.getCount());
        child(stage, EditText.class).setText("google.android");
        assertEquals(3, grid.getCount());
        swipe(260, 430);
        assertFalse(grid.isShown());
        desc(stage, "Поиск приложений").performClick();
        assertTrue(grid.isShown());
        a.onBackPressed();
        assertFalse(grid.isShown());
        desc(stage, "Все приложения").performClick();
        a.onNewIntent(new Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_HOME));
        assertFalse(grid.isShown());
    }

    @Test
    public void pinEditOrderingAndSettings() {
        assertEquals(4, a.pins.dock.size());
        String key = a.pins.home.get(0);
        assertTrue(desc(stage, a.lib.byKey.get(key).label).performLongClick());
        textTap("Закрепить в доке");
        assertEquals(5, new Pins(a.prefs).dock.size());
        assertFalse(a.pins.toggle(true, a.pins.home.get(1), a.lib.byKey));
        assertTrue(a.pins.move(a.pins.dock, key, -1, a.lib.byKey));
        assertEquals(key, new Pins(a.prefs).dock.get(3));
        desc(stage, "Настройки лаунчера").performClick();
        textTap("Оформление");
        textTap("Ирис");
        assertEquals(1, a.prefs.getInt("palette", 0));
    }

    @Test
    public void dragPinsAcrossSurfacesAndPreserveFullDock() {
        String key = a.pins.home.get(1);
        String first = a.pins.dock.get(0);
        assertTrue(a.pins.place(a.pins.home, true, key, first, a.lib.byKey));
        assertFalse(a.pins.home.contains(key));
        assertEquals(key, new Pins(a.prefs).dock.get(0));
        String extra = a.pins.home.get(0);
        assertFalse(a.pins.place(a.pins.home, true, extra, null, a.lib.byKey));
        assertTrue(a.pins.home.contains(extra));
        assertTrue(a.pins.place(a.pins.dock, true, key, null, a.lib.byKey));
        assertEquals(key, a.pins.dock.get(4));
    }

    @Test
    public void themedIconsCanReturnToOriginalWhileRequestsArePending() throws Exception {
        Library.App app = a.lib.byKey.values().iterator().next();
        ImageView dst = new ImageView(a);
        a.lib.icon(app, dst, 0);
        awaitIcons();
        Bitmap original = ((BitmapDrawable) dst.getDrawable()).getBitmap();
        a.lib.icon(app, dst, Ink.TINT[0]);
        awaitIcons();
        Bitmap winter = ((BitmapDrawable) dst.getDrawable()).getBitmap();
        assertFalse(original.sameAs(winter));
        a.lib.icon(app, dst, Ink.TINT[1]);
        a.lib.icon(app, dst, 0);
        awaitIcons();
        assertTrue(original.sameAs(((BitmapDrawable) dst.getDrawable()).getBitmap()));
    }

    private void awaitIcons() throws Exception {
        for (int i = 0; i < 180 && !a.lib.waiting.isEmpty(); i++) {
            Thread.sleep(5);
            idle();
        }
        assertTrue(a.lib.waiting.isEmpty());
    }

    @Test
    public void canceledWidgetCanBeAddedAgain() {
        a.prefs.edit().putInt("pendingWidget", 17).commit();
        a.onActivityResult(Widgets.BIND, Activity.RESULT_CANCELED, null);
        assertEquals(-1, a.widgets.pending());
        assertTrue(a.widgets.ids.isEmpty());
    }

    @Test
    public void adaptiveDrawerAndPreview() throws Exception {
        String preview = System.getenv("WINTER_LAUNCHER_PREVIEW");
        if (preview != null && Build.VERSION.SDK_INT == 35) {
            Bitmap bmp = Bitmap.createBitmap(412, 850, Bitmap.Config.ARGB_8888);
            stage.draw(new Canvas(bmp));
            try (OutputStream out = new FileOutputStream(preview)) {
                assertTrue(bmp.compress(Bitmap.CompressFormat.PNG, 100, out));
            }
        }
        desc(stage, "Все приложения").performClick();
        layout(412, 850);
        assertEquals(4, child(stage, GridView.class).getNumColumns());
        RuntimeEnvironment.setQualifiers("ru-rRU-w784dp-h820dp-port-mdpi");
        controller.configurationChange();
        a = controller.get();
        stage = ((ViewGroup) a.findViewById(android.R.id.content)).getChildAt(0);
        a.lib.query.submit(() -> {}).get(10, TimeUnit.SECONDS);
        idle();
        layout(784, 820);
        layout(784, 820);
        GridView wide = child(stage, GridView.class);
        assertTrue(wide.isShown());
        // Measure the exact inner-screen space the WindowManager gives the grid.
        wide.measure(
                View.MeasureSpec.makeMeasureSpec(760, View.MeasureSpec.EXACTLY),
                View.MeasureSpec.makeMeasureSpec(690, View.MeasureSpec.EXACTLY));
        assertEquals(7, wide.getNumColumns());
    }
}
