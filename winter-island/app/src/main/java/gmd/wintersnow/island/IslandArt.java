package gmd.wintersnow.island;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Typeface;
import android.text.TextPaint;
import android.text.TextUtils;

final class IslandArt {
    private final Path path = new Path();
    private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final TextPaint text = new TextPaint(Paint.ANTI_ALIAS_FLAG);
    private final float[] points = new float[26];
    // Right-hand cubic curves from top centre to bottom centre. Mirror them for the left side.
    private static final float[] NOTCH = {
        .5f, 0, .68f, 0, .87f, 0, 1, 0, .89f, .035f, .87f, .23f, .84f, .49f, .81f, .81f, .76f, 1,
        .67f, 1, .61f, 1, .55f, 1, .5f, 1
    };
    private static final float[] DROP = {
        .5f, 0, .51f, .12f, .59f, .19f, .70f, .27f, .87f, .39f, 1, .47f, 1, .63f, 1, .85f, .81f, 1,
        .63f, .99f, .57f, 1, .53f, 1, .5f, 1
    };
    private static final Typeface MEDIUM = Typeface.create("sans-serif-medium", Typeface.NORMAL);

    void draw(
            Canvas canvas,
            float w,
            float h,
            float notch,
            float drop,
            float expanded,
            float dp,
            String source,
            String title) {
        if (w < 1 || h < 1) return;
        float a = Math.min(w, h) / (2 * w), b = Math.min(w, h) / (2 * h);
        final float k = .552285f;
        // Four segments keep the curvature continuous when a notch unfolds into a notification.
        points[0] = .5f;
        points[1] = 0;
        segment(2, .5f, 0, 1 - a, 0, 1 - a, 0);
        segment(8, 1 - a + k * a, 0, 1, b - k * b, 1, b);
        segment(14, 1, 1 - b, 1, 1 - b, 1, 1 - b);
        segment(20, 1, 1 - b + k * b, 1 - a + k * a, 1, 1 - a, 1);
        float n = notch * (1 - expanded), d = drop * (1 - expanded);
        for (int i = 0; i < points.length; i++) {
            points[i] += (NOTCH[i] - points[i]) * n + (DROP[i] - points[i]) * d;
        }
        path.reset();
        path.moveTo(points[0] * w, points[1] * h);
        for (int i = 2; i < 26; i += 6)
            path.cubicTo(
                    points[i] * w,
                    points[i + 1] * h,
                    points[i + 2] * w,
                    points[i + 3] * h,
                    points[i + 4] * w,
                    points[i + 5] * h);
        path.lineTo((1 - points[24]) * w, points[25] * h);
        for (int i = 20; i >= 2; i -= 6)
            path.cubicTo(
                    (1 - points[i + 2]) * w,
                    points[i + 3] * h,
                    (1 - points[i]) * w,
                    points[i + 1] * h,
                    (1 - points[i - 2]) * w,
                    points[i - 1] * h);
        path.close();
        fill.setColor(0xff070c14);
        canvas.drawPath(path, fill);
        float dot = Math.min(Math.min(w, h) * .09f, 3.5f * dp);
        float dotX = w * .5f + (18 * dp - w * .5f) * expanded;
        float dotY = h * (.56f - .06f * expanded);
        fill.setColor(0xff8be5df);
        canvas.drawCircle(dotX, dotY, dot, fill);
        if (expanded <= .25f || source == null) return;
        int alpha = (int) (255 * (expanded - .25f) / .75f);
        float left = 33 * dp, available = w - left - 15 * dp;
        if (available < 10 * dp) return;
        canvas.save();
        canvas.clipPath(path);
        text.setTypeface(MEDIUM);
        text.setColor(0xff9ee8df);
        text.setAlpha(alpha);
        text.setTextSize(12 * dp);
        line(canvas, source, left, h / 2 - 3 * dp, available);
        text.setColor(0xfffafcff);
        text.setAlpha(alpha);
        text.setTextSize(15 * dp);
        line(canvas, title, left, h / 2 + 16 * dp, available);
        canvas.restore();
    }

    private void segment(int i, float x1, float y1, float x2, float y2, float x, float y) {
        points[i] = x1;
        points[i + 1] = y1;
        points[i + 2] = x2;
        points[i + 3] = y2;
        points[i + 4] = x;
        points[i + 5] = y;
    }

    private void line(Canvas c, String s, float x, float y, float width) {
        c.drawText(
                TextUtils.ellipsize(s, text, width, TextUtils.TruncateAt.END).toString(),
                x,
                y,
                text);
    }
}
