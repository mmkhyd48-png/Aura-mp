package com.auramp.preview;

import android.graphics.Canvas;
import android.graphics.Bitmap;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;

/** Original, high-contrast vector icons for mobile gameplay. No game artwork is bundled. */
final class TouchGlyphs {
    enum Glyph { RUN, JUMP, CROUCH, DOOR, FIST, AIM, ACTION, GAS, BRAKE, HANDBRAKE, HORN, LEFT, RIGHT }

    private TouchGlyphs() {}
    private static void line(Canvas c,Paint p,float... xy) {
        Path path=new Path();path.moveTo(xy[0],xy[1]);
        for(int i=2;i<xy.length;i+=2)path.lineTo(xy[i],xy[i+1]);
        c.drawPath(path,p);
    }
    private static void head(Canvas c,Paint p,float x,float y) {
        p.setStyle(Paint.Style.FILL);c.drawCircle(x,y,.14f,p);p.setStyle(Paint.Style.STROKE);
    }
    private static void box(Canvas c, Paint p,float l,float t,float r,float b,float radius) {
        c.drawRoundRect(new RectF(l,t,r,b),radius,radius,p);
    }
    static void draw(Canvas c,Paint p,float x,float y,float radius,Glyph glyph,boolean active) {
        if(radius<=0)return;
        c.save();c.translate(x,y);c.scale(radius,radius);
        p.setStyle(Paint.Style.FILL);p.setColor(active?0xbbc2c2c2:0x55202a35);c.drawCircle(0,0,1,p);
        p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(.045f);p.setColor(active?0xffeeeeee:0x88ffffff);c.drawCircle(0,0,.95f,p);
        p.setColor(0xfff4f4f4);p.setStrokeWidth(.105f);p.setStrokeCap(Paint.Cap.ROUND);p.setStrokeJoin(Paint.Join.ROUND);
        switch(glyph) {
            case RUN:
                head(c,p,.16f,-.58f);line(c,p,.06f,-.39f,-.17f,.03f);
                line(c,p,.06f,-.34f,.37f,-.19f,.54f,-.36f);
                line(c,p,.03f,-.30f,-.35f,-.34f,-.53f,-.11f);
                line(c,p,-.17f,.03f,.18f,.24f,.37f,.60f);
                line(c,p,-.17f,.03f,-.34f,.41f,-.62f,.45f);break;
            case JUMP:
                head(c,p,0,-.58f);line(c,p,0,-.37f,0,.10f);
                line(c,p,0,-.29f,-.32f,-.38f,-.47f,-.58f);
                line(c,p,0,-.29f,.32f,-.38f,.47f,-.58f);
                line(c,p,0,.10f,-.28f,.29f,-.45f,.11f);
                line(c,p,0,.10f,.28f,.30f,.45f,.11f);
                line(c,p,.0f,.63f,.0f,.41f);line(c,p,-.14f,.51f,0,.37f,.14f,.51f);break;
            case CROUCH:
                head(c,p,.32f,-.37f);line(c,p,.20f,-.20f,-.20f,.02f,-.25f,.22f);
                line(c,p,.16f,-.18f,.40f,.03f,.58f,.03f);
                line(c,p,-.25f,.22f,.16f,.37f,.42f,.25f);
                line(c,p,-.25f,.22f,-.45f,.50f,-.64f,.50f);break;
            case DOOR:
                // Side profile and opening arrow.
                line(c,p,-.60f,.34f,-.66f,-.06f,-.40f,-.40f,.30f,-.40f,.62f,-.05f,.62f,.34f);
                line(c,p,-.24f,-.36f,-.24f,.34f,.28f,.34f,.28f,-.36f);
                p.setStyle(Paint.Style.FILL);c.drawCircle(-.40f,.35f,.13f,p);c.drawCircle(.42f,.35f,.13f,p);
                p.setStyle(Paint.Style.STROKE);line(c,p,-.09f,.01f,.10f,.01f);
                line(c,p,.04f,-.04f,.43f,.58f,.39f,.30f);line(c,p,.43f,.58f,.15f,.52f);break;
            case FIST:
                p.setStyle(Paint.Style.FILL);box(c,p,-.42f,-.37f,.43f,.30f,.15f);
                box(c,p,-.24f,.15f,.25f,.58f,.12f);
                p.setStyle(Paint.Style.STROKE);p.setColor(0xff29313b);p.setStrokeWidth(.055f);
                for(float i=-.23f;i<.4f;i+=.19f)line(c,p,i,-.35f,i,-.03f);
                line(c,p,-.20f,.18f,.33f,.18f);break;
            case AIM:
                c.drawCircle(0,0,.48f,p);
                line(c,p,0,-.70f,0,-.24f);line(c,p,0,.24f,0,.70f);
                line(c,p,-.70f,0,-.24f,0);line(c,p,.24f,0,.70f,0);
                p.setStyle(Paint.Style.FILL);c.drawCircle(0,0,.065f,p);break;
            case ACTION:
                // A simple interaction marker, distinct from attack.
                p.setStyle(Paint.Style.STROKE);line(c,p,0,-.58f,0,.14f);
                p.setStyle(Paint.Style.FILL);c.drawCircle(0,.43f,.10f,p);break;
            case GAS:
                box(c,p,-.29f,-.67f,.29f,.67f,.10f);
                for(float i=-.36f;i<=.36f;i+=.24f)line(c,p,-.14f,i,.14f,i);break;
            case BRAKE:
                box(c,p,-.58f,-.37f,.58f,.37f,.11f);
                for(float i=-.37f;i<=.38f;i+=.25f)line(c,p,i,-.16f,i,.16f);break;
            case HANDBRAKE:
                line(c,p,-.62f,.42f,.24f,.42f,.40f,.60f);
                line(c,p,-.40f,.38f,.35f,-.46f);
                p.setStyle(Paint.Style.FILL);c.drawCircle(.37f,-.48f,.16f,p);break;
            case HORN:
                line(c,p,-.56f,-.20f,-.10f,-.20f,.20f,-.46f,.20f,.46f,-.10f,.20f,-.56f,.20f,-.56f,-.20f);
                c.drawArc(new RectF(-.05f,-.50f,.80f,.50f),-50,100,false,p);
                c.drawArc(new RectF(-.15f,-.68f,1.03f,.68f),-48,96,false,p);break;
            case LEFT:case RIGHT:
                float direction=glyph==Glyph.LEFT?-1:1;
                line(c,p,-direction*.45f,0,direction*.45f,0);
                line(c,p,direction*.08f,-.42f,direction*.50f,0,direction*.08f,.42f);break;
        }
        p.setStyle(Paint.Style.FILL);c.restore();
    }

