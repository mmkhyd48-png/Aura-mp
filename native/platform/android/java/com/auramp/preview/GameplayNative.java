package com.auramp.preview;

import java.nio.charset.StandardCharsets;

public final class GameplayNative implements AutoCloseable {
    static { System.loadLibrary("aura_gl_preview"); }
    private long handle;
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
    public synchronized boolean driving(){return isDriving(requireHandle());}
    public synchronized int localHealth(){ return localHealth(requireHandle()); }
    public synchronized int localArmour(){ return localArmour(requireHandle()); }
    public synchronized long localMoney(){ return localMoney(requireHandle()); }
    public static native void resetContext();
    public GameplayNative(String ide, String ipl, String img, String[] cols,
                          double x, double y, double z, int interior, String dff, String txd, String ifp, String vehicleDff, String vehicleTxd) {
        handle = create(ide, ipl, img, cols, x, y, z, interior, dff, txd, ifp, vehicleDff, vehicleTxd);
        if (handle == 0) throw new IllegalStateException("Gameplay creation failed");
    }
    private long requireHandle() {
        if (handle == 0) throw new IllegalStateException("Gameplay session closed");
        return handle;
    }
    public synchronized void resetInput() {
        if (handle != 0) resetControls(handle);
    }
    private static native void resetControls(long handle);
    public synchronized void submit(double strafe, double forward, double yaw, boolean jump, boolean sprint, boolean crouch) {
        controls(requireHandle(), strafe, forward, yaw, jump, sprint, crouch);
    }
    // Must be invoked on the GL thread with a current context.
    public synchronized void render(double elapsed, int width, int height) {
        draw(requireHandle(), elapsed, width, height);
    }
    @Override public synchronized void close() {
        if (handle != 0) {
            long old = handle;
            handle = 0;
            destroy(old);
        }
    }
    private static native long create(String ide, String ipl, String img, String[] cols,
                                      double x, double y, double z, int interior, String dff, String txd, String ifp, String vehicleDff, String vehicleTxd);
    private static native int localHealth(long handle);
    private static native int localArmour(long handle);
    private static native long localMoney(long handle);
    public static native boolean gameDirectoryReady(String directory);
    private static native long createDiscovered(String directory, double x, double y, double z, int interior, boolean multiplayer);
    public synchronized void toggleVehicle() { enterExit(requireHandle()); }
    private static native void enterExit(long handle);
    public synchronized void setInputSettings(double deadzone, double sensitivity) {
        configureInput(requireHandle(), deadzone, sensitivity);
    }
    public synchronized boolean connectSamp(String host, int port, String nickname, long challenge) {
        return connectSamp(requireHandle(), host, port, nickname, challenge, 2000);
    }
    public synchronized boolean startCompanion() { return startCompanion(requireHandle()); }
    public synchronized boolean applyCompanion(int sequence, int localId, double[] actors) {
        return applyCompanion(requireHandle(), sequence, localId, actors);
    }
    public synchronized double[] companionDirection() { return companionDirection(requireHandle()); }
    private static native boolean startCompanion(long handle);
    private static native boolean applyCompanion(long handle, int sequence, int localId, double[] actors);
    private static native double[] companionDirection(long handle);
    public synchronized String sampStatus() { return nativeSampStatus(requireHandle()); }
    public synchronized boolean sendSampChat(String message) {
        return nativeSendSampChat(requireHandle(), message.getBytes(StandardCharsets.UTF_8));
    }
    public synchronized String takeSampChat() {
        final byte[] message = nativeTakeSampChat(requireHandle());
        return message == null ? "" : new String(message, StandardCharsets.UTF_8);
    }
    public synchronized byte[] takeSampDialog() { return nativeTakeSampDialog(requireHandle()); }
    public synchronized byte[] takeSampTextDraw() { return nativeTakeSampTextDraw(requireHandle()); }
    public synchronized boolean selectSampTextDraw(int id, boolean player) { return selectSampTextDraw(requireHandle(), id, player); }
    public synchronized boolean sendSampDialogResponse(int id, int response, int listItem, String text) {
        return nativeSendSampDialogResponse(requireHandle(), id, response, listItem,
            text.getBytes(StandardCharsets.UTF_8));
    }
    public synchronized int radioRate() { return radioRate(requireHandle()); }
    public synchronized boolean loadAudio(String directory) { return loadAudio(requireHandle(), directory); }
    public synchronized boolean openRadioTrack(int track) { return openRadioTrack(requireHandle(), track); }
    public synchronized int radioChannels() { return radioChannels(requireHandle()); }
    public synchronized short[] readRadioFrames(int frames) { return readRadioFrames(requireHandle(), frames); }
    public synchronized short[] readMixedFrames(int frames) { return readMixedFrames(requireHandle(), frames); }
    public synchronized void disconnectSamp() { if (handle != 0) disconnectSamp(handle); }
    /** Installs verified asynchronous 0.3DL downloads on the gameplay thread. */
    public synchronized int installResourceResults(String cacheDirectory) {
        return installResourceResults(requireHandle(), cacheDirectory);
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
    private static native int installResourceResults(long handle, String cacheDirectory);
    private static native int radioRate(long handle);
    private static native boolean loadAudio(long handle, String directory);
    private static native boolean openRadioTrack(long handle, int track);
    private static native int radioChannels(long handle);
    private static native short[] readRadioFrames(long handle, int frames);
    private static native short[] readMixedFrames(long handle, int frames);
    private static native void destroy(long handle);
    private static native void controls(long handle, double strafe, double forward,
                                        double yaw, boolean jump, boolean sprint, boolean crouch);
    private static native void draw(long handle, double elapsed, int width, int height);
}
