package com.auramp.preview;

import android.content.Context;
import android.opengl.GLSurfaceView;
import android.view.MotionEvent;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

public final class GameplayView extends GLSurfaceView implements AutoCloseable {
    private final GameplayNative game;
    private int moveId=-1, lookId=-1;
    private float originX, originY, lastX;
    private double strafe, forward;
    private boolean jump;
    private volatile boolean closed;
    public GameplayView(Context context, GameplayNative session) {
        super(context);
        game=session;
        setEGLContextClientVersion(3);
        setEGLConfigChooser(8,8,8,8,24,0);
        setRenderer(new Renderer() {
            private int width,height;
            private long last;
            public void onSurfaceCreated(GL10 gl,EGLConfig config){last=0;}
            public void onSurfaceChanged(GL10 gl,int w,int h){width=w;height=h;}
            public void onDrawFrame(GL10 gl){
                if(closed||width<=0||height<=0)return;
                long now=System.nanoTime();
                double elapsed=last==0?0:Math.min(0.1,(now-last)*1e-9);
                last=now;
                try {game.render(elapsed,width,height);}
                catch(IllegalStateException e){
                    closed=true;
                    game.close();
                    android.util.Log.e("AuraGameplay","Render failed",e);
                }
            }
        });
        setRenderMode(RENDERMODE_CONTINUOUSLY);
    }
    @Override public boolean onTouchEvent(MotionEvent event){
        if(closed)return false;
        int action=event.getActionMasked(), i=event.getActionIndex();
        double yaw=0;
        if(action==MotionEvent.ACTION_DOWN||action==MotionEvent.ACTION_POINTER_DOWN){
            float x=event.getX(i),y=event.getY(i);
            if(x<getWidth()*0.5f && moveId<0){
                moveId=event.getPointerId(i);originX=x;originY=y;
            }else if(x>=getWidth()*0.5f && lookId<0){
                lookId=event.getPointerId(i);lastX=x;
            }
        }else if(action==MotionEvent.ACTION_MOVE){
            int m=event.findPointerIndex(moveId);
            if(m>=0){
                float radius=80*getResources().getDisplayMetrics().density;
                strafe=(event.getX(m)-originX)/radius;
                forward=(originY-event.getY(m))/radius;
            }
            int l=event.findPointerIndex(lookId);
            if(l>=0){float x=event.getX(l);yaw=(lastX-x)*0.005;lastX=x;}
        }else if(action==MotionEvent.ACTION_UP||action==MotionEvent.ACTION_POINTER_UP){
            int id=event.getPointerId(i);
            if(id==moveId){moveId=-1;strafe=forward=0;}
            if(id==lookId)lookId=-1;
        }else if(action==MotionEvent.ACTION_CANCEL){
            moveId=lookId=-1;strafe=forward=0;jump=false;
        }
        submit(yaw);
        return true;
    }
    public void setJump(boolean pressed){jump=pressed;submit(0);}
    private void submit(double yaw){
        if(!closed)try{game.submit(strafe,forward,yaw,jump);}
        catch(IllegalStateException e){if(!closed)throw e;}
    }
    @Override public void onPause(){
        moveId=lookId=-1;strafe=forward=0;jump=false;submit(0);
        super.onPause();
    }
    @Override public void close(){closed=true;game.close();}
}
