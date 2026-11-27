package gmd.wintersnow.island;

import android.animation.ValueAnimator;
import android.app.*;
import android.content.*;
import android.content.res.Configuration;
import android.graphics.*;
import android.hardware.display.DisplayManager;
import android.hardware.input.InputManager;
import android.os.*;
import android.provider.Settings;
import android.view.*;
import android.view.animation.PathInterpolator;

public final class IslandService extends Service
        implements SharedPreferences.OnSharedPreferenceChangeListener,
                DisplayManager.DisplayListener {
    static final String PREVIEW = "gmd.wintersnow.island.PREVIEW";
    private static final String STOP = "gmd.wintersnow.island.STOP", CHANNEL = "overlay";
    static IslandService active;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private final Runnable timeout = this::collapse;
    private final Runnable permissionChanged = this::refresh;
    private final AppOpsManager.OnOpChangedListener appOps =
            (op, pkg) -> handler.post(permissionChanged);
    private final BroadcastReceiver screen =
            new BroadcastReceiver() {
                @Override
                public void onReceive(Context context, Intent intent) {
                    if (Intent.ACTION_SCREEN_OFF.equals(intent.getAction())) {
                        handler.removeCallbacks(timeout);
                        eventKey = null;
                        title = source = "";
                        stopAnimation();
                        visible = expanded = 0;
                        detach();
                    } else refresh();
                }
            };
    private Config config;
    private WindowManager windows;
    private DisplayManager displays;
    private Bubble bubble;
    private WindowManager.LayoutParams params;
    private boolean attached, closing;
    private float visible, expanded, targetVisible, targetExpanded;
    private ValueAnimator animation;
    private int screenWidth, screenHeight;
    private String eventKey, source = "", title = "";

    @Override
    public void onCreate() {
        super.onCreate();
        active = this;
        displays = getSystemService(DisplayManager.class);
        Context ui = this;
        if (Build.VERSION.SDK_INT >= 30) {
            Display display = displays.getDisplay(Display.DEFAULT_DISPLAY);
            ui =
                    createDisplayContext(display)
                            .createWindowContext(
                                    WindowManager.LayoutParams.TYPE_APPLICATION_OVERLAY, null);
        }
        windows = ui.getSystemService(WindowManager.class);
        config = new Config(this);
        bubble = new Bubble(ui);
        params =
                new WindowManager.LayoutParams(
                        1,
                        1,
                        WindowManager.LayoutParams.TYPE_APPLICATION_OVERLAY,
                        WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE
                                | WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE
                                | WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN
                                | WindowManager.LayoutParams.FLAG_LAYOUT_NO_LIMITS,
                        PixelFormat.TRANSLUCENT);
        params.gravity = Gravity.TOP | Gravity.LEFT;
        params.setTitle("Winter Island");
        params.layoutInDisplayCutoutMode =
                Build.VERSION.SDK_INT >= 30
                        ? WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS
                        : WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        if (Build.VERSION.SDK_INT >= 30) params.setFitInsetsTypes(0);
        if (Build.VERSION.SDK_INT >= 31) {
            params.alpha =
                    Math.min(
                            .8f,
                            getSystemService(InputManager.class)
                                    .getMaximumObscuringOpacityForTouch());
        }
        config.store.registerOnSharedPreferenceChangeListener(this);
        displays.registerDisplayListener(this, handler);
        IntentFilter filter = new IntentFilter(Intent.ACTION_SCREEN_OFF);
        filter.addAction(Intent.ACTION_USER_PRESENT);
        filter.addAction(Intent.ACTION_SCREEN_ON);
        if (Build.VERSION.SDK_INT >= 33)
            registerReceiver(screen, filter, Context.RECEIVER_NOT_EXPORTED);
        else registerReceiver(screen, filter);
        getSystemService(AppOpsManager.class)
                .startWatchingMode(
                        AppOpsManager.OPSTR_SYSTEM_ALERT_WINDOW, getPackageName(), appOps);
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int id) {
        foreground();
        if (intent != null && STOP.equals(intent.getAction())) {
            config.store.edit().putBoolean("enabled", false).apply();
            finishService();
            return START_NOT_STICKY;
        }
        refresh();
        if (!closing && intent != null && PREVIEW.equals(intent.getAction())) {
            display("demo", "Winter Island", "Так выглядит уведомление");
        }
        return closing ? START_NOT_STICKY : START_STICKY;
    }

    private void foreground() {
        NotificationManager manager = getSystemService(NotificationManager.class);
        manager.createNotificationChannel(
                new NotificationChannel(
                        CHANNEL, "Работа островка", NotificationManager.IMPORTANCE_LOW));
        int flags = PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT;
        PendingIntent open =
                PendingIntent.getActivity(this, 0, new Intent(this, SettingsActivity.class), flags);
        PendingIntent stop =
                PendingIntent.getService(
                        this, 1, new Intent(this, IslandService.class).setAction(STOP), flags);
        startForeground(
                7,
                new Notification.Builder(this, CHANNEL)
                        .setSmallIcon(R.drawable.status_icon)
                        .setContentTitle("Winter Island включён")
                        .setContentText("Открыть настройки островка")
                        .setContentIntent(open)
                        .setOngoing(true)
                        .setOnlyAlertOnce(true)
                        .addAction(new Notification.Action.Builder(null, "Выключить", stop).build())
                        .build());
    }

    void display(String key, String app, String heading) {
        if (closing || !config.enabled || !unlocked()) return;
        eventKey = key;
        source = app;
        title = heading.isEmpty() ? "Новое уведомление" : heading;
        handler.removeCallbacks(timeout);
        animateTo(1, 1);
        handler.postDelayed(timeout, 4200);
    }

    void removeEvent(String key) {
        if (key.equals(eventKey)) collapse();
    }

    private void collapse() {
        handler.removeCallbacks(timeout);
        eventKey = null;
        refresh();
    }

    private boolean unlocked() {
        return getSystemService(PowerManager.class).isInteractive()
                && !getSystemService(KeyguardManager.class).isKeyguardLocked();
    }

    private void refresh() {
        if (closing) return;
        config = new Config(this);
        if (!Settings.canDrawOverlays(this) || !config.enabled) {
            if (config.enabled) config.store.edit().putBoolean("enabled", false).apply();
            finishService();
            return;
        }
        if (Build.VERSION.SDK_INT >= 30) {
            Rect b = windows.getCurrentWindowMetrics().getBounds();
            screenWidth = b.width();
            screenHeight = b.height();
        } else {
            Point size = new Point();
            windows.getDefaultDisplay().getRealSize(size);
            screenWidth = size.x;
            screenHeight = size.y;
        }
        bubble.form.set(config.shape);
        boolean awake = unlocked();
        animateTo(
                awake && (config.always || eventKey != null) ? 1 : 0,
                awake && eventKey != null ? 1 : 0);
    }

    private void animateTo(float show, float expand) {
        if (targetVisible == show && targetExpanded == expand && animation != null) {
            render();
            return;
        }
        stopAnimation();
        targetVisible = show;
        targetExpanded = expand;
        if (visible == show && expanded == expand || !ValueAnimator.areAnimatorsEnabled()) {
            visible = show;
            expanded = expand;
            render();
            return;
        }
        float startV = visible, startE = expanded;
        animation = ValueAnimator.ofFloat(0, 1);
        animation.setDuration(expand > expanded ? 440 : show > visible ? 320 : 250);
        animation.setInterpolator(new PathInterpolator(.2f, .78f, .2f, 1));
        animation.addUpdateListener(
                a -> {
                    float t = (float) a.getAnimatedValue();
                    visible = startV + (show - startV) * t;
                    expanded = startE + (expand - startE) * t;
                    render();
                });
        animation.start();
    }

    private void stopAnimation() {
        if (animation != null) {
            animation.cancel();
            animation = null;
        }
    }

    private void render() {
        if (closing) return;
        if (visible <= 0 || screenWidth < 1 || screenHeight < 1) {
            detach();
            return;
        }
        float d = bubble.getResources().getDisplayMetrics().density;
        int w =
                Math.min(
                        screenWidth,
                        Math.max(
                                1,
                                Math.round(
                                        d
                                                * (config.width
                                                        + (Math.max(config.width, 260)
                                                                        - config.width)
                                                                * expanded))));
        int h =
                Math.min(
                        screenHeight,
                        Math.max(
                                1,
                                Math.round(
                                        d
                                                * (config.height
                                                        + (Math.max(config.height, 60)
                                                                        - config.height)
                                                                * expanded))));
        int x = Config.place(screenWidth, w, config.x), y = Config.place(screenHeight, h, config.y);
        boolean resized = params.width != w || params.height != h || params.x != x || params.y != y;
        params.width = w;
        params.height = h;
        params.x = x;
        params.y = y;
        try {
            if (!attached) {
                windows.addView(bubble, params);
                attached = true;
            } else if (resized) windows.updateViewLayout(bubble, params);
        } catch (WindowManager.BadTokenException
                | WindowManager.InvalidDisplayException
                | SecurityException e) {
            finishService();
            return;
        }
        bubble.setScaleX(.86f + .14f * visible);
        bubble.setScaleY(.78f + .22f * visible);
        bubble.setAlpha(visible);
        bubble.invalidate();
    }

    private void detach() {
        if (attached) {
            windows.removeViewImmediate(bubble);
            attached = false;
        }
    }

    private void finishService() {
        closing = true;
        stopAnimation();
        detach();
        stopForeground(STOP_FOREGROUND_REMOVE);
        stopSelf();
    }

    private final class Bubble extends View {
        final IslandArt art = new IslandArt();
        final FormTransition form;

        Bubble(Context context) {
            super(context);
            form = new FormTransition(this, config.shape);
            setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
        }

        @Override
        protected void onDraw(Canvas c) {
            art.draw(
                    c,
                    getWidth(),
                    getHeight(),
                    form.notch,
                    form.drop,
                    expanded,
                    getResources().getDisplayMetrics().density,
                    source,
                    title);
        }
    }

    @Override
    public void onSharedPreferenceChanged(SharedPreferences p, String key) {
        refresh();
    }

    @Override
    public void onConfigurationChanged(Configuration c) {
        super.onConfigurationChanged(c);
        refresh();
    }

    @Override
    public void onDisplayChanged(int id) {
        if (id == Display.DEFAULT_DISPLAY) refresh();
    }

    @Override
    public void onDisplayAdded(int id) {}

    @Override
    public void onDisplayRemoved(int id) {}

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }

    @Override
    public void onDestroy() {
        closing = true;
        active = null;
        bubble.form.stop();
        handler.removeCallbacksAndMessages(null);
        stopAnimation();
        detach();
        config.store.unregisterOnSharedPreferenceChangeListener(this);
        displays.unregisterDisplayListener(this);
        getSystemService(AppOpsManager.class).stopWatchingMode(appOps);
        unregisterReceiver(screen);
        super.onDestroy();
    }
}
