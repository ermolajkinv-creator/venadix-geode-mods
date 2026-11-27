package gmd.wintersnow.island;

import android.animation.ValueAnimator;
import android.view.View;
import android.view.animation.PathInterpolator;

/** Shape weights shared by the settings preview and the real overlay. */
final class FormTransition {
    private final View view;
    private String selection;
    private ValueAnimator animator;
    float notch, drop;

    FormTransition(View view, String selection) {
        this.view = view;
        set(selection);
    }

    void set(String next) {
        if (next.equals(selection)) return;
        stop();
        float endNotch = Config.NOTCH.equals(next) ? 1 : 0;
        float endDrop = Config.DROP.equals(next) ? 1 : 0;
        boolean animate =
                selection != null && view.isShown() && ValueAnimator.areAnimatorsEnabled();
        selection = next;
        if (!animate) {
            notch = endNotch;
            drop = endDrop;
            view.invalidate();
            return;
        }
        float startNotch = notch, startDrop = drop;
        animator = ValueAnimator.ofFloat(0, 1);
        animator.setDuration(320);
        animator.setInterpolator(new PathInterpolator(.2f, .78f, .2f, 1));
        animator.addUpdateListener(
                frame -> {
                    float t = (float) frame.getAnimatedValue();
                    notch = startNotch + (endNotch - startNotch) * t;
                    drop = startDrop + (endDrop - startDrop) * t;
                    view.invalidate();
                });
        animator.start();
    }

    void stop() {
        if (animator != null) {
            animator.cancel();
            animator = null;
        }
    }
}
