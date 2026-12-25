package com.auramp.preview;

import java.nio.charset.StandardCharsets;

public final class GameplayNative implements AutoCloseable {
    static { System.loadLibrary("aura_gl_preview"); }
    private long handle;
    private long pendingDestroy;
    private int activeCalls;
    // The native mutex protects mutable session state. The Java monitor is
    // held only to retain/release a handle, never while rendering or calling JNI.
    private interface NativeCall<T> { T invoke(long h); }
    private interface NativeAction { void invoke(long h); }
    private synchronized long retain(boolean required) {
        if (handle == 0) {
            if (required) throw new IllegalStateException("Gameplay session closed");
            return 0;
        }
        activeCalls++;
        return handle;
    }
    private void release() {
        long dispose=0;
        synchronized(this) {
            if (--activeCalls == 0 && pendingDestroy != 0) {
                dispose=pendingDestroy;pendingDestroy=0;
            }
        }
        if(dispose!=0)destroy(dispose);
    }
    private <T> T call(NativeCall<T> op) {
        final long h=retain(true);
        try{return op.invoke(h);}finally{release();}
    }
    private void run(NativeAction op) {
        final long h=retain(true);
        try{op.invoke(h);}finally{release();}
    }
    private void ifOpen(NativeAction op) {
        final long h=retain(false);
        if(h==0)return;
        try{op.invoke(h);}finally{release();}
    }
    private GameplayNative(long handle) {
        this.handle = handle;
        if (handle == 0) throw new IllegalStateException("Gameplay creation failed");
    }
    public static GameplayNative fromGameDirectory(String directory, double x, double y, double z, int interior) {
        return fromGameDirectory(directory, x, y, z, interior, false);
    }
    public static GameplayNative fromGameDirectory(String directory, double x, double y, double z, int interior, boolean multiplayer) {
        return new GameplayNative(createDiscovered(directory, x, y, z, interior, multiplayer));
    }
    public static native float[] onFootLayout();
    public static native float[] drivingLayout();
    private static native boolean isDriving(long handle);
    public boolean driving(){return call(h -> isDriving(h));}
    public boolean starterVehicleAvailable(){return call(GameplayNative::starterVehicleAvailable);}
    private static native boolean starterVehicleAvailable(long handle);
    public double[] minimapSnapshot(){return call(GameplayNative::minimapSnapshot);}
    private static native double[] minimapSnapshot(long handle);
    public int localHealth(){ return call(h -> localHealth(h)); }
    public int localArmour(){ return call(h -> localArmour(h)); }
    public long localMoney(){ return call(h -> localMoney(h)); }
    public static native void resetContext();
    public GameplayNative(String ide, String ipl, String img, String[] cols,
                          double x, double y, double z, int interior, String dff, String txd, String ifp, String vehicleDff, String vehicleTxd) {
        handle = create(ide, ipl, img, cols, x, y, z, interior, dff, txd, ifp, vehicleDff, vehicleTxd);
        if (handle == 0) throw new IllegalStateException("Gameplay creation failed");
    }
    public void resetInput() { ifOpen(GameplayNative::resetControls); }
    private static native void resetControls(long handle);
    public void submit(double strafe, double forward, double yaw, boolean jump, boolean sprint, boolean crouch) {
        submit(strafe, forward, yaw, 0, jump, sprint, crouch, false, false, false, false, false);
    }
    public void submit(double strafe,double forward,double yaw,double pitch,
                       boolean jump,boolean sprint,boolean crouch,boolean fire,
                       boolean aim,boolean action,boolean handbrake,boolean horn) {
        run(h -> controls(h,strafe,forward,yaw,pitch,jump,sprint,crouch,fire,aim,action,handbrake,horn));
    }
    // Must be invoked on the GL thread with a current context.
    public void render(double elapsed, int width, int height) {
        run(h -> draw(h, elapsed, width, height));
    }
    @Override public void close() {
        long dispose=0;
        synchronized(this) {
            if(handle==0)return;
            if(activeCalls==0)dispose=handle;
            else pendingDestroy=handle;
            handle=0;
        }
        if(dispose!=0)destroy(dispose);
    }
    private static native long create(String ide, String ipl, String img, String[] cols,
                                      double x, double y, double z, int interior, String dff, String txd, String ifp, String vehicleDff, String vehicleTxd);
    private static native int localHealth(long handle);
    private static native int localArmour(long handle);
    private static native long localMoney(long handle);
    public static native boolean gameDirectoryReady(String directory);
    public static native String gameDirectoryValidationError(String directory);
    private static native long createDiscovered(String directory, double x, double y, double z, int interior, boolean multiplayer);
    public void toggleVehicle() { run(GameplayNative::enterExit); }
    private static native void enterExit(long handle);
    public void setGraphicsQuality(int quality) { run(h -> requestGraphics(h, quality)); }
    private static native void requestGraphics(long handle, int quality);
    public void setInputSettings(double deadzone, double sensitivity) {
        run(h -> configureInput(h, deadzone, sensitivity));
    }
    public boolean connectSamp(String host, int port, String nickname, long challenge) {
        return call(h -> connectSamp(h, host, port, nickname, challenge, 2000));
    }
    public boolean startCompanion() { return call(h -> startCompanion(h)); }
    public boolean applyCompanion(int sequence, int localId, double[] actors) {
        return call(h -> applyCompanion(h, sequence, localId, actors));
    }
    public double[] companionDirection() { return call(h -> companionDirection(h)); }
    /** Atomic snapshot+input transaction, null while simulation is busy. */
    public double[] exchangeCompanion(int sequence,int localId,double[] actors) {
        return call(h -> nativeExchangeCompanion(h,sequence,localId,actors));
    }
    private static native double[] nativeExchangeCompanion(long handle,int sequence,int localId,double[] actors);
    private static native boolean startCompanion(long handle);
    private static native boolean applyCompanion(long handle, int sequence, int localId, double[] actors);
    private static native double[] companionDirection(long handle);
    public String sampStatus() { return call(h -> nativeSampStatus(h)); }
    public boolean sendSampChat(String message) {
        return call(h -> nativeSendSampChat(h, message.getBytes(StandardCharsets.UTF_8)));
    }
    public String takeSampChat() {
        final byte[] message = call(GameplayNative::nativeTakeSampChat);
        return message == null ? "" : new String(message, StandardCharsets.UTF_8);
    }
    public byte[] takeSampDialog() { return call(h -> nativeTakeSampDialog(h)); }
    public byte[] takeSampTextDraw() { return call(h -> nativeTakeSampTextDraw(h)); }
    public boolean selectSampTextDraw(int id, boolean player) { return call(h -> selectSampTextDraw(h, id, player)); }
    public boolean sendSampDialogResponse(int id, int response, int listItem, String text) {
        return call(h -> nativeSendSampDialogResponse(h, id, response, listItem,
            text.getBytes(StandardCharsets.UTF_8)));
    }
    public int radioRate() { return call(h -> radioRate(h)); }
    public boolean loadAudio(String directory) { return call(h -> loadAudio(h, directory)); }
    public boolean openRadioTrack(int track) { return call(h -> openRadioTrack(h, track)); }
    public int radioChannels() { return call(h -> radioChannels(h)); }
    public short[] readRadioFrames(int frames) { return call(h -> readRadioFrames(h, frames)); }
    public short[] readMixedFrames(int frames) { return call(h -> readMixedFrames(h, frames)); }
    public void disconnectSamp() { ifOpen(GameplayNative::disconnectSamp); }
    /** Requests asynchronous 0.3DL installation on the simulation owner. */
    public void requestResourceInstall(String cacheDirectory) {
        run(h -> requestResourceInstall(h, cacheDirectory));
    }
    private static native void configureInput(long handle, double deadzone, double sensitivity);
    private static native boolean connectSamp(long handle, String host, int port, String nickname, long challenge, int timeoutMs);
    private static native String nativeSampStatus(long handle);
    private static native boolean nativeSendSampChat(long handle, byte[] message);
    private static native byte[] nativeTakeSampChat(long handle);
    private static native byte[] nativeTakeSampDialog(long handle);
    private static native byte[] nativeTakeSampTextDraw(long handle);
    private static native boolean selectSampTextDraw(long handle, int id, boolean player);
    private static native boolean nativeSendSampDialogResponse(long handle, int id, int response, int listItem, byte[] text);
    private static native void disconnectSamp(long handle);
    private static native void requestResourceInstall(long handle, String cacheDirectory);
    private static native int radioRate(long handle);
    private static native boolean loadAudio(long handle, String directory);
    private static native boolean openRadioTrack(long handle, int track);
    private static native int radioChannels(long handle);
    private static native short[] readRadioFrames(long handle, int frames);
    private static native short[] readMixedFrames(long handle, int frames);
    private static native void destroy(long handle);
    private static native void controls(long handle,double strafe,double forward,double yaw,double pitch,boolean jump,boolean sprint,boolean crouch,boolean fire,boolean aim,boolean action,boolean handbrake,boolean horn);
    private static native void draw(long handle, double elapsed, int width, int height);
}
