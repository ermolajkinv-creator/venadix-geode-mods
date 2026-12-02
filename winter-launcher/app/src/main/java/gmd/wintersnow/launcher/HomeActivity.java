package gmd.wintersnow.launcher;

import gmd.wintersnow.integration.WinterIntegration;
import android.animation.ValueAnimator;
import android.app.*;
import android.app.role.RoleManager;
import android.appwidget.AppWidgetProviderInfo;
import android.content.*;
import android.graphics.*;
import android.net.Uri;
import android.os.*;
import android.provider.*;
import android.text.*;
import android.view.*;
import android.view.animation.PathInterpolator;
import android.view.inputmethod.*;
import android.widget.*;

import com.google.android.material.bottomsheet.*;
import com.google.android.material.materialswitch.MaterialSwitch;

import java.util.*;

public final class HomeActivity extends Activity {
    SharedPreferences prefs;
    Library lib;
    Pins pins;
    Widgets widgets;
    private Stage root;
    private Cell heldCell;

    private static final class Carry {
        final String key;
        final ArrayList<String> source;

        Carry(String key, ArrayList<String> source) {
            this.key = key;
            this.source = source;
        }
    }

    private Scenery sky;
    private FrameLayout content;
    private LinearLayout home, drawer, widgetBox, dock;
    private ScrollView homeScroll;
    private GridView grid;
    private AppAdapter adapter;
    private EditText search;
    private TextView noApps, count;
    private View clear;
    private BottomSheetDialog sheet;
    private LinearLayout sheetBody;
    private boolean open, ready, stoppedOnce, restoredOpen;
    private String restoredQuery = "";
    private int palette, accent, columns, previousWidth, lastPadL, lastPadT, lastPadR, lastPadB;
    private int transition;
    private final PathInterpolator ease = new PathInterpolator(.18f, .82f, .24f, 1f);
    private final Runnable reflow = this::renderHome;

    @Override
    public void onCreate(Bundle b) {
        super.onCreate(b);
        Ink.palette(this);
        prefs = getSharedPreferences("winter", MODE_PRIVATE);
        palette = Math.max(0, Math.min(2, prefs.getInt("palette", 0)));
        accent = integrationAccent(palette);
        pins = new Pins(prefs);
        widgets = new Widgets(this);
        lib = new Library(this, this::libraryChanged);
        if (b != null) {
            restoredOpen = b.getBoolean("drawer");
            restoredQuery = b.getString("query", "");
        }
        Window win = getWindow();
        win.getDecorView()
                .setSystemUiVisibility(
                        View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                                | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                                | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
        if (Build.VERSION.SDK_INT >= 29) {
            win.setNavigationBarContrastEnforced(false);
            win.setStatusBarContrastEnforced(false);
        }
        root = new Stage();
        sky = new Scenery(this);
        root.addView(sky, new FrameLayout.LayoutParams(-1, -1));
        sky.look(palette, prefs.getBoolean("wallpaper", false));
        content = new FrameLayout(this);
        root.addView(content, new FrameLayout.LayoutParams(-1, -1));
        home = vertical();
        content.addView(home, new FrameLayout.LayoutParams(-1, -1));
        root.setOnApplyWindowInsetsListener(
                (v, in) -> {
                    int l, t, r, bot;
                    if (Build.VERSION.SDK_INT >= 30) {
                        android.graphics.Insets s =
                                in.getInsets(
                                        WindowInsets.Type.systemBars()
                                                | WindowInsets.Type.displayCutout()
                                                | WindowInsets.Type.ime());
                        l = s.left;
                        t = s.top;
                        r = s.right;
                        bot = s.bottom;
                    } else {
                        l = in.getSystemWindowInsetLeft();
                        t = in.getSystemWindowInsetTop();
                        r = in.getSystemWindowInsetRight();
                        bot = in.getSystemWindowInsetBottom();
                    }
                    if (l != lastPadL || r != lastPadR || t != lastPadT || bot != lastPadB) {
                        lastPadL = l;
                        lastPadT = t;
                        lastPadR = r;
                        lastPadB = bot;
                        content.setPadding(l, t, r, bot);
                    }
                    return in;
                });
        root.addOnLayoutChangeListener(
                (v, l, t, r, bottom, ol, ot, or, ob) -> {
                    if (r - l != previousWidth) {
                        previousWidth = r - l;
                        root.removeCallbacks(reflow);
                        root.post(reflow);
                    }
                });
        setContentView(root);
        root.requestApplyInsets();
        renderHome();
        lib.start();
        if (restoredOpen) {
            showDrawer(false);
            search.setText(restoredQuery);
        }
    }

    void libraryChanged() {
        if (isDestroyed()) return;
        ready = true;
        pins.seed(lib.byKey.values(), android.os.Process.myUserHandle());
        renderHome();
        if (adapter != null) filter();
    }

    @Override
    protected void onStart() {
        super.onStart();
        widgets.start();
        if (stoppedOnce) lib.load();
    }

    @Override
    protected void onStop() {
        stoppedOnce = true;
        widgets.stop();
        super.onStop();
    }

    @Override
    protected void onDestroy() {
        root.removeCallbacks(reflow);
        if (sheet != null) sheet.dismiss();
        lib.close();
        super.onDestroy();
    }

    @Override
    protected void onSaveInstanceState(Bundle b) {
        super.onSaveInstanceState(b);
        b.putBoolean("drawer", open);
        if (search != null) b.putString("query", search.getText().toString());
    }

    @Override
    protected void onNewIntent(Intent i) {
        super.onNewIntent(i);
        setIntent(i);
        if (Intent.ACTION_MAIN.equals(i.getAction())) {
            if (sheet != null) sheet.dismiss();
            closeDrawer(false);
            if (homeScroll != null) homeScroll.scrollTo(0, 0);
        }
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request == Widgets.BIND || request == Widgets.CONFIGURE)
            widgets.result(request, result, data);
    }

