package gmd.wintersnow.tube;

import gmd.wintersnow.integration.WinterIntegration;
import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.*;
import android.graphics.drawable.*;
import android.view.*;
import android.widget.*;
import androidx.core.graphics.PathParser;

final class Looks {
  static int BASE = 0xff0f0f0f,
      SURFACE = 0xff141414,
      TILE = 0xff282828,
      TEXT = 0xfff1f1f1,
      MUTED = 0xffaaaaaa,
      LINE = 0xff373737,
      ON = 0xff122331;
  static void palette(Context c) {
    boolean dark = WinterIntegration.dark(c);
    BASE=dark?0xff101317:0xfff6f7fa; SURFACE=dark?0xff171c22:0xffffffff;
    TILE=dark?0xff262e37:0xffe2e8ee; TEXT=dark?0xffedf2fa:0xff17232d;
    MUTED=dark?0xffacbac9:0xff4c5d6b; LINE=dark?0xff36414d:0xffcad4df;
  }
  static final int[] COLORS = {0xffa5d6ff, 0xffd0baff, 0xff96e4cc};
  static final String[] NAMES = {"Иней", "Сирень", "Полярная мята"};

  static int dp(Context c, float d) {
    return Math.round(c.getResources().getDisplayMetrics().density * d);
  }

  static GradientDrawable bg(Context c, int color, int r) {
    return WinterIntegration.surface(c, color, r);
  }

  static RippleDrawable tap(Context c, int color, int r) {
    return new RippleDrawable(ColorStateList.valueOf(0x3993bcdc), bg(c, color, r), bg(c, -1, r));
  }

  static TextView label(Context c, String s, int sp, int color, boolean bold) {
    TextView t = new TextView(c);
    t.setText(s);
    t.setTextColor(color);
    t.setTextSize(sp);
    t.setTypeface(Typeface.create(bold ? "sans-serif-medium" : "sans-serif", Typeface.NORMAL));
    t.setIncludeFontPadding(false);
    return t;
  }

  static String glyph(String k) {
    switch (k) {
      case "feed":
        return "M3 10.5 12 3l9 7.5V21h-6v-7H9v7H3z";
      case "shorts":
        return "M14 3l-7 4a4 4 0 0 0 0 7l-1 1a4 4 0 0 0 5 6l7-4a4 4 0 0 0 0-7l1-1a4 4 0 0 0-5-6zM10 10l5 2-5 3z";
      case "subs":
        return "M7 3h10M4 6h16M3 9h18v12H3zM10 12l5 3-5 3z";
      case "person":
        return "M21 12a9 9 0 1 1-18 0a9 9 0 1 1 18 0M15 10a3 3 0 1 1-6 0a3 3 0 1 1 6 0M6 18q6-7 12 0";
      case "music":
        return "M9 17V5l11-2v12M9 17a3 3 0 1 1-6 0a3 3 0 1 1 6 0M20 15a3 3 0 1 1-6 0a3 3 0 1 1 6 0";
      case "queue":
        return "M3 5h16M3 10h13M3 15h7M15 14l6 4-6 4z";
      case "saved":
        return "M6 4h12v17l-6-4-6 4z";
      case "settings":
        return "M3 7h6m4 0h8M3 17h10m4 0h4M13 7a2 2 0 1 1-4 0a2 2 0 1 1 4 0M17 17a2 2 0 1"
            + " 1-4 0a2 2 0 1 1 4 0";
      case "search":
        return "M17 10a7 7 0 1 1-14 0a7 7 0 1 1 14 0M15.5 15.5 21 21";
      case "close":
        return "M5 5l14 14M19 5 5 19";
      case "plus":
        return "M4 12h16M12 4v16";
      case "play":
        return "M7 4l13 8L7 20z";
      case "next":
        return "M4 5l11 7-11 7zM20 5v14";
      case "more":
        return "M5 11.5v1M12 11.5v1M19 11.5v1";
      case "link":
        return "M9 15l6-6M7.5 10 5 12.5a4.6 4.6 0 0 0 6.5 6.5l3-3M16.5 14l2.5-2.5a4.6 4.6 0"
            + " 0 0-6.5-6.5l-3 3";
      case "up":
        return "M5 14l7-7 7 7";
      case "trash":
        return "M3 6h18M9 6V3h6v3M6 8l1 13h10l1-13M10 10v7m4-7v7";
      case "check":
        return "M3 12l6 6L21 6";
      case "download":
        return "M12 3v12m-5-5 5 5 5-5M4 16v5h16v-5";
      case "back":
        return "M19 12H5m7-7-7 7 7 7";
      case "share":
        return "M3 13v7h18v-7M12 16V3m-5 5 5-5 5 5";
      default:
        return "M3 6h18v13H3zM10 9l5 3-5 3z";
    }
  }

