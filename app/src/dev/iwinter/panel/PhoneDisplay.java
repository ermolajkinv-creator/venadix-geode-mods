// SPDX-License-Identifier: GPL-3.0-or-later
package dev.iwinter.panel;

/** The phone's logical size and the pixels drawn per point, fixed for one boot. */
final class PhoneDisplay {
    static final String PREFS = "phone-display", WIDTH = "points", SCALE = "scale";
    static final String PIXEL_PERFECT = "pixel-perfect";
    static final int AUTO = -1;
    // 360 pt at 3x is 1080 pixels wide: on the many 1080 x 2340 (19.5:9) phones, such as the
    // Galaxy A56, the tall-screen height below makes it exactly the panel's resolution, so iOS
    // draws no more pixels than the screen has. kernel/identity.cpp accepts the same widths.
    static final int[] WIDTHS = {320, 346, 360, 390, 406, 460, 520};
    static final String FOLD = "fold-fit";
    static final int[] INNER = {640, 664, 688, 720, 744, 784, 816};
    private final int shortSide, longSide;
    final boolean wide;
    final boolean adapt;
    static boolean inside(int w, int h, float density) {
        return w > 0 && h > 0 && density > 0 && Math.min(w,h) / density >= 540
                && Math.max(w,h) <= 1.6f * Math.min(w,h);
    }
    final int points, quality, scale, width, height;

    PhoneDisplay(int requested, int quality) {
        this(requested, quality, false);
    }

    PhoneDisplay(int requested, int quality, boolean saving) {
        this(requested, quality, saving, 0, 0);
    }

    PhoneDisplay(int requested, int quality, boolean saving, int shortSide, int longSide) {
        this(requested, quality, saving, shortSide, longSide, false, false);
    }

    PhoneDisplay(int requested, int quality, boolean saving, int shortSide, int longSide,
                 boolean adapt, boolean inner) {
        this.adapt = adapt;
        this.wide = adapt && inner;
        this.shortSide = shortSide;
        this.longSide = longSide;
        int valid = 390;
        for (int w : WIDTHS) if (w == requested) valid = w;
        points = valid;
        this.quality = quality == AUTO || quality == 2 ? quality : 3;
        scale = this.quality == AUTO ? (saving ? 2 : 3) : this.quality;
        int logical = points;
        if (wide) for (int i=0; i<WIDTHS.length; i++) if (points==WIDTHS[i]) logical=INNER[i];
        width = logical * scale;
        // Round in points first so both backing scales have the same layout and even pixels.
        float ratio = shortSide > 0 ? (float) longSide / shortSide : 0;
        if (wide) ratio = Math.max(1f, Math.min(1.6f, ratio));
        else if (ratio < 844f / 390 || ratio > (adapt ? 2.65f : 21f / 9)) ratio = 844f / 390;
        height = 2 * Math.round(logical * ratio / 2) * scale;
    }

    // The 20G81 software compositor sends every pixel over the panel link.
    // Keep the Fold's logical dimensions at 4/9 of the default pixel count.
    // Explicit quality settings (including Auto) and later CLI overrides win.
    PhoneDisplay forCompositor(boolean mixed, boolean explicit) {
        return mixed && wide && !explicit
                ? new PhoneDisplay(points, 2, false, shortSide, longSide, adapt, wide) : this;
    }

    String spec() { return mode() + "@" + scale; }

    /** Snap an initial contact at the host rim to the corresponding edge of a 1:1 frame. */
    static float snapToHostRim(float y, int hostHeight, float top, float bottom, float band) {
        if (y >= hostHeight - band) return bottom;
        if (y <= band) return top;
        return y;
    }

    PhoneDisplay effective(java.util.List<String> args) {
        int i = args.lastIndexOf("--phone-display");
        if (i < 0 && args.contains("--panel")) return null;
        if (i < 0) return standard() ? null : this;
        if (i + 1 < args.size()) {
            for (int w : WIDTHS) for (int s = 2; s <= 3; s++) {
                PhoneDisplay candidate = new PhoneDisplay(w, s);
                if (candidate.spec().equals(args.get(i + 1))) return candidate;
                candidate = new PhoneDisplay(w, s, false, shortSide, longSide, adapt, wide);
                if (candidate.spec().equals(args.get(i + 1))) return candidate;
            }
        }
        throw new IllegalArgumentException("Invalid --phone-display");
    }

    // MobileGestalt saves the scale from /chosen across boots, even when the panel
    // has changed. Drop just its generated cache before launchd starts any clients.
    static boolean refreshScale(java.io.File root, int previous, int scale) {
        if (previous == scale) return true;
        java.io.File cache = new java.io.File(root, "private/var/containers/Shared/SystemGroup/"
                + "systemgroup.com.apple.mobilegestaltcache/Library/Caches/com.apple.MobileGestalt.plist");
        return cache.delete() || !cache.exists();
    }

    boolean standard() { return width == 1170 && height == 2532; }

    /** Whether the iPhone's resolution is the host panel's, in portrait (the view may still scale it). */
    boolean nativeFit() { return shortSide > 0 && width == shortSide && height == longSide; }
    String mode() { return width + "x" + height; }
}