    @Override
    public void onBackPressed() {
        if (open) {
            closeDrawer(true);
            return;
        }
        if (!isHome()) super.onBackPressed();
    }

    void message(String s) {
        Toast.makeText(this, s, Toast.LENGTH_SHORT).show();
    }

    int d(float n) {
        return Ink.dp(this, n);
    }

    private int widthDp() {
        return Math.round(
                (root.getWidth() > 0
                                ? root.getWidth() - lastPadL - lastPadR
                                : getResources().getDisplayMetrics().widthPixels)
                        / getResources().getDisplayMetrics().density);
    }

    private int appColumns(int width) {
        int wanted = prefs.getInt("grid", 0);
        return Math.max(
                2,
                Math.min(
                        wanted == 0 ? (width >= 650 ? 7 : width >= 490 ? 6 : 4) : wanted,
                        Math.max(2, (width - 28) / 62)));
    }

    private LinearLayout vertical() {
        LinearLayout l = new LinearLayout(this);
        l.setOrientation(LinearLayout.VERTICAL);
        return l;
    }

    private LinearLayout row() {
        LinearLayout l = new LinearLayout(this);
        l.setGravity(Gravity.CENTER_VERTICAL);
        return l;
    }

    private LinearLayout.LayoutParams lp(int w, int h) {
        return new LinearLayout.LayoutParams(w < 0 ? w : d(w), h < 0 ? h : d(h));
    }

    private void pad(View v, int l, int t, int r, int b) {
        v.setPadding(d(l), d(t), d(r), d(b));
    }

    private FrameLayout button(
            String glyph, String title, int foreground, int bg, int radius, Runnable fn) {
        FrameLayout f = new FrameLayout(this);
        f.setBackground(Ink.tap(Ink.bg(this, bg, radius)));
        f.setContentDescription(title);
        f.setFocusable(true);
        f.setOnClickListener(v -> fn.run());
        f.addView(
                new Ink.Symbol(this, glyph, foreground, 23), new FrameLayout.LayoutParams(-1, -1));
        return f;
    }

