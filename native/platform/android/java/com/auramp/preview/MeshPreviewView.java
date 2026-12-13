package com.auramp.preview;

import android.content.Context;
import android.opengl.GLSurfaceView;

import java.util.Objects;

import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

/** Standalone GLES preview, with caller-supplied DFF and TXD bytes. */
public final class MeshPreviewView extends GLSurfaceView {
    private static final int MAX_ASSET_BYTES = 64 * 1024 * 1024;

    static {
        System.loadLibrary("aura_gl_preview");
    }

    public interface ErrorListener {
        void onPreviewError(String message);
    }

    public MeshPreviewView(Context context, byte[] dff, byte[] txd, ErrorListener errors) {
        this(context, modelFrame(dff, txd), errors);
    }

    public MeshPreviewView(Context context, String ide, String ipl, String img, ErrorListener errors) {
        this(context, (width, height) -> drawWorld(ide, ipl, img, width, height), errors);
    }

    private interface Frame {
        String draw(int width, int height);
    }

    private static Frame modelFrame(byte[] dff, byte[] txd) {
        final byte[] mesh = copyAsset(dff);
        final byte[] textures = copyAsset(txd);
        return (width, height) -> draw(mesh, textures, width, height);
    }

    private MeshPreviewView(Context context, Frame frame, ErrorListener errors) {
        super(context);
        Objects.requireNonNull(errors);
        setEGLContextClientVersion(3);
        setEGLConfigChooser(8, 8, 8, 8, 24, 0);
        setRenderer(new Renderer() {
            private int width;
            private int height;

            @Override
            public void onSurfaceCreated(GL10 gl, EGLConfig config) {}

            @Override
            public void onSurfaceChanged(GL10 gl, int width, int height) {
                this.width = width;
                this.height = height;
            }

            @Override
            public void onDrawFrame(GL10 gl) {
                if (width <= 0 || height <= 0) return;
                final String error = frame.draw(width, height);
                if (error != null) post(() -> errors.onPreviewError(error));
            }
        });
        setRenderMode(RENDERMODE_WHEN_DIRTY);
    }

    private static byte[] copyAsset(byte[] asset) {
        Objects.requireNonNull(asset);
        if (asset.length == 0 || asset.length > MAX_ASSET_BYTES) {
            throw new IllegalArgumentException("Preview asset size is outside the import limit");
        }
        return asset.clone();
    }

    private static native String drawWorld(String ide, String ipl, String img, int width, int height);
    private static native String draw(byte[] dff, byte[] txd, int width, int height);
}
