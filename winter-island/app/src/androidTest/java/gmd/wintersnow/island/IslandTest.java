package gmd.wintersnow.island;

import static org.junit.Assert.*;

import android.graphics.Bitmap;
import android.graphics.Canvas;

import org.junit.Test;

public class IslandTest {
    @Test
    public void placementPreservesEdgesOnFoldAndRotation() {
        for (int length : new int[] {393, 880, 1600}) {
            for (int extent : new int[] {18, 110, 340}) {
                for (int percent : new int[] {0, 27, 50, 83, 100}) {
                    int position = Config.place(length, extent, percent);
                    assertTrue(position >= 0 && position + extent <= length);
                    assertEquals(percent, Config.percentage(position, length - extent, 0), 1);
                }
            }
        }
        assertEquals(0, Config.place(100, 140, 100));
        assertEquals(66, Config.percentage(200, 0, 66));
    }

    private Bitmap render(String shape, float expansion) {
        Bitmap image = Bitmap.createBitmap(200, 80, Bitmap.Config.ARGB_8888);
        new IslandArt()
                .draw(
                        new Canvas(image),
                        200,
                        80,
                        Config.NOTCH.equals(shape) ? 1 : 0,
                        Config.DROP.equals(shape) ? 1 : 0,
                        expansion,
                        1,
                        "Winter",
                        "Тест");
        return image;
    }

    @Test
    public void threeSilhouettesUnfoldIntoSameBubble() {
        Bitmap capsule = render(Config.CAPSULE, 0),
                notch = render(Config.NOTCH, 0),
                drop = render(Config.DROP, 0);
        assertFalse(capsule.sameAs(notch));
        assertFalse(capsule.sameAs(drop));
        assertFalse(drop.sameAs(notch));
        assertNotEquals(0, notch.getPixel(7, 1));
        assertEquals(0, drop.getPixel(65, 1));
        assertTrue(render(Config.CAPSULE, 1).sameAs(render(Config.DROP, 1)));
        assertTrue(render(Config.NOTCH, 1).sameAs(render(Config.DROP, 1)));
    }
}
