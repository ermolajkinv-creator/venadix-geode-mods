package gmd.wintersnow.island;

import gmd.wintersnow.integration.WinterIntegration;
import android.app.*;
import android.content.*;
import android.content.res.ColorStateList;
import android.graphics.Color;
import android.graphics.Point;
import android.graphics.Typeface;
import android.graphics.drawable.*;
import android.net.Uri;
import android.os.*;
import android.provider.Settings;
import android.view.*;
import android.widget.*;

public final class SettingsActivity extends Activity
        implements SharedPreferences.OnSharedPreferenceChangeListener {
    private int PAPER = 0xffeff4f3,
            CARD = 0xffffffff,
            INK = 0xff17283b,
            SECONDARY = 0xff536571,
            ACCENT = 0xff16695f,
            TINT = 0xffc3eee3,
            LINE = 0xffe2eae8;
    private static final String[] SHAPES = {Config.CAPSULE, Config.NOTCH, Config.DROP};
    private LinearLayout panel;
    private PlacementPreview preview;
    private Switch enabled;
    private TextView access;
    private final TextView[] shapes = new TextView[3], modes = new TextView[2];
    private final Slider[] sliders = new Slider[4];
    private Config config;
    private boolean updating, pendingEnable;

    @Override
    public void onCreate(Bundle state) {
        super.onCreate(state);
        pendingEnable = state != null && state.getBoolean("pending");
        if (WinterIntegration.dark(this)) {
            PAPER=0xff101b20; CARD=0xff1a292f; INK=0xffe6f4f3; SECONDARY=0xffb0c9cd;
            ACCENT=0xff8adbc9; TINT=0xff24483f; LINE=0xff33464b;
        }
        config = new Config(this);
        Window w = getWindow();
        w.setStatusBarColor(Color.TRANSPARENT);
        w.setNavigationBarColor(Color.TRANSPARENT);
        w.getDecorView()
                .setSystemUiVisibility(
                        View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                                | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                                | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                                | (WinterIntegration.dark(this) ? 0 : View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR | View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR));
        FrameLayout root = new FrameLayout(this);
        root.setBackgroundColor(PAPER);
        root.setOnApplyWindowInsetsListener(
                (v, i) -> {
                    v.setPadding(
                            i.getSystemWindowInsetLeft(),
                            i.getSystemWindowInsetTop(),
                            i.getSystemWindowInsetRight(),
                            i.getSystemWindowInsetBottom());
                    return i;
                });
        ScrollView scroll = new ScrollView(this);
        scroll.setVerticalScrollBarEnabled(false);
        FrameLayout widthLimit =
                new FrameLayout(this) {
                    @Override
                    protected void onMeasure(int widthSpec, int heightSpec) {
                        super.onMeasure(
                                MeasureSpec.makeMeasureSpec(
                                        Math.min(MeasureSpec.getSize(widthSpec), dp(620)),
                                        MeasureSpec.EXACTLY),
                                heightSpec);
                    }
                };
        panel = column();
        panel.setPadding(dp(16), dp(20), dp(16), dp(28));
        widthLimit.addView(panel);
        scroll.addView(widthLimit, new FrameLayout.LayoutParams(-1, -2, Gravity.CENTER_HORIZONTAL));
        root.addView(scroll);
        setContentView(root);
        TextView assistant = label("Оформление и ИИ", 16, WinterIntegration.accent(this,false,ACCENT), true);
        assistant.setGravity(Gravity.CENTER_VERTICAL);
        assistant.setMinHeight(dp(48));
        assistant.setOnClickListener(v -> WinterIntegration.menu(this, "", this::recreate));


        LinearLayout heading = line();
        ImageView icon = new ImageView(this);
        icon.setImageResource(R.drawable.island_icon);
        heading.addView(icon, new LinearLayout.LayoutParams(dp(44), dp(44)));
        TextView name = label("Winter Island", 29, INK, true);
        name.setPadding(dp(12), 0, 0, 0);
        heading.addView(name);
        panel.addView(heading);
        panel.addView(assistant);

        LinearLayout live = card(14);
        TextView active = label("Включить островок", 17, INK, true);
        LinearLayout bar = line();
        bar.addView(active, new LinearLayout.LayoutParams(0, -2, 1));
        enabled = new Switch(this);
        enabled.setContentDescription("Включить островок");
        bar.addView(enabled);
        live.addView(bar);
        active.setOnClickListener(v -> enabled.performClick());
        enabled.setOnCheckedChangeListener(
                (b, on) -> {
                    if (updating) return;
                    if (!on) {
                        pendingEnable = false;
                        setEnabledState(false);
                        return;
                    }
                    if (Settings.canDrawOverlays(this)) setEnabledState(true);
                    else {
                        pendingEnable = true;
                        refresh();
                        if (!openSystem(
                                new Intent(
                                        Settings.ACTION_MANAGE_OVERLAY_PERMISSION,
                                        Uri.parse("package:" + getPackageName()))))
                            pendingEnable = false;
                    }
                });

        LinearLayout layout = card(14);
        layout.addView(label("Расположение", 20, INK, true));
        layout.addView(label("Коснись макета или перетащи островок.", 14, SECONDARY, false));
        preview =
                new PlacementPreview(
                        this, (x, y) -> config.store.edit().putInt("x", x).putInt("y", y).apply());
        preview.setBackground(bg(PAPER, 18));
        preview.setClipToOutline(true);
        int previewHeight = getResources().getConfiguration().screenHeightDp < 480 ? 178 : 250;
        LinearLayout.LayoutParams pp = new LinearLayout.LayoutParams(-1, dp(previewHeight));
        pp.topMargin = dp(12);
        layout.addView(preview, pp);
        TextView demo = button("Проверить анимацию", TINT, ACCENT);
        demo.setOnClickListener(
                v -> {
                    preview.demonstrate();
                    if (config.enabled && Settings.canDrawOverlays(this))
                        startForegroundService(
                                new Intent(this, IslandService.class)
                                        .setAction(IslandService.PREVIEW));
                });
        addSpaced(layout, demo, 8);
        TextView center = button("По центру экрана сверху", TINT, ACCENT);
        center.setOnClickListener(v -> config.store.edit().putInt("x",50).putInt("y",1).apply());
        addSpaced(layout, center, 8);
        LinearLayout section = card(14);
        section.addView(label("Форма", 20, INK, true));
        LinearLayout shapeLine = line();
        addSpaced(section, shapeLine, 10);
        String[] names = {"Капсула", "Вырез", "Капля"};
        for (int i = 0; i < 3; i++) {
            final String id = SHAPES[i];
            shapes[i] = choice(shapeLine, names[i], i);
            shapes[i].setOnClickListener(v -> config.store.edit().putString("shape", id).apply());
        }
        Point screen = Config.screenPixels(getWindowManager());
        float density = getResources().getDisplayMetrics().density;
        sliders[0] =
                new Slider(
                        section, "Ширина", "width", 1, (int) Math.ceil(screen.x / density), " dp");
        sliders[1] =
                new Slider(
                        section, "Высота", "height", 1, (int) Math.ceil(screen.y / density), " dp");
        sliders[2] = new Slider(section, "По горизонтали", "x", 0, 100, "%");
        sliders[3] = new Slider(section, "По вертикали", "y", 0, 100, "%");

        LinearLayout alerts = card(14);
        alerts.addView(label("Видимость", 20, INK, true));
        LinearLayout visibility = line();
        addSpaced(alerts, visibility, 10);
        modes[0] = choice(visibility, "Всегда", 0);
        modes[1] = choice(visibility, "При уведомлении", 1);
        modes[0].setOnClickListener(v -> config.store.edit().putBoolean("always", true).apply());
        modes[1].setOnClickListener(v -> config.store.edit().putBoolean("always", false).apply());
        TextView note =
                label(
                        "Разреши доступ, чтобы островок показывал название приложения и заголовок"
                                + " уведомления.",
                        14,
                        SECONDARY,
                        false);
        addSpaced(alerts, note, 14);
        access = button("", PAPER, ACCENT);
        addSpaced(alerts, access, 8);
        access.setOnClickListener(
                v -> {
                    Intent all = new Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS);
                    if (Build.VERSION.SDK_INT >= 30) {
                        Intent entry =
                                new Intent(Settings.ACTION_NOTIFICATION_LISTENER_DETAIL_SETTINGS)
                                        .putExtra(
                                                Settings.EXTRA_NOTIFICATION_LISTENER_COMPONENT_NAME,
                                                new ComponentName(this, NotificationFeed.class)
                                                        .flattenToString());
                        if (entry.resolveActivity(getPackageManager()) != null) {
                            openSystem(entry);
                            return;
                        }
                    }
                    openSystem(all);
                });
        config.store.registerOnSharedPreferenceChangeListener(this);
        refresh();
    }

    private boolean openSystem(Intent intent) {
        try {
            startActivity(intent);
            return true;
        } catch (ActivityNotFoundException e) {
            Toast.makeText(
                            this,
                            "Открой разрешения Winter Island в настройках телефона.",
                            Toast.LENGTH_LONG)
                    .show();
            return false;
        }
    }

    private void setEnabledState(boolean on) {
        config.store.edit().putBoolean("enabled", on).apply();
        Intent service = new Intent(this, IslandService.class);
        if (on) startForegroundService(service);
        else stopService(service);
        refresh();
    }

    @Override
    public void onResume() {
        super.onResume();
        boolean allowed = Settings.canDrawOverlays(this);
        if (pendingEnable) {
            pendingEnable = false;
            if (allowed) setEnabledState(true);
        }
        if (config.enabled && !allowed) setEnabledState(false);
        else if (config.enabled && IslandService.active == null)
            startForegroundService(new Intent(this, IslandService.class));
        refresh();
    }

    @Override
    protected void onSaveInstanceState(Bundle out) {
        super.onSaveInstanceState(out);
        out.putBoolean("pending", pendingEnable);
    }

    @Override
    public void onSharedPreferenceChanged(SharedPreferences p, String key) {
        refresh();
    }

    @Override
    public void onDestroy() {
        config.store.unregisterOnSharedPreferenceChangeListener(this);
        super.onDestroy();
    }

    private void refresh() {
        updating = true;
        if (WinterIntegration.dark(this)) {
            PAPER=0xff101b20; CARD=0xff1a292f; INK=0xffe6f4f3; SECONDARY=0xffb0c9cd;
            ACCENT=0xff8adbc9; TINT=0xff24483f; LINE=0xff33464b;
        }
        config = new Config(this);
        enabled.setChecked(config.enabled);
        for (int i = 0; i < shapes.length; i++) mark(shapes[i], SHAPES[i].equals(config.shape));
        mark(modes[0], config.always);
        mark(modes[1], !config.always);
        int[] values = {config.width, config.height, config.x, config.y};
        for (int i = 0; i < 4; i++) sliders[i].reflect(values[i]);
        boolean allowed =
                getSystemService(NotificationManager.class)
                        .isNotificationListenerAccessGranted(
                                new ComponentName(this, NotificationFeed.class));
        access.setText(allowed ? "Доступ к уведомлениям включён" : "Дать доступ к уведомлениям");
        preview.update(config);
        updating = false;
    }

    private final class Slider {
        final SeekBar seek;
        final TextView value;
        final int min;
        final String unit;

        Slider(LinearLayout target, String name, String key, int min, int max, String unit) {
            this.min = min;
            this.unit = unit;
            LinearLayout caption = line();
            addSpaced(target, caption, 14);
            caption.addView(label(name, 15, INK, false), new LinearLayout.LayoutParams(0, -2, 1));
            value = label("", 14, ACCENT, true);
            caption.addView(value);
            seek = new SeekBar(SettingsActivity.this);
            seek.setMax(max - min);
            seek.setContentDescription(name);
            seek.setProgressTintList(ColorStateList.valueOf(ACCENT));
            seek.setThumbTintList(ColorStateList.valueOf(ACCENT));
            target.addView(seek, new LinearLayout.LayoutParams(-1, dp(42)));
            seek.setOnSeekBarChangeListener(
                    new SeekBar.OnSeekBarChangeListener() {
                        @Override
                        public void onProgressChanged(SeekBar s, int progress, boolean user) {
                            if (user && !updating)
                                config.store.edit().putInt(key, min + progress).apply();
                        }

                        @Override
                        public void onStartTrackingTouch(SeekBar s) {}

                        @Override
                        public void onStopTrackingTouch(SeekBar s) {}
                    });
        }

        void reflect(int v) {
            seek.setProgress(v - min);
            value.setText((seek.getProgress() + min) + unit);
        }
    }

    private int dp(float v) {
        return Math.round(getResources().getDisplayMetrics().density * v);
    }

    private LinearLayout column() {
        LinearLayout l = new LinearLayout(this);
        l.setOrientation(LinearLayout.VERTICAL);
        return l;
    }

    private LinearLayout line() {
        LinearLayout l = new LinearLayout(this);
        l.setGravity(Gravity.CENTER_VERTICAL);
        return l;
    }

    private TextView label(String s, int size, int color, boolean bold) {
        TextView t = new TextView(this);
        t.setText(s);
        t.setTextSize(size);
        t.setTextColor(color);
        t.setTypeface(Typeface.create(bold ? "sans-serif-medium" : "sans-serif", Typeface.NORMAL));
        return t;
    }

    private GradientDrawable bg(int color, int radius) {
        return WinterIntegration.surface(this,color,radius);
    }

    private LinearLayout card(int margin) {
        LinearLayout l = column();
        l.setPadding(dp(16), dp(16), dp(16), dp(16));
        l.setBackground(bg(CARD, 22));
        addSpaced(panel, l, margin);
        return l;
    }

    private void addSpaced(LinearLayout l, View v, int margin) {
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(-1, -2);
        p.topMargin = dp(margin);
        l.addView(v, p);
    }

    private TextView button(String s, int color, int ink) {
        TextView t = label(s, 15, ink, true);
        t.setGravity(Gravity.CENTER);
        t.setMinHeight(dp(48));
        t.setPadding(dp(5), dp(5), dp(5), dp(5));
        t.setBackground(bg(color, 15));
        t.setFocusable(true);
        return t;
    }

    private TextView choice(LinearLayout l, String name, int index) {
        TextView t = button(name, PAPER, INK);
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(0, -2, 1);
        if (index > 0) p.leftMargin = dp(6);
        l.addView(t, p);
        return t;
    }

    private void mark(TextView view, boolean selected) {
        if (view.getTag() != null && view.isSelected() == selected) return;
        view.setTag(Boolean.TRUE);
        view.setSelected(selected);
        view.setBackground(bg(selected ? INK : PAPER, 15));
        view.setTextColor(selected ? Color.WHITE : SECONDARY);
    }
}
