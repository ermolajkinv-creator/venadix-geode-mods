// SPDX-License-Identifier: GPL-3.0-or-later
package dev.iwinter.panel;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;

/** The folds of the iWinter monogram settle in sequence. */
final class BootAnimation {
    static final float INTRO=1.65f, WIDTH=64, TOP=-31, BOTTOM=22;
    private static final int[] colors={0xffc4f9ff,0xff56b7ff,0xffc4f9ff,0xff5fe7dc,0xffffffff};
    private final Paint fill=new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Path[] parts={
        facet(22,36,34,36,46,71,39,76), facet(39,76,54,42,61,51,50,76),
        facet(54,42,68,61,69,76,58,76,49,53),facet(58,76,74,36,86,36,69,76),
        facet(54,23,56.8f,29.2f,63,32,56.8f,34.8f,54,41,51.2f,34.8f,45,32,51.2f,29.2f)
    };
    private static Path facet(float... xy) {
        Path p=new Path();p.moveTo(xy[0],xy[1]);
        for(int i=2;i<xy.length;i+=2)p.lineTo(xy[i],xy[i+1]);
        p.close();return p;
    }
    void draw(Canvas canvas,float x,float y,float unit,float t) {
        canvas.save();canvas.translate(x,y);canvas.scale(unit,unit);canvas.translate(-54,-54);
        for(int i=0;i<parts.length;i++){
            float u=Math.min(1,Math.max(0,(t-i*.13f)/.56f));
            float k=u*u*(3-2*u);
            canvas.save();
            if(i==4) canvas.rotate((k-1)*90,54,32);
            canvas.translate(0,(1-k)*(i==4?-12:9));
            fill.setColor(colors[i]);fill.setAlpha((int)(255*k));
            canvas.drawPath(parts[i],fill);canvas.restore();
        }
        canvas.restore();
    }
}
