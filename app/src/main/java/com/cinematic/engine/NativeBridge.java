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
    static native boolean setCameraProjection(int projection);
    static native boolean setCameraView(int preset);
    static native boolean frameSelected();
    static native String getCameraLens();
    static native boolean setCameraLens(float fovDegrees, float nearPlane,
        float farPlane, float orthographicHeight);

    static native boolean pickViewport(float x, float y, int selectionMode);

    static native void setEditMode(int mode);
    static native void editSelected(float x, float y, float z);

    static native boolean createPrimitive(int type);
    static native boolean importObjMesh(String name, String contents);
    static native boolean importStlMesh(String name, byte[] contents);
    static native String exportSelectedObj();
    static native byte[] exportSelectedStl();
    static native boolean createCharacter();
    static native String getFacialRigControls();
    static native boolean setFacialRigControl(String name, float value);
    static native boolean addFacialKeyframes();
    static native boolean generateProceduralMesh(String prompt);
    static native byte[] generateProceduralTexture(String prompt);
    static native String getRigHierarchy();
    static native boolean setRigBoneRotation(int boneIndex, float x, float y, float z);
    static native boolean addRigKeyframe();
    static native String getRigAnimationClips();
    static native boolean createRigAnimationClip(String name);
    static native boolean generateRigWalkCycle();
    static native boolean selectRigAnimationClip(int index);
    static native boolean solveRigTwoBoneIK(int rootBone, int jointBone, int endBone,
        float targetX, float targetY, float targetZ, boolean bendPositive);
    static native boolean createEnvironment();
    static native boolean createGeneratedScene(String description, int count, float spacing);
    static native boolean createEnvironmentConfigured(int resolution, float spacing,
        float amplitude, float frequency, int seed);
    static native String getSceneHierarchy();
    static native boolean selectSceneEntity(long entityId);
    static native boolean selectSceneEntities(long[] entityIds);
    static native boolean clearSceneSelection();
    static native boolean renameSceneEntity(long entityId, String name);
    static native boolean applyGroupTransform(int pivotMode,
        float tx, float ty, float tz, float rx, float ry, float rz,
        float sx, float sy, float sz);
    static native long groupSelectedSceneEntities();
    static native boolean ungroupSceneEntity(long groupId);
    static native long duplicateSceneEntity(long entityId);
    static native boolean deleteSceneEntity(long entityId);
    static native boolean reparentSceneEntity(long entityId, long parentId);
    static native String getAssetList();
    static native boolean saveProject(String directory);
    static native boolean loadProject(String directory);
    static native boolean toggleVfx();
    static native void burstVfx();
    static native String getVfxConfig();
    static native String getVolumetricWeather();
    static native boolean setVolumetricWeather(float density, float windX, float windZ, int steps);
    static native boolean setVfxConfig(float emissionRate, float lifetime,
        float particleSize, float gravityY, int maximumParticles,
        float velocityX, float velocityY, float velocityZ);
    static native int getVfxCount();
    static native boolean addRigidBodyForSelected();
    static native boolean setPhysicsSimulationEnabled(boolean enabled);
    static native String getPhysicsStatus();
    static native void setLightingIntensity(float intensity);
    static native float getMcpLightingIntensity();
    static native boolean setMcpLightingIntensity(float intensity);
    static native boolean setMcpVolumetricWeather(float density, float windX, float windZ, int steps);
    static native boolean setMcpVfxConfig(float emissionRate, float lifetime,
        float particleSize, float gravityY, int maximumParticles,
        float velocityX, float velocityY, float velocityZ);
    static native boolean duplicateSelected();
    static native boolean deleteSelected();
    static native boolean selectNext();
    static native boolean undo();
    static native boolean redo();
    static native String getSelectedName();
    static native String getConsoleLog();
    static native String runScriptCommand(String source);
    static native void clearConsoleLog();
    static native String getMcpSceneSnapshot();
    static native void setMcpMutationPermission(boolean enabled);
    static native String proposeMcpRename(long entityId, String name);
    static native String proposeMcpTransform(long entityId,
        float px, float py, float pz, float rx, float ry, float rz,
        float sx, float sy, float sz);
    static native String proposeMcpDelete(long entityId);
    static native String applyMcpOperation(long proposalId,
        boolean confirmed, boolean destructiveConfirmed);
    static native String previewAiPrompt(String prompt);
    static native String applyAiPrompt(String prompt);

    static native boolean selectMeshElement(
        int kind, int index, boolean additive);
    static native void clearMeshSelection();
    static native boolean moveMeshSelection(float x, float y, float z);
    static native boolean extrudeSelectedFace(float distance);
    static native boolean insetSelectedFace(float amount);
    static native boolean subdivideSelectedMesh();
    static native boolean recalculateMeshNormals();

    static native boolean addTransformKeyframe();
    static native boolean seekTimeline(float frame);
    static native void playTimeline();
    static native void pauseTimeline();
    static native float advanceTimeline(float deltaSeconds);
    static native float getTimelineFrame();
    static native String getSelectedProperties();
    static native String getSelectedTransform();
    static native String getSelectedMaterial();
    static native boolean setSelectedMaterial(float r, float g, float b, float roughness, float metallic);
    static native boolean setSelectedTransform(float px, float py, float pz,
        float rx, float ry, float rz, float sx, float sy, float sz);
    static native long nodeGraphCreateNode(int kind, float x, float y);
    static native boolean nodeGraphMoveNode(long id, float x, float y);
    static native boolean nodeGraphSelectNode(long id);
    static native boolean nodeGraphConnect(long source, long destination, int inputIndex);
    static native boolean nodeGraphDeleteSelected();
    static native void nodeGraphClearSelection();
    static native String nodeGraphGetSnapshot();
    static native String nodeGraphSaveState();
    static native boolean nodeGraphLoadState(String state);
}
