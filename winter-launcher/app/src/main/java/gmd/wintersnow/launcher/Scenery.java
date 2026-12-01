package gmd.wintersnow.launcher;

import android.content.Context;
import android.graphics.*;
import android.view.View;

import java.util.Random;

/** Static, resolution-independent landscape; nothing runs between home-screen interactions. */
final class Scenery extends View {
    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.DITHER_FLAG);
    private final Path path = new Path();
    private Picture picture;
    private int palette;
    private boolean wallpaper;
    private static final int[][] PALETTES = {
        {
            0xff102733,
            0xff24545d,
            0xffacc8b4,
            0xffa5ffd5,
            0xff63c5c6,
            0xff5e858b,
            0xff315961,
            0xff1a373e,
            0xff0f232c,
            0xffd8efe0
        },
        {
            0xff211d37,
            0xff4a4369,
            0xffc7abc7,
            0xffc5bafa,
            0xffa4badf,
            0xff827c9c,
            0xff524b68,
            0xff302e46,
            0xff1a1b29,
            0xffeadff4
        },
        {
            0xff352633,
            0xff71555e,
            0xffe7b791,
            0xfff8d39e,
            0xffce9aa4,
            0xffa4837d,
            0xff74585a,
            0xff49363e,
            0xff281f2a,
            0xffffe7ba
        }
    };

    Scenery(Context c) {
        super(c);
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
    }

    void look(int index, boolean system) {
        if (picture == null || index != palette || system != wallpaper) {
            palette = index;
            wallpaper = system;
            record();
            invalidate();
        }
    }

    protected void onSizeChanged(int w, int h, int ow, int oh) {
        record();
    }

    private void solid(int c) {
        p.setShader(null);
        p.setColor(c);
        p.setStyle(Paint.Style.FILL);
    }

    private static int alpha(int c, int a) {
        return (c & 0xffffff) | (a << 24);
    }

    private void record() {
        int width = getWidth(), height = getHeight();
        if (width < 1 || height < 1) return;
        Picture pic = new Picture();
        Canvas c = pic.beginRecording(width, height);
        int[] v = PALETTES[palette];
        if (wallpaper) {
            solid(-1);
            p.setShader(
                    new LinearGradient(
                            0,
                            0,
                            0,
                            height,
                            new int[] {0x66041925, 0x08041925, 0xa806121b},
                            new float[] {0, .44f, 1},
                            Shader.TileMode.CLAMP));
            c.drawRect(0, 0, width, height, p);
        } else {
            float s = width / 420f, h = height / s;
            c.scale(s, s);
            float horizon = h * .59f;
            solid(-1);
            p.setShader(
                    new LinearGradient(
                            0,
                            0,
                            0,
                            horizon * 1.35f,
                            new int[] {v[0], v[1], v[2], v[6]},
                            new float[] {0, .47f, .83f, 1},
                            Shader.TileMode.CLAMP));
            c.drawRect(0, 0, 420, h, p);
            Random rng = new Random(483);
            for (int i = 0; i < 90; i++) {
                float x = rng.nextFloat() * 420, y = rng.nextFloat() * horizon * .96f;
                solid(alpha(v[9], 40 + rng.nextInt(95)));
                c.drawCircle(x, y, .23f + rng.nextFloat() * .57f, p);
            }
            float ay = horizon * .85f;
            c.save();
            c.translate(0, ay);
            float abs = Math.min(1.25f, h / 670f);
            c.scale(1, abs);
            // Long silk-like folds of an aurora sweep down into the pass.
            for (int i = 0; i < 70; i++) {
                float t = i / 69f;
                path.rewind();
                path.moveTo(445, -330 + t * 87);
                path.cubicTo(
                        350 - t * 8,
                        -278 + t * 73,
                        360 + t * 12,
                        -150 + t * 63,
                        260 + t * 19,
                        -109 + t * 29);
                path.cubicTo(
                        190 + t * 22,
                        -82 + t * 13,
                        132 + t * 12,
                        -90 + t * 12,
                        113 + t * 11,
                        -29 + t * 9);
                path.cubicTo(168, -71 + t * 17, 210, -60 + t * 14, 264 + t * 19, -80 + t * 27);
                path.cubicTo(349 + t * 12, -102 + t * 51, 372, -188 + t * 62, 445, -275 + t * 81);
                path.close();
                solid(-1);
                p.setShader(
                        new LinearGradient(
                                140,
                                -10,
                                400,
                                -290,
                                new int[] {
                                    alpha(v[3], 0),
                                    alpha(v[3], 3 + (int) (5 * Math.pow(Math.sin(t * Math.PI), 2))),
                                    alpha(v[4], 2)
                                },
                                null,
                                Shader.TileMode.CLAMP));
                c.drawPath(path, p);
            }
            float sunX = 310, sunY = -53;
            solid(-1);
            p.setShader(
                    new RadialGradient(
                            sunX,
                            sunY,
                            65,
                            new int[] {alpha(v[9], 105), alpha(v[9], 34), alpha(v[9], 0)},
                            new float[] {0, .48f, 1},
                            Shader.TileMode.CLAMP));
            c.drawCircle(sunX, sunY, 65, p);
            solid(v[9]);
            c.drawCircle(sunX, sunY, 12, p);
            c.restore();
            // The strata keep the composition readable on the outer and inner Fold displays.
            float m = Math.min(1.45f, h / 630f);
            c.save();
            c.translate(0, horizon);
            c.scale(1, m);
            ridge(
                    c,
                    v[5],
                    new float[] {
                        0, 6, 40, -9, 64, -6, 111, -32, 122, -28, 151, -44, 171, -34, 202, -59, 219,
                        -67, 252, -47, 274, -53, 302, -34, 335, -51, 366, -71, 386, -58, 420, -86
                    },
                    h / m);
            ridge(
                    c,
                    alpha(v[9], 135),
                    new float[] {
                        174, -34, 202, -59, 219, -67, 241, -53, 217, -57, 212, -52, 205, -54, 199,
                        -47
                    },
                    -1);
            ridge(
                    c,
                    v[6],
                    new float[] {
                        0, -36, 38, -27, 62, -34, 94, -12, 132, 5, 157, 2, 193, 20, 222, 17, 252, 4,
                        284, 10, 327, -10, 354, -7, 385, -25, 420, -30
                    },
                    h / m);
            ridge(
                    c,
                    v[7],
                    new float[] {
                        0, 29, 44, 41, 97, 54, 143, 50, 197, 58, 224, 45, 256, 38, 287, 19, 310, 25,
                        353, 7, 385, 5, 420, -2
                    },
                    h / m);
            rng = new Random(14);
            for (int i = 0; i < 70; i++) {
                float x = rng.nextFloat() * 445 - 8;
                float y = 64 - x * .13f + (float) Math.sin(x * .022) * 6;
                float tree = 3 + rng.nextFloat() * 10;
                solid(v[7]);
                path.rewind();
                path.moveTo(x, y - tree);
                path.lineTo(x - tree * .26f, y);
                path.lineTo(x + tree * .25f, y);
                path.close();
                c.drawPath(path, p);
            }
            ridge(
                    c,
                    v[8],
                    new float[] {
                        0, 83, 34, 81, 69, 87, 122, 91, 157, 108, 208, 113, 267, 122, 315, 113, 360,
                        114, 420, 102
                    },
                    h / m);
            c.restore();
        }
        pic.endRecording();
        picture = pic;
    }

    private void ridge(Canvas c, int color, float[] coords, float bottom) {
        solid(color);
        path.rewind();
        path.moveTo(coords[0], coords[1]);
        for (int i = 2; i < coords.length; i += 2) path.lineTo(coords[i], coords[i + 1]);
        if (bottom > 0) {
            path.lineTo(425, bottom);
            path.lineTo(-5, bottom);
        }
        path.close();
        c.drawPath(path, p);
    }

    @Override
    protected void onDraw(Canvas c) {
        if (picture != null) c.drawPicture(picture);
    }
}