  static Drawable icon(Context c, String name, int color) {
    return new Drawable() {
      final Path path = PathParser.createPathFromPathData(glyph(name));
      final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
      ColorStateList tint = ColorStateList.valueOf(color);

      @Override
      public void setTintList(ColorStateList colors) {
        tint = colors == null ? ColorStateList.valueOf(color) : colors;
        invalidateSelf();
      }

      @Override
      public boolean isStateful() {
        return tint != null && tint.isStateful();
      }

      @Override
      protected boolean onStateChange(int[] states) {
        invalidateSelf();
        return true;
      }

      public void draw(Canvas canvas) {
        Rect b = getBounds();
        float size = Math.min(b.width(), b.height());
        canvas.save();
        canvas.translate(b.centerX() - size / 2, b.centerY() - size / 2);
        canvas.scale(size / 24f, size / 24f);
        p.setColor(tint.getColorForState(getState(), color));
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(1.9f);
        p.setStrokeJoin(Paint.Join.ROUND);
        p.setStrokeCap(Paint.Cap.ROUND);
        canvas.drawPath(path, p);
        canvas.restore();
      }

      public int getIntrinsicWidth() {
        return dp(c, 24);
      }

      public int getIntrinsicHeight() {
        return dp(c, 24);
      }

      public void setAlpha(int a) {}

      public void setColorFilter(ColorFilter f) {
        p.setColorFilter(f);
      }

      public int getOpacity() {
        return PixelFormat.TRANSLUCENT;
      }
    };
  }

  static ImageButton button(Context c, String key, String title, int tint, int bg, Runnable run) {
    ImageButton b = new ImageButton(c);
    int pad = dp(c, 12);
    b.setPadding(pad, pad, pad, pad);
    b.setImageDrawable(icon(c, key, tint));
    b.setContentDescription(title);
    b.setBackground(tap(c, bg, 24));
    b.setOnClickListener(v -> run.run());
    return b;
  }

  /** One still composition for each empty collection, scaled to the native panel. */
  static final class Reel extends View {
    final int color;
    final boolean saved;
    final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    final Path path = new Path();

    Reel(Context c, int color, boolean saved) {
      super(c);
      this.color = color;
      this.saved = saved;
      setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
    }

    protected void onDraw(Canvas c) {
      float w = getWidth(), h = getHeight(), s = Math.min(w / 330f, h / 152f);
      c.save();
      c.translate(w / 2, h / 2);
      c.scale(s, s);
      p.setStyle(Paint.Style.STROKE);
      p.setStrokeWidth(1);
      p.setColor(0xff3a4b60);
      for (int i = 0; i < 3; i++) {
        c.drawOval(-130 - i * 10, -39 - i * 6, 130 + i * 10, 39 + i * 6, p);
      }
      c.rotate(-9);
      p.setStyle(Paint.Style.FILL);
      p.setColor(0xff52647f);
      c.drawRoundRect(-50, -37, 33, 26, 12, 12, p);
      p.setColor(0xff7c91ab);
      c.drawRoundRect(-41, -29, 42, 34, 13, 13, p);
      p.setColor(color);
      c.drawRoundRect(-32, -21, 51, 43, 14, 14, p);
      p.setColor(ON);
      path.rewind();
      if (saved) {
        path.moveTo(0, -6);
        path.lineTo(22, -6);
        path.lineTo(22, 28);
        path.lineTo(11, 21);
        path.lineTo(0, 28);
      } else {
        path.moveTo(1, -5);
        path.lineTo(25, 11);
        path.lineTo(1, 26);
      }
      path.close();
      c.drawPath(path, p);
      sparkle(c, 76, -24, 8);
      sparkle(c, -86, 17, 5);
      c.restore();
    }

    void sparkle(Canvas c, int x, int y, int r) {
      p.setColor(color);
      path.rewind();
      path.moveTo(x, y - r);
      path.quadTo(x, y, x + r, y);
      path.quadTo(x, y, x, y + r);
      path.quadTo(x, y, x - r, y);
      path.quadTo(x, y, x, y - r);
      c.drawPath(path, p);
    }
  }
}
