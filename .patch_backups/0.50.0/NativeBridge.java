package com.cinematic.engine;

final class NativeBridge {
    static {
        System.loadLibrary("cinematic_android");
    }

    static native void init();
    static native void resize(int width, int height);
    static native void render();
    static native void orbit(float dx, float dy);
    static native void zoom(float factor);

    static native boolean pickViewport(float x, float y, boolean faceMode);

    static native void setEditMode(int mode);
    static native void editSelected(float x, float y, float z);

    static native boolean createPrimitive(int type);
    static native boolean duplicateSelected();
    static native boolean deleteSelected();
    static native boolean selectNext();
    static native boolean undo();
    static native boolean redo();
    static native String getSelectedName();

    static native boolean selectMeshElement(
        int kind, int index, boolean additive);
    static native void clearMeshSelection();
    static native boolean moveMeshSelection(float x, float y, float z);
    static native boolean extrudeSelectedFace(float distance);
    static native boolean insetSelectedFace(float amount);
    static native boolean subdivideSelectedMesh();
    static native boolean recalculateMeshNormals();
}
