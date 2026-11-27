package gmd.wintersnow.island;

import android.animation.ValueAnimator;
import android.content.Context;
import android.graphics.*;
import android.os.Build;
import android.view.*;
import android.view.animation.PathInterpolator;

final class PlacementPreview extends View {
    interface PositionListener {
        void place(int x, int y);
    }

    private final PositionListener listener;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF screen = new RectF(), island = new RectF();
    private final Path clip = new Path(), ridge = new Path();
    private final IslandArt art = new IslandArt();
    private Config config;
    private final FormTransition form;
    private float unit, grabX, grabY, amount;
    private boolean dragging;
    private ValueAnimator demo;
    private final Runnable endDemo = () -> animateDemo(0);
    private final float d;

    PlacementPreview(Context ctx, PositionListener listener) {
        super(ctx);
        this.listener = listener;
        d = getResources().getDisplayMetrics().density;
        config = new Config(ctx);
        form = new FormTransition(this, config.shape);
        setContentDescription("Макет экрана. Перетащи островок или используй ползунки положения.");
    }

    void update(Config next) {
        config = next;
        form.set(next.shape);
        invalidate();
    }

    void demonstrate() {
        removeCallbacks(endDemo);
        animateDemo(1);
        postDelayed(endDemo, 4200);
    }

    private void animateDemo(float target) {
        if (demo != null) demo.cancel();
        if (!ValueAnimator.areAnimatorsEnabled()) {
            amount = target;
            invalidate();
            return;
        }
        demo = ValueAnimator.ofFloat(amount, target);
        demo.setDuration(target == 1 ? 440 : 250);
        demo.setInterpolator(new PathInterpolator(.2f, .78f, .2f, 1));
        demo.addUpdateListener(
                a -> {
                    amount = (float) a.getAnimatedValue();
                    invalidate();
                });
        demo.start();
    }

    @Override
    protected void onDetachedFromWindow() {
        removeCallbacks(endDemo);
        if (demo != null) demo.cancel();
        form.stop();
        super.onDetachedFromWindow();
    }

    private void bounds() {
        WindowManager wm = getContext().getSystemService(WindowManager.class);
        int sw, sh;
        if (Build.VERSION.SDK_INT >= 30) {
            Rect b = wm.getMaximumWindowMetrics().getBounds();
            sw = b.width();
            sh = b.height();
        } else {
            Point p = new Point();
            wm.getDefaultDisplay().getRealSize(p);
            sw = p.x;
            sh = p.y;
        }
        float scale =
                Math.min(
                        (getWidth() - 42 * d) / Math.max(1, sw),
                        (getHeight() - 24 * d) / Math.max(1, sh));
        float w = sw * scale, h = sh * scale;
        unit = d * scale;
        screen.set(
                (getWidth() - w) / 2,
                (getHeight() - h) / 2,
                (getWidth() + w) / 2,
                (getHeight() + h) / 2);
        float iw =
                Math.min(
                        w,
                        unit
                                * (config.width
                                        + (Math.max(260, config.width) - config.width) * amount));
        float ih =
                Math.min(
                        h,
                        unit
                                * (config.height
                                        + (Math.max(60, config.height) - config.height) * amount));
        float x = screen.left + (w - iw) * config.x / 100f,
                y = screen.top + (h - ih) * config.y / 100f;
        island.set(x, y, x + iw, y + ih);
    }

    @Override
    protected void onDraw(Canvas c) {
        bounds();
        paint.setStyle(Paint.Style.FILL);
        paint.setColor(0xffe1eae9);
        for (float x = 10 * d; x < getWidth(); x += 14 * d)
            for (float y = 8 * d; y < getHeight(); y += 14 * d) c.drawCircle(x, y, .85f * d, paint);
        float corner = Math.min(12 * d, screen.width() * .08f);
        clip.reset();
        clip.addRoundRect(screen, corner, corner, Path.Direction.CW);
        c.save();
        c.clipPath(clip);
        c.translate(screen.left, screen.top);
        float w = screen.width(), h = screen.height();
        paint.setColor(0xffffffff);
        paint.setShader(
                new LinearGradient(0, 0, w, h, 0xffbacfcf, 0xff426189, Shader.TileMode.CLAMP));
        c.drawRect(0, 0, w, h, paint);
        paint.setShader(null);
        ridge.reset();
        ridge.moveTo(0, h * .76f);
        ridge.cubicTo(w * .25f, h * .57f, w * .42f, h * .69f, w * .64f, h * .49f);
        ridge.cubicTo(w * .80f, h * .35f, w * .85f, h * .34f, w, h * .29f);
        ridge.lineTo(w, h);
        ridge.lineTo(0, h);
        ridge.close();
        paint.setColor(0xff567798);
        c.drawPath(ridge, paint);
        ridge.reset();
        ridge.moveTo(0, h * .88f);
        ridge.cubicTo(w * .48f, h * .65f, w * .50f, h * .91f, w, h * .44f);
        ridge.lineTo(w, h);
        ridge.lineTo(0, h);
        ridge.close();
        paint.setColor(0xff304c6a);
        c.drawPath(ridge, paint);
        paint.setColor(0x88ffffff);
        c.drawRoundRect(w * .38f, h - 5 * d, w * .62f, h - 3 * d, d, d, paint);
        c.restore();
        c.save();
        c.clipPath(clip);
        c.translate(island.left, island.top);
        art.draw(
                c,
                island.width(),
                island.height(),
                form.notch,
                form.drop,
                amount,
                unit,
                "Winter Island",
                "Так выглядит уведомление");
        c.restore();
    }

    @Override
    public boolean onTouchEvent(MotionEvent e) {
        bounds();
        float x = e.getX(), y = e.getY();
        switch (e.getActionMasked()) {
            case MotionEvent.ACTION_DOWN:
                if (!screen.contains(x, y)) return false;
                getParent().requestDisallowInterceptTouchEvent(true);
                boolean near =
                        x >= island.left - 8 * d
                                && x <= island.right + 8 * d
                                && y >= island.top - 8 * d
                                && y <= island.bottom + 8 * d;
                grabX = near ? x - island.left : island.width() / 2;
                grabY = near ? y - island.top : island.height() / 2;
                dragging = true;
                if (!near) place(x, y);
                return true;
            case MotionEvent.ACTION_MOVE:
                if (dragging) place(x, y);
                return dragging;
            case MotionEvent.ACTION_UP:
                if (dragging) {
                    place(x, y);
                    performClick();
                }
            // fall through to release the surrounding scroll view
            case MotionEvent.ACTION_CANCEL:
                dragging = false;
                getParent().requestDisallowInterceptTouchEvent(false);
                return true;
            default:
                return dragging;
        }
    }

    private void place(float x, float y) {
        listener.place(
                Config.percentage(
                        x - grabX - screen.left, screen.width() - island.width(), config.x),
                Config.percentage(
                        y - grabY - screen.top, screen.height() - island.height(), config.y));
    }

    @Override
    public boolean performClick() {
        super.performClick();
        return true;
    }
}
