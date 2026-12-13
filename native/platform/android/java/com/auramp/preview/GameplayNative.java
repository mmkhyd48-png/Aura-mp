package com.auramp.preview;

public final class GameplayNative implements AutoCloseable {
    static { System.loadLibrary("aura_gl_preview"); }
    private long handle;
    public static native float[] onFootLayout();
    public static native float[] drivingLayout();
    private static native boolean isDriving(long handle);
    public synchronized boolean driving(){return isDriving(requireHandle());}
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
    public synchronized void toggleVehicle() { enterExit(requireHandle()); }
    private static native void enterExit(long handle);
    public synchronized void setInputSettings(double deadzone, double sensitivity) {
        configureInput(requireHandle(), deadzone, sensitivity);
    }
    private static native void configureInput(long handle, double deadzone, double sensitivity);
    private static native void destroy(long handle);
    private static native void controls(long handle, double strafe, double forward,
                                        double yaw, boolean jump, boolean sprint, boolean crouch);
    private static native void draw(long handle, double elapsed, int width, int height);
}
