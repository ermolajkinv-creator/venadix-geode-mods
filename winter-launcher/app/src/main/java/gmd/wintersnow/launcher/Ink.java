package gmd.wintersnow.launcher;

import gmd.wintersnow.integration.WinterIntegration;
import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.*;
import android.graphics.drawable.*;
import android.view.View;
import android.widget.*;

import androidx.core.graphics.PathParser;

final class Ink {
    static int PAPER = 0xfff1f8f6,
            MUTED = 0xffb3c9c7,
            NIGHT = 0xff101f27,
            PANEL = 0xff192c32,
            TILE = 0xff263c41;
    static void palette(Context c) {
        boolean night = WinterIntegration.dark(c);
        PAPER=night?0xffeef8f7:0xff183030; MUTED=night?0xffb5c8ca:0xff455d60;
        NIGHT=night?0xff101b23:0xffedf5f4; PANEL=night?0xff1b2b32:0xfff6faf9;
        TILE=night?0xff293c42:0xffdbeae7;
    }
    static final String[] NAMES = {"Лагуна", "Ирис", "Янтарь"};
    static final int[] TINT = {0xffa4efcf, 0xffd0c0ff, 0xffffcf9d};

    static int dp(Context c, float d) {
        return Math.round(c.getResources().getDisplayMetrics().density * d);
    }

    static GradientDrawable bg(Context c, int color, int r) {
        return WinterIntegration.surface(c, color, r);
    }

    static GradientDrawable border(Context c, int color, int r, int stroke) {
        GradientDrawable b = bg(c, color, r);
        b.setStroke(dp(c, 1), stroke);
        return b;
    }

    static RippleDrawable tap(Drawable base) {
        return new RippleDrawable(ColorStateList.valueOf(0x33c5f8ee), base, null);
    }

    static TextView label(Context c, String s, int size, int color, boolean bold) {
        TextView t = new TextView(c);
        t.setText(s);
        t.setTextSize(size);
        t.setTextColor(color);
        t.setTypeface(Typeface.create(bold ? "sans-serif-medium" : "sans-serif", Typeface.NORMAL));
        t.setIncludeFontPadding(false);
        return t;
    }

    static void headline(TextView t, int weight) {
        t.setTypeface(Typeface.create(t.getResources().getFont(R.font.bricolage), weight, false));
        t.setLetterSpacing(-.04f);
    }

    static final class Symbol extends View {
        final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        final Path path;
        final int size;
        final boolean solid;
        final int tint;

        Symbol(Context c, String glyph, int tint, int dp) {
            super(c);
            this.tint = tint;
            this.size = Ink.dp(c, dp);
            String data;
            boolean fill = false;
            switch (glyph) {
                case "apps":
                    fill = true;
                    data = "M4,4h6v6H4z M14,4h6v6h-6z M4,14h6v6H4z M14,14h6v6h-6z";
                    break;
                case "search":
                    data = "M10.5,3.8a6.7,6.7 0,1 0,.01,0 M16,16l4.7,4.7";
                    break;
                case "settings":
                    data =
                            "M3.5,7h6m4,0h7M3.5,17h10m4,0h3 M13.5,7a2.1,2.1 0,1 1,-4.2,0a2.1,2.1"
                                + " 0,1 1,4.2,0 M17.5,17a2.1,2.1 0,1 1,-4.2,0a2.1,2.1 0,1 1,4.2,0";
                    break;
                case "close":
                    data = "M6,6l12,12M18,6L6,18";
                    break;
                case "back":
                    data = "M19,12H5M11,6l-6,6l6,6";
                    break;
                case "info":
                    data = "M12,3a9,9 0,1 0,.01,0M12,11v6M12,7v.5";
                    break;
                case "widget":
                    data = "M3,5h8v8H3z M15,4h6v6h-6z M4,17h6v4H4z M14,14h7v7h-7z";
                    break;
                case "dock":
                    data =
                            "M3,14q0,-2 2,-2h14q2,0 2,2v4q0,2 -2,2H5q-2,0 -2,-2z M7,16h.1 M12,16h.1"
                                    + " M17,16h.1";
                    break;
                case "home":
                    data = "M3,11l9,-8l9,8M5,10v10h5v-6h4v6h5V10";
                    break;
                case "check":
                    data = "M4,12l5,5L20,6";
                    break;
                case "right":
                    data = "M9,5l7,7l-7,7";
                    break;
                case "left":
                    data = "M15,5l-7,7l7,7";
                    break;
                case "minus":
                    data = "M5,12h14";
                    break;
                case "plus":
                    data = "M5,12h14M12,5v14";
                    break;
                case "sun":
                    data =
                            "M16,12a4,4 0,1 1,-8,0a4,4 0,1"
                                + " 1,8,0M12,2v2M12,20v2M2,12h2M20,12h2M5,5l1.5,1.5M17.5,17.5L19,19M5,19l1.5,-1.5M19,5l-1.5,1.5";
                    break;
                default:
                    data = "M12,2l2.2,7.8L22,12l-7.8,2.2L12,22l-2.2,-7.8L2,12l7.8,-2.2z";
            }
            path = PathParser.createPathFromPathData(data);
            solid = fill;
            setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
        }

        @Override
        protected void onDraw(Canvas c) {
            c.save();
            float s = Math.min(size, Math.min(getWidth(), getHeight()));
            c.translate((getWidth() - s) / 2f, (getHeight() - s) / 2f);
            c.scale(s / 24f, s / 24f);
            paint.setColor(tint);
            paint.setStyle(solid ? Paint.Style.FILL : Paint.Style.STROKE);
            paint.setStrokeWidth(1.9f);
            paint.setStrokeCap(Paint.Cap.ROUND);
            paint.setStrokeJoin(Paint.Join.ROUND);
            c.drawPath(path, paint);
            c.restore();
        }
    }

    static final class Flower extends Drawable {
        final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        final Path curve = new Path();

        Flower(int color) {
            p.setColor(color);
        }

        protected void onBoundsChange(Rect b) {
            curve.rewind();
            for (int i = 0; i < 144; i++) {
                double a = i * Math.PI / 72, r = (.94 + .06 * Math.cos(8 * a)) * .5;
                float x = b.exactCenterX() + (float) (Math.cos(a) * b.width() * r),
                        y = b.exactCenterY() + (float) (Math.sin(a) * b.height() * r);
                if (i == 0) curve.moveTo(x, y);
                else curve.lineTo(x, y);
            }
            curve.close();
        }

        public void draw(Canvas c) {
            c.drawPath(curve, p);
        }

        public int getOpacity() {
            return PixelFormat.TRANSLUCENT;
        }

        public void setAlpha(int a) {
            p.setAlpha(a);
            invalidateSelf();
        }

        public void setColorFilter(ColorFilter f) {
            p.setColorFilter(f);
            invalidateSelf();
        }
    }
}