    void renderHome() {
        if (home == null) return;
        int old = homeScroll == null ? 0 : homeScroll.getScrollY();
        home.removeAllViews();
        int width = widthDp();
        columns = Math.min(8, Math.max(3, (Math.min(width, 760) - 26) / 77));
        homeScroll = new ScrollView(this);
        homeScroll.setVerticalScrollBarEnabled(false);
        homeScroll.setFillViewport(true);
        homeScroll.setClipToPadding(false);
        home.addView(homeScroll, new LinearLayout.LayoutParams(-1, 0, 1));
        LinearLayout page = vertical();
        page.setGravity(Gravity.CENTER_HORIZONTAL);
        dropTarget(page, false);
        homeScroll.addView(page, new ScrollView.LayoutParams(-1, -2));
        int shelfWidth = Math.min(width - 20, 760);
        int side = width >= 600 ? 30 : 20;
        LinearLayout head = row();
        pad(head, side, 8, side, 0);
        page.addView(head, new LinearLayout.LayoutParams(d(shelfWidth), -2));
        TextClock date = new TextClock(this);
        date.setTextColor(Ink.PAPER);
        date.setTextSize(15);
        date.setFormat12Hour("EEEE, d MMMM");
        date.setFormat24Hour("EEEE, d MMMM");
        date.setContentDescription(null);
        date.setOnClickListener(
                v ->
                        launchIntent(
                                new Intent(
                                        Intent.ACTION_VIEW,
                                        Uri.parse(
                                                "content://com.android.calendar/time/"
                                                        + System.currentTimeMillis()))));
        head.addView(date, new LinearLayout.LayoutParams(0, d(48), 1));
        date.setGravity(Gravity.CENTER_VERTICAL);
        head.addView(
                button(
                        "search",
                        "Поиск приложений",
                        Ink.PAPER,
                        0x76527677,
                        24,
                        () -> showDrawer(true)),
                lp(48, 48));
        View gap = new View(this);
        head.addView(gap, lp(7, 1));
        head.addView(
                button("settings", "Настройки лаунчера", Ink.PAPER, 0x76527677, 18, this::settings),
                lp(48, 48));
        TextClock clock = new TextClock(this);
        clock.setFormat12Hour("h:mm");
        clock.setFormat24Hour("HH:mm");
        clock.setTextSize(Math.min(112, Math.max(76, shelfWidth / 4.2f)));
        clock.setIncludeFontPadding(false);
        clock.setTextColor(Ink.PAPER);
        Ink.headline(clock, 640);
        clock.setGravity(Gravity.START);
        clock.setSingleLine(true);
        clock.setOnClickListener(v -> launchIntent(new Intent(AlarmClock.ACTION_SHOW_ALARMS)));
        pad(clock, side, 0, side, 2);
        page.addView(clock, new LinearLayout.LayoutParams(d(shelfWidth), -2));
        widgetBox = vertical();
        pad(widgetBox, side, 4, side, 0);
        page.addView(widgetBox, new LinearLayout.LayoutParams(d(shelfWidth), -2));
        for (int id : widgets.ids) widgets.mount(id, widgetBox);
        View space = new View(this);
        space.setContentDescription("Настройки рабочего стола");
        space.setOnLongClickListener(
                v -> {
                    settings();
                    return true;
                });
        page.addView(space, new LinearLayout.LayoutParams(-1, d(16), 1));
        ArrayList<Library.App> fav = resolve(pins.home);
        boolean labels = prefs.getBoolean("labels", true);
        for (int offset = 0; offset < fav.size(); offset += columns) {
            LinearLayout shelf = row();
            shelf.setGravity(Gravity.START);
            pad(shelf, 4, 0, 4, 0);
            page.addView(shelf, new LinearLayout.LayoutParams(d(shelfWidth), -2));
            for (int j = 0; j < Math.min(fav.size(), columns); j++) {
                if (offset + j < fav.size()) {
                    Cell cell = new Cell(labels, false);
                    cell.bind(fav.get(offset + j));
                    shelf.addView(cell, new LinearLayout.LayoutParams(0, d(labels ? 80 : 60), 1));
                } else shelf.addView(new View(this), new LinearLayout.LayoutParams(0, 1, 1));
            }
        }
        // Keep the dock within thumb reach on both displays.
        dock = row();
        dock.setGravity(Gravity.CENTER);
        dropTarget(dock, true);
        dock.setBackground(Ink.border(this, 0xec263b42, 34, 0x607a9898));
        pad(dock, 6, 4, 6, 4);
        ArrayList<Library.App> pinned = resolve(pins.dock);
        int dockWidth = Math.min(width - 28, Math.max(190, (pinned.size() + 1) * 64 + 12));
        LinearLayout.LayoutParams dp = new LinearLayout.LayoutParams(d(dockWidth), d(66));
        dp.gravity = Gravity.CENTER_HORIZONTAL;
        dp.topMargin = d(9);
        dp.bottomMargin = d(9);
        home.addView(dock, dp);
        for (Library.App a : pinned) {
            Cell c = new Cell(false, true);
            c.bind(a);
            dock.addView(c, new LinearLayout.LayoutParams(0, -1, 1));
        }
        FrameLayout slot = new FrameLayout(this);
        dock.addView(slot, new LinearLayout.LayoutParams(0, -1, 1));
        FrameLayout apps =
                button("apps", "Все приложения", 0xff163332, accent, 23, () -> showDrawer(false));
        apps.setBackground(Ink.tap(new Ink.Flower(accent)));
        apps.setOnLongClickListener(
                v -> {
                    showDrawer(true);
                    return true;
                });
        slot.addView(
                apps,
                new FrameLayout.LayoutParams(
                        d(Math.min(48, (dockWidth - 12) / (1 + pinned.size()))),
                        d(48),
                        Gravity.CENTER));
        if (old > 0) {
            ScrollView sc = homeScroll;
            sc.post(() -> sc.scrollTo(0, old));
        }
    }

    private ArrayList<Library.App> resolve(List<String> list) {
        ArrayList<Library.App> values = new ArrayList<>();
        for (String key : list) {
            Library.App a = lib.byKey.get(key);
            if (a != null) values.add(a);
        }
        return values;
    }

    private void dropTarget(LinearLayout surface, boolean inDock) {
        surface.setOnDragListener(
                (v, e) -> {
                    if (!(e.getLocalState() instanceof Carry)) return false;
                    Carry carry = (Carry) e.getLocalState();
                    switch (e.getAction()) {
                        case DragEvent.ACTION_DRAG_ENTERED:
                            if (inDock)
                                surface.setBackground(Ink.border(this, Ink.TILE, 34, accent));
                            break;
                        case DragEvent.ACTION_DRAG_EXITED:
                        case DragEvent.ACTION_DRAG_ENDED:
                            if (inDock)
                                surface.setBackground(Ink.border(this, 0xec263b42, 34, 0x607a9898));
                            break;
                        case DragEvent.ACTION_DROP:
                            String before =
                                    insertionAnchor(surface, inDock, e.getX(), e.getY(), carry.key);
                            if (pins.place(carry.source, inDock, carry.key, before, lib.byKey))
                                surface.post(this::renderHome);
                            else
                                message(
                                        inDock
                                                ? "Док заполнен. Освободи одно место."
                                                : "Рабочий стол заполнен.");
                            break;
                    }
                    return true;
                });
    }

    private String insertionAnchor(
            LinearLayout surface, boolean inDock, float x, float y, String moving) {
        if (inDock) return nextIcon(surface, x, moving);
        for (int i = 0; i < surface.getChildCount(); i++) {
            View v = surface.getChildAt(i);
            if (v instanceof LinearLayout && y >= v.getTop() && y < v.getBottom()) {
                LinearLayout row = (LinearLayout) v;
                if (row.getChildCount() == 0 || !(row.getChildAt(0) instanceof Cell)) continue;
                String next = nextIcon(row, x - row.getLeft(), moving);
                if (next != null) return next;
                if (i + 1 < surface.getChildCount()
                        && surface.getChildAt(i + 1) instanceof LinearLayout)
                    return nextIcon((LinearLayout) surface.getChildAt(i + 1), -1, moving);
            }
        }
        return null;
    }

