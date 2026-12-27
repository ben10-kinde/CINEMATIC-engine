package com.cinematic.engine;

import android.app.Activity;
import android.os.Bundle;
import android.opengl.GLSurfaceView;
import android.view.MotionEvent;
import android.view.ScaleGestureDetector;

public final class MainActivity extends Activity {
    private EngineView view;
    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        view = new EngineView();
        setContentView(view);
    }
    @Override protected void onResume() { super.onResume(); if (view != null) view.onResume(); }
    @Override protected void onPause() { if (view != null) view.onPause(); super.onPause(); }

    final class EngineView extends GLSurfaceView {
        private final ScaleGestureDetector scale;
        private float lastX, lastY;
        private boolean dragging;
        EngineView() {
            super(MainActivity.this);
            setEGLContextClientVersion(3);
            setRenderer(new EngineRenderer());
            setRenderMode(GLSurfaceView.RENDERMODE_CONTINUOUSLY);
            scale = new ScaleGestureDetector(MainActivity.this,
                new ScaleGestureDetector.SimpleOnScaleGestureListener() {
                    @Override public boolean onScale(ScaleGestureDetector d) {
                        queueEvent(() -> NativeBridge.zoom(d.getScaleFactor())); return true;
                    }
                });
        }
        @Override public boolean onTouchEvent(MotionEvent e) {
            scale.onTouchEvent(e);
            if (e.getPointerCount() == 1 && !scale.isInProgress()) {
                if (e.getActionMasked() == MotionEvent.ACTION_DOWN) {
                    lastX=e.getX(); lastY=e.getY(); dragging=true; return true;
                } else if (e.getActionMasked() == MotionEvent.ACTION_MOVE && dragging) {
                    float dx=e.getX()-lastX, dy=e.getY()-lastY;
                    lastX=e.getX(); lastY=e.getY();
                    queueEvent(() -> NativeBridge.orbit(dx,dy)); return true;
                } else if (e.getActionMasked() == MotionEvent.ACTION_UP) {
                    dragging=false; return true;
                }
            }
            return true;
        }
    }
    static final class EngineRenderer implements GLSurfaceView.Renderer {
        @Override public void onSurfaceCreated(javax.microedition.khronos.opengles.GL10 gl,
                javax.microedition.khronos.egl.EGLConfig config) { NativeBridge.init(); }
        @Override public void onSurfaceChanged(javax.microedition.khronos.opengles.GL10 gl,
                int w, int h) { NativeBridge.resize(w,h); }
        @Override public void onDrawFrame(javax.microedition.khronos.opengles.GL10 gl) {
            NativeBridge.render();
        }
    }
}
