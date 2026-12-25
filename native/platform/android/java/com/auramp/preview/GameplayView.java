package com.auramp.preview;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Bitmap;
import android.graphics.Paint;
import android.opengl.GLSurfaceView;
import android.view.MotionEvent;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

public final class GameplayView extends GLSurfaceView implements AutoCloseable {
    public static final int STEERING_ANALOG=0, STEERING_ARROWS=1, STEERING_WHEEL=2;
    private final GameplayNative game;
    private final boolean companion;
    private int moveId=-1, lookId=-1, jumpId=-1, sprintId=-1, crouchId=-1;
    private int enterId=-1, fireId=-1, aimId=-1, actionId=-1, handbrakeId=-1, hornId=-1;
    private int leftId=-1, rightId=-1, steeringMode=STEERING_ANALOG;
    private float originX, originY, lastX,lastY,wheelLastAngle;
    private double strafe, forward, wheelTurn;
    private boolean jump,vehicleControl,networkActions;
    private volatile boolean closed;
    private final Paint hudPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private OriginalControlArt originalArt;
    private final float[] footLayout=GameplayNative.onFootLayout(), driveLayout=GameplayNative.drivingLayout();
    private float[] layout=footLayout;
    private boolean driving;
    private volatile boolean reportedDriving;

    public void loadOriginalControls(String directory){
        if(originalArt!=null)originalArt.close();
        originalArt=new OriginalControlArt(directory);invalidate();
    }
    public Bitmap originalControlIcon(String name){return originalArt==null?null:originalArt.get(name);}
    private void drawGlyph(Canvas c,float x,float y,float radius,TouchGlyphs.Glyph glyph,boolean active){
        String name=null;
        switch(glyph){
            case FIST:name="fist";break;
            case AIM:name="lockon";break;
            case LEFT:name="left";break;
            case RIGHT:name="right";break;
            case GAS:if(arrows())name="up";break;
            case BRAKE:if(arrows())name="down";break;
            default:break;
        }
        Bitmap original=name==null?null:originalControlIcon(name);
        if(original!=null)TouchGlyphs.original(c,hudPaint,x,y,radius,original,active);
        else TouchGlyphs.draw(c,hudPaint,x,y,radius,glyph,active);
    }
    public void setVehicleControlEnabled(boolean enabled){vehicleControl=enabled;invalidate();}
    public void setNetworkActionsEnabled(boolean enabled){networkActions=enabled;invalidate();}
    public void setSteeringMode(int mode){
        steeringMode=mode>=STEERING_ANALOG&&mode<=STEERING_WHEEL?mode:STEERING_ANALOG;
        clearPointers();invalidate();
    }
    private boolean arrows(){return driving&&!companion&&steeringMode==STEERING_ARROWS;}
    private boolean wheel(){return driving&&!companion&&steeringMode==STEERING_WHEEL;}
    private void clearPointers(){
        moveId=lookId=jumpId=sprintId=crouchId=enterId=fireId=aimId=actionId=handbrakeId=hornId=leftId=rightId=-1;
        strafe=forward=wheelTurn=0;jump=false;
        if(!closed)game.resetInput();
    }
    private void syncDriving(){
        if(closed||driving==reportedDriving)return;
        driving=reportedDriving;layout=driving?driveLayout:footLayout;
        clearPointers();invalidate();
    }
    private float centerX(int index){return layout[index]*getWidth();}
    private float centerY(int index){return layout[index+1]*getHeight();}
    private float radius(int index){return layout[index+2]*Math.min(getWidth(),getHeight());}
    private float stickX(){return centerX(0);}
    private float stickY(){return centerY(0);}
    private float stickRadius(){return Math.max(1,radius(0));}
    private float arrowX(boolean right){return (right?.19f:.075f)*getWidth();}
    private float arrowY(){return .80f*getHeight();}
    private float arrowRadius(){return .07f*Math.min(getWidth(),getHeight());}
    private boolean hitArrow(boolean right,float x,float y){return Math.hypot(x-arrowX(right),y-arrowY())<=arrowRadius();}
    private boolean hit(int index,float x,float y){return radius(index)>0&&Math.hypot(x-centerX(index),y-centerY(index))<=radius(index);}
    private void button(Canvas c,int index,TouchGlyphs.Glyph glyph,boolean active){
        drawGlyph(c,centerX(index),centerY(index),radius(index),glyph,active);
    }
    @Override protected void onDraw(Canvas canvas){
        super.onDraw(canvas);
        if(arrows()){
            drawGlyph(canvas,arrowX(false),arrowY(),arrowRadius(),TouchGlyphs.Glyph.LEFT,leftId>=0);
            drawGlyph(canvas,arrowX(true),arrowY(),arrowRadius(),TouchGlyphs.Glyph.RIGHT,rightId>=0);
        }else TouchGlyphs.joystick(canvas,hudPaint,stickX(),stickY(),stickRadius(),strafe,forward,moveId>=0,wheel());
        if(companion)return;
        if(driving){
            button(canvas,6,TouchGlyphs.Glyph.GAS,sprintId>=0);
            button(canvas,9,TouchGlyphs.Glyph.BRAKE,crouchId>=0);
            button(canvas,15,TouchGlyphs.Glyph.HANDBRAKE,handbrakeId>=0);
            if(networkActions)button(canvas,18,TouchGlyphs.Glyph.HORN,hornId>=0);
        }else{
            button(canvas,6,TouchGlyphs.Glyph.RUN,sprintId>=0);
            button(canvas,3,TouchGlyphs.Glyph.JUMP,jumpId>=0);
            button(canvas,9,TouchGlyphs.Glyph.CROUCH,crouchId>=0);
            if(networkActions){
                button(canvas,15,TouchGlyphs.Glyph.FIST,fireId>=0);
                button(canvas,18,TouchGlyphs.Glyph.AIM,aimId>=0);
                button(canvas,21,TouchGlyphs.Glyph.ACTION,actionId>=0);
            }
        }
        if(vehicleControl)button(canvas,12,TouchGlyphs.Glyph.DOOR,enterId>=0);
    }
    public GameplayView(Context context, GameplayNative session) {this(context,session,false);}
    public GameplayView(Context context, GameplayNative session, boolean companionMode) {
        super(context);
        game=session; companion=companionMode;
        setContentDescription(companion?"Movement joystick":"GTA-style touch movement, camera, action and driving controls");
        setWillNotDraw(false);setEGLContextClientVersion(3);setEGLConfigChooser(8,8,8,8,24,0);
        setRenderer(new Renderer() {
            private int width,height;private long last;
            public void onSurfaceCreated(GL10 gl,EGLConfig config){GameplayNative.resetContext();last=0;}
            public void onSurfaceChanged(GL10 gl,int w,int h){width=w;height=h;}
            public void onDrawFrame(GL10 gl){
                if(closed||width<=0||height<=0)return;
                long now=System.nanoTime();double elapsed=last==0?0:Math.min(0.1,(now-last)*1e-9);last=now;
                try {game.render(elapsed,width,height);boolean mode=game.driving();if(mode!=reportedDriving){reportedDriving=mode;post(()->syncDriving());}}
                catch(IllegalStateException e){closed=true;game.close();android.util.Log.e("AuraGameplay","Render failed",e);}
            }
        });
        setRenderMode(RENDERMODE_CONTINUOUSLY);
    }
    private void digitalInput(){strafe=(rightId>=0?1:0)-(leftId>=0?1:0);forward=0;}
    @Override public boolean onTouchEvent(MotionEvent event){
        if(closed)return false;
        int action=event.getActionMasked(),i=event.getActionIndex();
        double yaw=0,pitch=0;
        if(action==MotionEvent.ACTION_DOWN||action==MotionEvent.ACTION_POINTER_DOWN){
            float x=event.getX(i),y=event.getY(i);int id=event.getPointerId(i);
            if(!companion&&hit(6,x,y)){if(sprintId<0)sprintId=id;}
            else if(!companion&&hit(9,x,y)){if(crouchId<0)crouchId=id;}
            else if(!companion&&vehicleControl&&hit(12,x,y)){if(enterId<0){enterId=id;toggleVehicle();}}
            else if(!companion&&driving&&hit(15,x,y)){if(handbrakeId<0)handbrakeId=id;}
            else if(!companion&&driving&&networkActions&&hit(18,x,y)){if(hornId<0)hornId=id;}
            else if(!companion&&!driving&&hit(3,x,y)){if(jumpId<0){jumpId=id;jump=true;}}
            else if(!companion&&!driving&&networkActions&&hit(15,x,y)){if(fireId<0)fireId=id;}
            else if(!companion&&!driving&&networkActions&&hit(18,x,y)){if(aimId<0)aimId=id;}
            else if(!companion&&!driving&&networkActions&&hit(21,x,y)){if(actionId<0)actionId=id;}
            else if(arrows()&&hitArrow(false,x,y)){if(leftId<0)leftId=id;digitalInput();}
            else if(arrows()&&hitArrow(true,x,y)){if(rightId<0)rightId=id;digitalInput();}
            else if(!arrows()&&Math.hypot(x-stickX(),y-stickY())<=stickRadius()*1.35f){
                if(moveId<0){moveId=id;originX=stickX();originY=stickY();
                    if(wheel()){wheelLastAngle=(float)Math.atan2(y-originY,x-originX);wheelTurn=strafe=forward=0;}
                    else{strafe=(x-originX)/stickRadius();forward=(originY-y)/stickRadius();}
                }
            }else if(!companion&&lookId<0){lookId=id;lastX=x;lastY=y;}
        }else if(action==MotionEvent.ACTION_MOVE){
            int m=event.findPointerIndex(moveId);
            if(m>=0){
                float x=event.getX(m),y=event.getY(m),r=stickRadius();
                if(wheel()){
                    float angle=(float)Math.atan2(y-originY,x-originX);
                    wheelTurn=Math.max(-Math.PI/2,Math.min(Math.PI/2,wheelTurn+Math.IEEEremainder(angle-wheelLastAngle,2*Math.PI)));
                    wheelLastAngle=angle;strafe=wheelTurn/(Math.PI/2);forward=0;
                }else{strafe=(x-originX)/r;forward=(originY-y)/r;}
            }
            int l=event.findPointerIndex(lookId);
            if(l>=0){float x=event.getX(l),y=event.getY(l);yaw=(lastX-x)*.005;pitch=(lastY-y)*.004;lastX=x;lastY=y;}
        }else if(action==MotionEvent.ACTION_UP||action==MotionEvent.ACTION_POINTER_UP){
            int id=event.getPointerId(i);
            if(id==moveId){moveId=-1;strafe=forward=wheelTurn=0;}
            if(id==lookId)lookId=-1;
            if(id==sprintId)sprintId=-1;if(id==crouchId)crouchId=-1;
            if(id==jumpId){jumpId=-1;jump=false;}
            if(id==enterId)enterId=-1;if(id==fireId)fireId=-1;if(id==aimId)aimId=-1;
            if(id==actionId)actionId=-1;if(id==handbrakeId)handbrakeId=-1;if(id==hornId)hornId=-1;
            if(id==leftId)leftId=-1;if(id==rightId)rightId=-1;if(arrows())digitalInput();
        }else if(action==MotionEvent.ACTION_CANCEL){clearPointers();invalidate();return true;}
        submit(yaw,pitch);invalidate();return true;
    }
    public void toggleVehicle(){
        if(!closed&&!companion)try{game.toggleVehicle();}catch(IllegalStateException e){if(!closed)android.util.Log.e("AuraGameplay","Vehicle input failed",e);}
    }
    public void setJump(boolean pressed){jump=pressed;submit(0,0);}
    private void submit(double yaw,double pitch){
        if(!closed)try{game.submit(strafe,driving?0:forward,yaw,pitch,!driving&&jump,sprintId>=0,crouchId>=0,
            fireId>=0,aimId>=0,actionId>=0,handbrakeId>=0,hornId>=0);}
        catch(IllegalStateException e){if(!closed)throw e;}
    }
    @Override public void onWindowFocusChanged(boolean hasFocus){super.onWindowFocusChanged(hasFocus);if(!hasFocus&&!closed){clearPointers();invalidate();}}
    @Override public void onPause(){clearPointers();invalidate();super.onPause();}
    @Override public void close(){closed=true;if(originalArt!=null){originalArt.close();originalArt=null;}game.close();}
}