    private String nextIcon(LinearLayout row, float x, String moving) {
        for (int i = 0; i < row.getChildCount(); i++) {
            View child = row.getChildAt(i);
            if (child instanceof Cell && x < (child.getRight() + child.getLeft()) / 2f) {
                Library.App hovered = ((Cell) child).app;
                if (hovered != null && !moving.equals(hovered.key)) return hovered.key;
            }
        }
        return null;
    }

    private final class Cell extends LinearLayout {
        final ImageView icon;
        final TextView name;
        Library.App app;
        final boolean inDock;
        boolean touching;
        float startX, startY;

        Cell(boolean labels, boolean inDock) {
            super(HomeActivity.this);
            this.inDock = inDock;
            setOrientation(VERTICAL);
            setGravity(Gravity.CENTER);
            setFocusable(true);
            setBackground(Ink.tap(Ink.bg(HomeActivity.this, 0, 16)));
            icon = new ImageView(HomeActivity.this);
            icon.setScaleType(ImageView.ScaleType.FIT_CENTER);
            int size = inDock ? 39 : 45;
            addView(icon, lp(size, size));
            name = Ink.label(HomeActivity.this, "", 12, Ink.PAPER, false);
            name.setGravity(Gravity.CENTER);
            name.setMaxLines(1);
            name.setEllipsize(TextUtils.TruncateAt.END);
            name.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
            if (labels) {
                LayoutParams p = new LayoutParams(-1, -2);
                p.topMargin = d(5);
                addView(name, p);
            }
            setOnClickListener(
                    v -> {
                        if (app != null) launch(app);
                    });
            setOnLongClickListener(
                    v -> {
                        if (app == null) return false;
                        if (touching) {
                            heldCell = this;
                            getParent().requestDisallowInterceptTouchEvent(true);
                            setPressed(true);
                        } else actions(app);
                        return true;
                    });
        }

        @Override
        public boolean onTouchEvent(MotionEvent event) {
            switch (event.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    touching = true;
                    startX = event.getX();
                    startY = event.getY();
                    break;
                case MotionEvent.ACTION_MOVE:
                    if (heldCell == this
                            && Math.hypot(event.getX() - startX, event.getY() - startY)
                                    > ViewConfiguration.get(getContext()).getScaledTouchSlop()) {
                        Carry data =
                                new Carry(app.key, open ? null : inDock ? pins.dock : pins.home);
                        if (startDragAndDrop(
                                ClipData.newPlainText("", ""),
                                new DragShadowBuilder(icon),
                                data,
                                0)) {
                            heldCell = null;
                            touching = false;
                            setPressed(false);
                            if (open) closeDrawer(false);
                            return true;
                        }
                    }
                    break;
                case MotionEvent.ACTION_UP:
                    touching = false;
                    if (heldCell == this) {
                        heldCell = null;
                        super.onTouchEvent(event);
                        setPressed(false);
                        actions(app);
                        return true;
                    }
                    break;
                case MotionEvent.ACTION_CANCEL:
                    touching = false;
                    if (heldCell == this) heldCell = null;
                    break;
            }
            return super.onTouchEvent(event);
        }

        void bind(Library.App a) {
            app = a;
            name.setText(a.label);
            setContentDescription(a.label);
            lib.icon(a, icon, prefs.getBoolean("themed-icons", false) ? accent : 0);
        }
    }

    private void launch(Library.App app) {
        try {
            lib.launcher.startMainActivity(
                    app.info.getComponentName(), app.info.getUser(), null, null);
        } catch (RuntimeException e) {
            message("Приложение сейчас недоступно");
            lib.schedule();
            return;
        }
        if (open) closeDrawer(false);
    }

    private void launchIntent(Intent i) {
        try {
            startActivity(i);
        } catch (ActivityNotFoundException | SecurityException e) {
            message("На устройстве нет приложения для этого действия");
        }
    }

    private void showDrawer(boolean keyboard) {
        if (sheet != null) sheet.dismiss();
        if (!open) {
            transition++;
            open = true;
            if (drawer == null) buildDrawer();
            drawer.animate().cancel();
            drawer.setVisibility(View.VISIBLE);
            home.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
            filter();
            grid.setSelection(0);
            int ms = motion(185);
            drawer.setTranslationY(ms == 0 ? 0 : d(64));
            drawer.setAlpha(ms == 0 ? 1 : 0f);
            if (ms > 0)
                drawer.animate()
                        .translationY(0)
                        .alpha(1)
                        .setInterpolator(ease)
                        .setDuration(ms)
                        .start();
            drawer.requestFocus();
        }
        if (keyboard) {
            search.requestFocus();
            search.post(
                    () -> {
                        if (open)
                            getSystemService(InputMethodManager.class)
                                    .showSoftInput(search, InputMethodManager.SHOW_IMPLICIT);
                    });
        }
    }

    private int motion(int normal) {
        return ValueAnimator.areAnimatorsEnabled() && prefs.getBoolean("motion", true) ? normal : 0;
    }

