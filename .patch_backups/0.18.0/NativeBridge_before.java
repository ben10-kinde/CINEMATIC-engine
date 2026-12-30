package com.cinematic.engine;
final class NativeBridge {
    static { System.loadLibrary("cinematic_android"); }
    static native void init();
    static native void resize(int width, int height);
    static native void render();
    static native void orbit(float dx, float dy);
    static native void zoom(float factor);
}
