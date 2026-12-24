package com.auramp.preview;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.opengl.GLSurfaceView;
import android.view.MotionEvent;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

public final class GameplayView extends GLSurfaceView implements AutoCloseable {
    private final GameplayNative game;
    private final boolean companion;
    private int moveId=-1, lookId=-1;
    private float originX, originY, lastX;
    private double strafe, forward;
    private boolean jump;
    private volatile boolean closed;
    private final Paint hudPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private float dp(float n){return n*getResources().getDisplayMetrics().density;}
    private final float[] footLayout=GameplayNative.onFootLayout(), driveLayout=GameplayNative.drivingLayout();
    private float[] layout=footLayout;
    private boolean driving;
    private volatile boolean reportedDriving;
    private void syncDriving(){
        if(closed||driving==reportedDriving)return;
        driving=reportedDriving;layout=driving?driveLayout:footLayout;
        moveId=lookId=jumpId=sprintId=crouchId=-1;strafe=forward=0;jump=false;
        game.resetInput();invalidate();
    }
    private float stickX(){return layout[0]*getWidth();}
    private float stickY(){return layout[1]*getHeight();}
    private float stickRadius(){return Math.max(1,layout[2]*Math.min(getWidth(),getHeight()));}
    private float jumpX(){return layout[3]*getWidth();}
    private float jumpY(){return layout[4]*getHeight();}
    private float jumpRadius(){return layout[5]*Math.min(getWidth(),getHeight());}
    private int jumpId=-1, sprintId=-1, crouchId=-1;
    private boolean hit(int n,float x,float y){return Math.hypot(x-layout[n]*getWidth(),y-layout[n+1]*getHeight())<=layout[n+2]*Math.min(getWidth(),getHeight());}
    private void action(Canvas c,int n,String label,boolean active){float x=layout[n]*getWidth(),y=layout[n+1]*getHeight(),r=layout[n+2]*Math.min(getWidth(),getHeight());hudPaint.setColor(active?0xaa777777:0x99151e30);c.drawCircle(x,y,r,hudPaint);hudPaint.setColor(0xffffffff);hudPaint.setTextAlign(Paint.Align.CENTER);hudPaint.setTextSize(r*.65f);c.drawText(label,x,y+r*.23f,hudPaint);}
    @Override protected void onDraw(Canvas canvas){
        super.onDraw(canvas);
        if(!companion){action(canvas,6,driving?"Gas":"Run",sprintId>=0);action(canvas,9,driving?"Brake":"Duck",crouchId>=0);
        if(!driving){
        hudPaint.setColor(0x99151e30);canvas.drawCircle(jumpX(),jumpY(),jumpRadius(),hudPaint);
        hudPaint.setColor(0xffffffff);hudPaint.setTextAlign(Paint.Align.CENTER);hudPaint.setTextSize(jumpRadius()*.65f);canvas.drawText("↑",jumpX(),jumpY()+jumpRadius()*.23f,hudPaint);}}

        float x=stickX(),y=stickY();
        hudPaint.setColor(0x66333333);canvas.drawCircle(x,y,stickRadius(),hudPaint);
        hudPaint.setColor(0x99ffffff);
        double norm=Math.max(1,Math.hypot(strafe,forward));
        canvas.drawCircle(x+(float)(strafe/norm)*stickRadius()*.62f,y-(float)(forward/norm)*stickRadius()*.62f,stickRadius()*.37f,hudPaint);
    }
    public GameplayView(Context context, GameplayNative session) {
        this(context, session, false);
    }
    public GameplayView(Context context, GameplayNative session, boolean companionMode) {
        super(context);
        game=session;
        companion=companionMode;
        setWillNotDraw(false);
        setEGLContextClientVersion(3);
        setEGLConfigChooser(8,8,8,8,24,0);
        setRenderer(new Renderer() {
            private int width,height;
            private long last;
            public void onSurfaceCreated(GL10 gl,EGLConfig config){GameplayNative.resetContext();last=0;}
            public void onSurfaceChanged(GL10 gl,int w,int h){width=w;height=h;}
            public void onDrawFrame(GL10 gl){
                if(closed||width<=0||height<=0)return;
                long now=System.nanoTime();
                double elapsed=last==0?0:Math.min(0.1,(now-last)*1e-9);
                last=now;
                try {game.render(elapsed,width,height);boolean mode=game.driving();if(mode!=reportedDriving){reportedDriving=mode;post(()->syncDriving());}}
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
            if(!companion&&hit(6,x,y)&&sprintId<0){sprintId=event.getPointerId(i);}
            else if(!companion&&hit(9,x,y)&&crouchId<0){crouchId=event.getPointerId(i);}
            else if(!companion&&!driving&&Math.hypot(x-jumpX(),y-jumpY())<=jumpRadius() && jumpId<0){
                jumpId=event.getPointerId(i);jump=true;
            }else if(Math.hypot(x-stickX(),y-stickY())<=stickRadius()*1.35f && moveId<0){
                moveId=event.getPointerId(i);originX=stickX();originY=stickY();
                strafe=(x-originX)/stickRadius();forward=(originY-y)/stickRadius();
            }else if(!companion&&lookId<0){
                lookId=event.getPointerId(i);lastX=x;
            }
        }else if(action==MotionEvent.ACTION_MOVE){
            int m=event.findPointerIndex(moveId);
            if(m>=0){
                float radius=stickRadius();
                strafe=(event.getX(m)-originX)/radius;
                forward=(originY-event.getY(m))/radius;
            }
            int l=event.findPointerIndex(lookId);
            if(l>=0){float x=event.getX(l);yaw=(lastX-x)*0.005;lastX=x;}
        }else if(action==MotionEvent.ACTION_UP||action==MotionEvent.ACTION_POINTER_UP){
            int id=event.getPointerId(i);
            if(id==moveId){moveId=-1;strafe=forward=0;}
            if(id==lookId)lookId=-1;
            if(id==sprintId)sprintId=-1;
            if(id==crouchId)crouchId=-1;
            if(id==jumpId){jumpId=-1;jump=false;}
        }else if(action==MotionEvent.ACTION_CANCEL){
            moveId=lookId=jumpId=sprintId=crouchId=-1;strafe=forward=0;jump=false;
            game.resetInput();
            invalidate();
            return true;
        }
        submit(yaw);
        invalidate();
        return true;
    }
    public void toggleVehicle() {
        if (!closed && !companion) try { game.toggleVehicle(); }
        catch (IllegalStateException error) {
            if (!closed) android.util.Log.e("AuraGameplay", "Vehicle input failed", error);
        }
    }
    public void setJump(boolean pressed){jump=pressed;submit(0);}
    private void submit(double yaw){
        if(!closed)try{game.submit(strafe,driving?0:forward,yaw,!driving&&jump,sprintId>=0,crouchId>=0);}
        catch(IllegalStateException e){if(!closed)throw e;}
    }
    @Override public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (companion && !hasFocus && !closed) {
            moveId=lookId=jumpId=sprintId=crouchId=-1;
            strafe=forward=0; jump=false; game.resetInput(); invalidate();
        }
    }
    @Override public void onPause(){
        moveId=lookId=jumpId=sprintId=crouchId=-1;strafe=forward=0;jump=false;game.resetInput();invalidate();
        super.onPause();
    }
    @Override public void close(){closed=true;game.close();}
}