    private void closeDrawer(boolean animate) {
        if (drawer == null) return;
        open = false;
        int token = ++transition;
        drawer.animate().cancel();
        getSystemService(InputMethodManager.class)
                .hideSoftInputFromWindow(search.getWindowToken(), 0);
        search.clearFocus();
        home.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_AUTO);
        Runnable finish =
                () -> {
                    if (token == transition) {
                        drawer.setVisibility(View.GONE);
                        drawer.setTranslationY(0);
                        drawer.setAlpha(1);
                        search.setText("");
                    }
                };
        int ms = animate ? motion(130) : 0;
        if (ms > 0)
            drawer.animate()
                    .translationY(d(50))
                    .alpha(0)
                    .setDuration(ms)
                    .setInterpolator(ease)
                    .withEndAction(finish)
                    .start();
        else finish.run();
    }

    private void buildDrawer() {
        drawer = vertical();
        drawer.setFocusableInTouchMode(true);
        drawer.setElevation(d(2));
        drawer.setBackground(Ink.bg(this, Ink.PANEL, 28));
        pad(drawer, 12, 10, 12, 0);
        content.addView(drawer, new FrameLayout.LayoutParams(-1, -1));
        LinearLayout header = row();
        pad(header, 4, 0, 4, 0);
        drawer.addView(header, lp(-1, 60));
        TextView title = Ink.label(this, "Приложения", 34, Ink.PAPER, true);
        Ink.headline(title, 650);
        header.addView(title, new LinearLayout.LayoutParams(0, -2, 1));
        count = Ink.label(this, "", 14, accent, true);
        pad(count, 6, 0, 10, 0);
        header.addView(count);
        header.addView(
                button("close", "Закрыть список", Ink.PAPER, Ink.TILE, 24, () -> closeDrawer(true)),
                lp(48, 48));
        LinearLayout box = row();
        box.setBackground(Ink.bg(this, Ink.TILE, 27));
        pad(box, 12, 0, 4, 0);
        LinearLayout.LayoutParams field = lp(-1, 54);
        field.topMargin = d(6);
        field.bottomMargin = d(10);
        drawer.addView(box, field);
        box.addView(new Ink.Symbol(this, "search", accent, 22), lp(30, 40));
        search = new EditText(this);
        search.setSingleLine();
        search.setTextSize(16);
        search.setTextColor(Ink.PAPER);
        search.setHintTextColor(Ink.MUTED);
        search.setBackground(null);
        pad(search, 8, 0, 0, 0);
        search.setHint("Поиск приложений");
        search.setInputType(
                android.text.InputType.TYPE_CLASS_TEXT
                        | android.text.InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        search.setImeOptions(EditorInfo.IME_ACTION_GO);
        box.addView(search, new LinearLayout.LayoutParams(0, -1, 1));
        clear =
                button(
                        "close",
                        "Очистить поиск",
                        Ink.MUTED,
                        0,
                        24,
                        () -> {
                            search.setText("");
                            search.requestFocus();
                        });
        box.addView(clear, lp(48, 48));
        grid =
                new GridView(this) {
                    private int previousColumns;

                    @Override
                    protected void onMeasure(int widthSpec, int heightSpec) {
                        int width =
                                Math.round(
                                        MeasureSpec.getSize(widthSpec)
                                                / getResources().getDisplayMetrics().density);
                        int cols = appColumns(width + 24);
                        if (cols != previousColumns) {
                            previousColumns = cols;
                            setNumColumns(cols);
                        }
                        super.onMeasure(widthSpec, heightSpec);
                    }
                };
        grid.setStretchMode(GridView.STRETCH_COLUMN_WIDTH);
        grid.setVerticalScrollBarEnabled(false);
        grid.setClipToPadding(false);
        grid.setSelector(android.R.color.transparent);
        pad(grid, 0, 0, 0, 10);
        adapter = new AppAdapter();
        grid.setAdapter(adapter);
        FrameLayout body = new FrameLayout(this);
        drawer.addView(body, new LinearLayout.LayoutParams(-1, 0, 1));
        body.addView(grid, new FrameLayout.LayoutParams(-1, -1));
        noApps = Ink.label(this, "", 16, Ink.MUTED, false);
        noApps.setGravity(Gravity.CENTER);
        body.addView(noApps, new FrameLayout.LayoutParams(-1, d(80), Gravity.TOP));
        search.addTextChangedListener(
                new TextWatcher() {
                    public void beforeTextChanged(CharSequence s, int st, int c, int a) {}

                    public void onTextChanged(CharSequence s, int st, int before, int c) {
                        filter();
                        grid.setSelection(0);
                    }

                    public void afterTextChanged(Editable s) {}
                });
        search.setOnEditorActionListener(
                (v, id, e) -> {
                    if ((id == EditorInfo.IME_ACTION_GO
                                    || (e != null
                                            && e.getKeyCode() == KeyEvent.KEYCODE_ENTER
                                            && e.getAction() == KeyEvent.ACTION_DOWN))
                            && !search.getText().toString().trim().isEmpty() && adapter.getCount() > 0) {
                        launch(adapter.items.get(0));
                        return true;
                    }
                    return false;
                });
    }

    private class AppAdapter extends BaseAdapter {
        final ArrayList<Library.App> items = new ArrayList<>();

        public int getCount() {
            return items.size();
        }

        public Object getItem(int i) {
            return items.get(i);
        }

        public long getItemId(int i) {
            return i;
        }

        public View getView(int i, View recycled, ViewGroup parent) {
            Cell c = recycled instanceof Cell ? (Cell) recycled : new Cell(true, false);
            c.setLayoutParams(new AbsListView.LayoutParams(-1, d(83)));
            c.bind(items.get(i));
            return c;
        }
    }

    private void filter() {
        if (adapter == null) return;
        String q = search.getText().toString().trim().toLowerCase(Locale.ROOT);
        adapter.items.clear();
        for (Library.App a : lib.byKey.values())
            if (q.isEmpty()
                    || a.label.toLowerCase(Locale.ROOT).contains(q)
                    || a.pkg().toLowerCase(Locale.ROOT).contains(q)) adapter.items.add(a);
        if (!q.isEmpty()) adapter.items.sort(java.util.Comparator.comparingInt(app -> {
            String name=app.label.toLowerCase(Locale.ROOT);
            if(name.equals(q))return 0;
            return name.startsWith(q)?1:2;
        }));
        adapter.notifyDataSetChanged();
        int n = adapter.getCount();
        count.setText(String.valueOf(n));
        count.setContentDescription("Приложений: " + n);
        clear.setVisibility(search.length() == 0 ? View.GONE : View.VISIBLE);
        noApps.setText(
                !ready
                        ? "Загрузка…"
                        : q.isEmpty() ? "Пока нет доступных приложений" : "Ничего не найдено");
        noApps.setVisibility(n == 0 ? View.VISIBLE : View.GONE);
    }

    private void panel(String title, Runnable back) {
        if (sheet != null) sheet.dismiss();
        BottomSheetDialog dialog = new BottomSheetDialog(this);
        sheet = dialog;
        ScrollView wrap = new ScrollView(this);
        wrap.setVerticalScrollBarEnabled(false);
        LinearLayout outer = vertical();
        outer.setBackground(Ink.bg(this, Ink.PANEL, 26));
        pad(outer, 16, 8, 16, 20);
        wrap.addView(outer);
        View handle = new View(this);
        handle.setBackground(Ink.bg(this, 0xff65837f, 3));
        LinearLayout.LayoutParams grip = lp(34, 4);
        grip.gravity = Gravity.CENTER;
        grip.bottomMargin = d(9);
        outer.addView(handle, grip);
        LinearLayout top = row();
        outer.addView(top, lp(-1, -2));
        if (back != null)
            top.addView(button("back", "Назад", Ink.PAPER, Ink.TILE, 24, back), lp(48, 48));
        TextView heading = Ink.label(this, title, 25, Ink.PAPER, true);
        Ink.headline(heading, 650);
        pad(heading, back == null ? 2 : 10, 4, 4, 4);
        top.addView(heading, new LinearLayout.LayoutParams(0, -2, 1));
        top.addView(
                button("close", "Закрыть", Ink.PAPER, Ink.TILE, 24, dialog::dismiss), lp(48, 48));
        sheetBody = vertical();
        outer.addView(sheetBody, lp(-1, -2));
        dialog.setContentView(wrap);
        dialog.getBehavior().setMaxWidth(d(560));
        dialog.getBehavior().setMaxHeight(Math.max(d(200), (int) (root.getHeight() * .9f)));
        dialog.getBehavior().setState(BottomSheetBehavior.STATE_EXPANDED);
        dialog.setOnDismissListener(
                it -> {
                    if (sheet == dialog) sheet = null;
                });
        dialog.show();
    }

    private void action(String glyph, String title, String subtitle, Runnable run) {
        LinearLayout line = row();
        line.setFocusable(true);
        line.setBackground(Ink.tap(Ink.bg(this, Ink.TILE, 17)));
        line.setOnClickListener(v -> run.run());
        LinearLayout.LayoutParams lp = lp(-1, -2);
        lp.topMargin = d(5);
        sheetBody.addView(line, lp);
        line.setMinimumHeight(d(54));
        pad(line, 13, 7, 12, 7);
        line.addView(new Ink.Symbol(this, glyph, accent, 22), lp(28, 32));
        LinearLayout text = vertical();
        pad(text, 10, 1, 6, 1);
        line.addView(text, new LinearLayout.LayoutParams(0, -2, 1));
        text.addView(Ink.label(this, title, 16, Ink.PAPER, true));
        if (subtitle != null) text.addView(Ink.label(this, subtitle, 13, Ink.MUTED, false));
        line.addView(new Ink.Symbol(this, "right", Ink.MUTED, 15), lp(16, 28));
    }

    private void toggle(
            String title, boolean enabled, java.util.function.Consumer<Boolean> changed) {
        MaterialSwitch sw = new MaterialSwitch(this);
        sw.setText(title);
        sw.setTextColor(Ink.PAPER);
        sw.setTextSize(15);
        sw.setMinHeight(d(54));
        pad(sw, 14, 4, 12, 4);
        sw.setBackground(Ink.bg(this, Ink.TILE, 17));
        sw.setChecked(enabled);
        sw.setOnCheckedChangeListener((b, on) -> changed.accept(on));
        LinearLayout.LayoutParams p = lp(-1, -2);
        p.topMargin = d(5);
        sheetBody.addView(sw, p);
    }

    private void section(String text) {
        TextView t = Ink.label(this, text, 13, accent, true);
        pad(t, 4, 13, 3, 4);
        sheetBody.addView(t);
    }

    private void actions(Library.App a) {
        panel(a.label, null);
        for (boolean dockMenu : new boolean[] {true, false}) {
            List<String> list = dockMenu ? pins.dock : pins.home;
            boolean has = list.contains(a.key);
            action(
                    dockMenu ? "dock" : "home",
                    dockMenu
                            ? (has ? "Убрать из дока" : "Закрепить в доке")
                            : (has ? "Убрать с рабочего стола" : "На рабочий стол"),
                    null,
                    () -> {
                        if (!pins.toggle(dockMenu, a.key, lib.byKey)) {
                            message(
                                    dockMenu
                                            ? "Док заполнен. Освободи одно место."
                                            : "Рабочий стол заполнен.");
                            return;
                        }
                        sheet.dismiss();
                        renderHome();
                    });
            if (has) {
                ArrayList<Library.App> shown = resolve(list);
                int idx = shown.indexOf(a);
                if (idx > 0)
                    action(
                            "left",
                            dockMenu ? "Левее в доке" : "Раньше на рабочем столе",
                            null,
                            () -> {
                                pins.move(list, a.key, -1, lib.byKey);
                                sheet.dismiss();
                                renderHome();
                            });
                if (idx >= 0 && idx < shown.size() - 1)
                    action(
                            "right",
                            dockMenu ? "Правее в доке" : "Дальше на рабочем столе",
                            null,
                            () -> {
                                pins.move(list, a.key, 1, lib.byKey);
                                sheet.dismiss();
                                renderHome();
                            });
            }
        }
        action(
                "info",
                "О приложении",
                null,
                () -> {
                    sheet.dismiss();
                    try {
                        lib.launcher.startAppDetailsActivity(
                                a.info.getComponentName(), a.info.getUser(), null, null);
                    } catch (RuntimeException e) {
                        message("Настройки приложения недоступны");
                    }
                });
    }

    private boolean isHome() {
        if (Build.VERSION.SDK_INT >= 29) {
            RoleManager roles = getSystemService(RoleManager.class);
            if (roles != null && roles.isRoleAvailable(RoleManager.ROLE_HOME))
                return roles.isRoleHeld(RoleManager.ROLE_HOME);
        }
        android.content.pm.ResolveInfo now =
                getPackageManager()
                        .resolveActivity(
                                new Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_HOME),
                                android.content.pm.PackageManager.MATCH_DEFAULT_ONLY);
        return now != null
                && now.activityInfo != null
                && getPackageName().equals(now.activityInfo.packageName);
    }

    private void chooseHome() {
        if (sheet != null) sheet.dismiss();
        if (Build.VERSION.SDK_INT >= 29) {
            RoleManager roles = getSystemService(RoleManager.class);
            if (roles != null
                    && roles.isRoleAvailable(RoleManager.ROLE_HOME)
                    && !roles.isRoleHeld(RoleManager.ROLE_HOME))
                try {
                    startActivityForResult(
                            roles.createRequestRoleIntent(RoleManager.ROLE_HOME), 71);
                    return;
                } catch (RuntimeException ignored) {
                }
        }
        launchIntent(new Intent(Settings.ACTION_HOME_SETTINGS));
    }

    private int integrationAccent(int index) {
        return index == 0 ? WinterIntegration.accent(this,true,Ink.TINT[index]) : Ink.TINT[index];
    }
    private void settings() {
        panel("Рабочий стол", null);
        action("sun", "Оформление и ИИ", WinterIntegration.style(this), () -> WinterIntegration.menu(this, "", this::recreate));
        action(
                "home",
                isHome() ? "Домашнее приложение" : "Сделать основным",
                isHome() ? "Выбран Winter Launcher" : "Выбрать Winter Launcher в Android",
                this::chooseHome);
        action(
                "widget",
                "Виджеты",
                widgets.ids.isEmpty() ? "Добавить на экран" : "На экране: " + widgets.ids.size(),
                this::widgetMenu);
        action("sun", "Оформление", Ink.NAMES[palette], this::appearance);
        action(
                "apps",
                "Сетка приложений",
                prefs.getInt("grid", 0) == 0 ? "Автоматически" : prefs.getInt("grid", 0) + " в ряд",
                this::gridSettings);
        toggle(
                "Подписи на рабочем столе",
                prefs.getBoolean("labels", true),
                v -> {
                    prefs.edit().putBoolean("labels", v).apply();
                    renderHome();
                });
        toggle(
                "Быстрые анимации",
                prefs.getBoolean("motion", true),
                v -> prefs.edit().putBoolean("motion", v).apply());
    }

    private void gridSettings() {
        panel("Сетка приложений", this::settings);
        for (int value : new int[] {0, 3, 4, 5, 6, 7}) {
            action(
                    value == prefs.getInt("grid", 0) ? "check" : "apps",
                    value == 0 ? "По ширине экрана" : value + " в ряд",
                    null,
                    () -> {
                        prefs.edit().putInt("grid", value).apply();
                        if (grid != null) grid.requestLayout();
                        gridSettings();
                    });
        }
    }

    private void appearance() {
        panel("Оформление", this::settings);
        toggle(
                "Мои системные обои",
                prefs.getBoolean("wallpaper", false),
                on -> {
                    prefs.edit().putBoolean("wallpaper", on).apply();
                    sky.look(palette, on);
                });
        toggle(
                "Значки в цвет палитры",
                prefs.getBoolean("themed-icons", false),
                on -> {
                    prefs.edit().putBoolean("themed-icons", on).apply();
                    renderHome();
                    if (adapter != null) adapter.notifyDataSetChanged();
                });
        section("Палитра");
        for (int i = 0; i < Ink.NAMES.length; i++) {
            final int index = i;
            action(
                    i == palette ? "check" : "sun",
                    Ink.NAMES[i],
                    null,
                    () -> {
                        palette = index;
                        accent = integrationAccent(index);
                        prefs.edit().putInt("palette", index).apply();
                        sky.look(index, prefs.getBoolean("wallpaper", false));
                        renderHome();
                        if (drawer != null) {
                            boolean keep = open;
                            String q = search.getText().toString();
                            transition++;
                            drawer.animate().cancel();
                            content.removeView(drawer);
                            drawer = null;
                            adapter = null;
                            open = false;
                            if (keep) {
                                showDrawer(false);
                                search.setText(q);
                            }
                        }
                        appearance();
                    });
            LinearLayout item = (LinearLayout) sheetBody.getChildAt(sheetBody.getChildCount() - 1);
            View swatch = new View(this);
            swatch.setBackground(new Ink.Flower(Ink.TINT[i]));
            item.addView(swatch, 0, lp(25, 25));
        }
    }

    private void widgetMenu() {
        panel("Виджеты", this::settings);
        if (widgets.pending() < 0) action("plus", "Добавить виджет", null, this::widgetPicker);
        else
            action(
                    "close",
                    "Отменить добавление",
                    null,
                    () -> {
                        widgets.cancelPending();
                        widgetMenu();
                    });
        for (int id : widgets.ids) {
            AppWidgetProviderInfo p = widgets.manager.getAppWidgetInfo(id);
            String name = p == null ? "Недоступный виджет" : widgets.label(p);
            action("widget", name, widgets.height(id, p) + " dp", () -> widgetOptions(id, name));
        }
    }

    private void widgetOptions(int id, String name) {
        panel(name, this::widgetMenu);
        section("Высота · " + widgets.height(id, widgets.manager.getAppWidgetInfo(id)) + " dp");
        action(
                "plus",
                "Увеличить",
                null,
                () -> {
                    widgets.height(id, 32);
                    widgetOptions(id, name);
                });
        action(
                "minus",
                "Уменьшить",
                null,
                () -> {
                    widgets.height(id, -32);
                    widgetOptions(id, name);
                });
        action(
                "minus",
                "Убрать виджет",
                null,
                () -> {
                    widgets.remove(id);
                    widgetMenu();
                });
    }

    private void widgetPicker() {
        panel("Добавить виджет", this::widgetMenu);
        BottomSheetDialog picker = sheet;
        section("Загрузка…");
        lib.query.execute(
                () -> {
                    List<AppWidgetProviderInfo> items = widgets.providers();
                    runOnUiThread(
                            () -> {
                                if (sheet != picker || isDestroyed()) return;
                                sheetBody.removeAllViews();
                                if (items.isEmpty())
                                    section("На этом устройстве нет доступных виджетов");
                                for (AppWidgetProviderInfo p : items)
                                    action(
                                            "widget",
                                            widgets.label(p),
                                            p.provider.getPackageName(),
                                            () -> {
                                                picker.dismiss();
                                                widgets.add(p);
                                            });
                            });
                });
    }

    private class Stage extends FrameLayout {
        float downX, downY;
        boolean swipe, eligible;

        Stage() {
            super(HomeActivity.this);
        }

        @Override
        public boolean dispatchTouchEvent(MotionEvent e) {
            int action = e.getActionMasked();
            if (action == MotionEvent.ACTION_DOWN) {
                downX = e.getX();
                downY = e.getY();
                swipe = false;
                eligible =
                        open ? !grid.canScrollVertically(-1) : !homeScroll.canScrollVertically(1);
                if (eligible && !open && widgetBox != null && widgetBox.getChildCount() > 0) {
                    Rect bounds = new Rect();
                    eligible =
                            !widgetBox.getGlobalVisibleRect(bounds)
                                    || !bounds.contains((int) e.getRawX(), (int) e.getRawY());
                }
            } else if (action == MotionEvent.ACTION_POINTER_DOWN) {
                eligible = false;
            } else if (action == MotionEvent.ACTION_MOVE
                    && eligible
                    && !swipe
                    && heldCell == null) {
                float dy = e.getY() - downY;
                if ((open ? dy : -dy) > d(42) && Math.abs(dy) > 1.4f * Math.abs(e.getX() - downX)) {
                    MotionEvent cancel = MotionEvent.obtain(e);
                    cancel.setAction(MotionEvent.ACTION_CANCEL);
                    super.dispatchTouchEvent(cancel);
                    cancel.recycle();
                    swipe = true;
                }
            }
            if (swipe) {
                if (action == MotionEvent.ACTION_UP) {
                    swipe = false;
                    if (eligible) {
                        if (open) closeDrawer(true);
                        else showDrawer(false);
                    }
                } else if (action == MotionEvent.ACTION_CANCEL) swipe = false;
                return true;
            }
            return super.dispatchTouchEvent(e) || action == MotionEvent.ACTION_DOWN;
        }
    }
}