    static void original(Canvas c,Paint p,float x,float y,float radius,Bitmap bitmap,boolean active){
        if(bitmap==null||bitmap.isRecycled()||radius<=0)return;
        p.setStyle(Paint.Style.FILL);
        p.setColor(0xffffffff);
        p.setAlpha(active?255:205);p.setFilterBitmap(true);
        float ratio=Math.min(2*radius/bitmap.getWidth(),2*radius/bitmap.getHeight());
        float halfW=bitmap.getWidth()*ratio/2,halfH=bitmap.getHeight()*ratio/2;
        c.drawBitmap(bitmap,null,new RectF(x-halfW,y-halfH,x+halfW,y+halfH),p);
        p.setAlpha(255);
    }

    static void joystick(Canvas c,Paint p,float x,float y,float r,double sx,double sy,boolean active,boolean wheel) {
        c.save();c.translate(x,y);c.scale(r,r);
        p.setStyle(Paint.Style.FILL);p.setColor(0x55323b46);c.drawCircle(0,0,1,p);
        p.setStyle(Paint.Style.STROKE);p.setStrokeCap(Paint.Cap.ROUND);p.setStrokeWidth(.05f);p.setColor(0x99ffffff);c.drawCircle(0,0,.95f,p);
        if(wheel){
            c.rotate((float)sx*90);
            p.setStrokeWidth(.13f);p.setColor(0xbbffffff);c.drawCircle(0,0,.75f,p);
            for(int i=0;i<3;i++){c.rotate(120);line(c,p,0,0,0,-.74f);}
            p.setStyle(Paint.Style.FILL);c.drawCircle(0,0,.25f,p);
        }else{
            double norm=Math.max(1,Math.hypot(sx,sy));
            p.setStyle(Paint.Style.FILL);p.setColor(active?0xccffffff:0x99ffffff);
            c.drawCircle((float)(sx/norm)*.60f,-(float)(sy/norm)*.60f,.32f,p);
            p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(.035f);p.setColor(0x66ffffff);
            c.drawCircle(0,0,.55f,p);
        }
        p.setStyle(Paint.Style.FILL);c.restore();
    }
}
