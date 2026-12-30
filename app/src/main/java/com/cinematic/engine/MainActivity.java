package com.cinematic.engine;

import android.app.Activity;
import android.content.Intent;
import android.net.Uri;
import android.app.AlertDialog;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.graphics.Color;
import android.graphics.Typeface;
import android.opengl.GLSurfaceView;
import android.view.MotionEvent;
import android.view.ScaleGestureDetector;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.PopupMenu;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.TextView;
import android.widget.Toast;

import java.io.File;
import java.io.FileInputStream;
import java.io.InputStream;
import java.io.ByteArrayOutputStream;
import java.io.OutputStreamWriter;
import java.io.IOException;
import java.io.OutputStream;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;
import java.util.HashSet;
import java.util.Set;
import java.util.Map;
import java.util.HashMap;
import java.security.SecureRandom;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import org.json.JSONObject;
import org.json.JSONArray;
import org.json.JSONException;
import java.util.zip.ZipOutputStream;

public final class MainActivity extends Activity {
    private static final int BG = 0xFF101722;
    private static final int PANEL = 0xFF192433;
    private static final int PANEL_ALT = 0xFF202E40;
    private static final int BLUE = 0xFF2678D8;
    private static final int TEXT = 0xFFE7EEF8;
    private static final int MUTED = 0xFF9AAABD;
    private static final int REQUEST_EXPORT_PROJECT = 4101;
    private static final int REQUEST_IMPORT_OBJ = 4102;
    private static final int REQUEST_EXPORT_OBJ = 4103;
    private static final int REQUEST_IMPORT_PROJECT = 4104;
    private static final int REQUEST_EXPORT_STL = 4105;
    private static final int REQUEST_EXPORT_TEXTURE = 4106;
    private static final long MAX_PROJECT_ZIP_BYTES = 128L * 1024L * 1024L;
    private static final long MAX_PROJECT_EXPANDED_BYTES = 256L * 1024L * 1024L;
    private static final int MAX_OBJ_BYTES = 32 * 1024 * 1024;
    private static final int MAX_STL_BYTES = 64 * 1024 * 1024;

    private EngineView view;
    private TextView status;
    private TextView inspector;
    private TextView frameLabel;
    private TextView projectionLabel;
    private int projectionMode = 0;
    private LinearLayout hierarchyContent;
    private Button multiSelectButton;
    private boolean multiSelectEnabled;
    private final java.util.LinkedHashSet<Long> multiSelectedEntities =
        new java.util.LinkedHashSet<>();
    private int mode = 3;
    private int meshSelectionMode = -1;
    private boolean timelinePlaying = false;
    private SeekBar timelineScrubber;
    private Button vfxToggleButton;
    private Button physicsToggleButton;
    private TextView physicsStatusLabel;
    private boolean physicsRunning = false;
    private String pendingObjExport = null;
    private byte[] pendingStlExport = null;
    private byte[] pendingTextureExport = null;
    private final Handler uiHandler = new Handler(Looper.getMainLooper());
    private volatile McpBridgeServer mcpBridgeServer;
    private final Map<Long, McpPendingProposal> mcpPending = new HashMap<>();
    private final Object mcpApprovalLock = new Object();

    private static final class McpPendingProposal {
        final String summary; final boolean destructive; final JSONObject operation; final boolean nativeProposal;
        final long createdAt = System.currentTimeMillis();
        McpPendingProposal(String summary, boolean destructive, JSONObject operation, boolean nativeProposal) {
            this.summary = summary; this.destructive = destructive;
            this.operation = operation; this.nativeProposal = nativeProposal;
        }
    }

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().getDecorView().setSystemUiVisibility(
            View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
        );

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(BG);

        root.addView(buildHeader(), new LinearLayout.LayoutParams(-1, dp(34)));
        root.addView(buildToolbar(), new LinearLayout.LayoutParams(-1, dp(40)));

        LinearLayout workspace = new LinearLayout(this);
        workspace.setOrientation(LinearLayout.HORIZONTAL);
        workspace.setPadding(dp(3), dp(2), dp(3), dp(2));
        root.addView(workspace, new LinearLayout.LayoutParams(-1, 0, 1));

        workspace.addView(wrapPanel(buildHierarchy()), new LinearLayout.LayoutParams(dp(142), -1));

        FrameLayout viewport = new FrameLayout(this);
        viewport.setBackgroundColor(0xFF080D14);
        view = new EngineView();
        viewport.addView(view, new FrameLayout.LayoutParams(-1, -1));
        projectionLabel = label("PERSPECTIVE  ▾", 11, TEXT);
        projectionLabel.setPadding(dp(9), dp(5), dp(9), dp(5));
        projectionLabel.setBackgroundColor(0xCC182638);
        projectionLabel.setOnClickListener(v -> showCameraProjectionMenu(v));
        FrameLayout.LayoutParams perspectiveParams = new FrameLayout.LayoutParams(
            -2, -2, Gravity.TOP | Gravity.LEFT);
        perspectiveParams.setMargins(dp(7), dp(7), 0, 0);
        viewport.addView(projectionLabel, perspectiveParams);
        FrameLayout.LayoutParams axisParams = new FrameLayout.LayoutParams(
            -2, dp(34), Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL);
        axisParams.setMargins(dp(4), 0, dp(4), dp(6));
        viewport.addView(buildAxisControls(), axisParams);
        workspace.addView(viewport, new LinearLayout.LayoutParams(0, -1, 1));

        workspace.addView(wrapPanel(buildInspector()), new LinearLayout.LayoutParams(dp(190), -1));

        root.addView(buildTimeline(), new LinearLayout.LayoutParams(-1, dp(112)));
        root.addView(buildBottomNavigation(), new LinearLayout.LayoutParams(-1, dp(34)));
        setContentView(root);
        view.postDelayed(this::refreshProperties, 700);
    }

    private View buildHeader() {
        LinearLayout bar = new LinearLayout(this);
        bar.setGravity(Gravity.CENTER_VERTICAL);
        bar.setPadding(dp(10), 0, dp(10), 0);
        bar.setBackgroundColor(0xFF0B111A);
        TextView logo = label("◉  CINEMATIC Engine", 15, TEXT);
        logo.setTypeface(Typeface.DEFAULT_BOLD);
        bar.addView(logo, new LinearLayout.LayoutParams(0, -1, 1));
        LinearLayout menus = new LinearLayout(this);
        menus.setGravity(Gravity.CENTER_VERTICAL);
        String[] menuNames = {"FILE", "EDIT", "CREATE", "VIEW", "HELP"};
        for (String menuName : menuNames) {
            TextView item = label(menuName, 10, MUTED);
            item.setPadding(dp(5), 0, dp(5), 0);
            item.setOnClickListener(v -> showEditorMenu(v, menuName));
            menus.addView(item, new LinearLayout.LayoutParams(-2, -1));
        }
        bar.addView(menus);
        status = label("READY", 10, 0xFF4DDB87);
        bar.addView(status);
        TextView version = label("   ● v2.0.0", 11, 0xFF4DDB87);
        bar.addView(version);
        return bar;
    }

    private void showEditorMenu(View anchor, String menuName) {
        PopupMenu popup = new PopupMenu(this, anchor);
        String[] items;
        switch (menuName) {
            case "FILE":
                items = new String[]{"Save Project", "Load Project",
                    "Export Project ZIP", "Import Project ZIP", "Import OBJ / STL", "Export Selected OBJ", "Export Selected STL",
                    "Project Settings"};
                break;
            case "EDIT":
                items = new String[]{"Undo", "Redo", "Duplicate", "Delete"};
                break;
            case "CREATE":
                items = new String[]{"Cube", "Sphere", "Plane",
                    "Rigged Character", "Procedural Terrain", "Scene Generator", "Procedural Mesh", "Generate Texture"};
                break;
            case "VIEW":
                items = new String[]{"Console", "Asset Browser", "Rig Editor", "Facial Rig", "Animation Clips", "Script Console", "MCP Bridge"};
                break;
            default:
                items = new String[]{"About CINEMATIC"};
                break;
        }
        for (String item : items) popup.getMenu().add(item);
        popup.setOnMenuItemClickListener(item -> {
            String action = item.getTitle().toString();
            if (menuName.equals("FILE")) {
                switch (action) {
                    case "Save Project": saveProject(); break;
                    case "Load Project": loadProject(); break;
                    case "Export Project ZIP": startProjectExport(); break;
                    case "Import Project ZIP": startProjectImport(); break;
                    case "Import OBJ / STL": startObjImport(); break;
                    case "Export Selected OBJ": startObjExport(); break;
                    case "Export Selected STL": startStlExport(); break;
                    case "Project Settings": showProjectSettings(); break;
                }
            } else if (menuName.equals("EDIT")) {
                switch (action) {
                    case "Undo": runNative(() -> NativeBridge.undo()); break;
                    case "Redo": runNative(() -> NativeBridge.redo()); break;
                    case "Duplicate": runNative(() -> NativeBridge.duplicateSelected()); break;
                    case "Delete": runNative(() -> NativeBridge.deleteSelected()); break;
                }
            } else if (menuName.equals("CREATE")) {
                switch (action) {
                    case "Cube": createPrimitive(0); break;
                    case "Sphere": createPrimitive(1); break;
                    case "Plane": createPrimitive(2); break;
                    case "Rigged Character": runNative(() -> NativeBridge.createCharacter()); break;
                    case "Procedural Terrain": showEnvironmentSettings(); break;
                    case "Scene Generator": showSceneGeneratorDialog(); break;
                    case "Procedural Mesh": showProceduralMeshDialog(); break;
                    case "Generate Texture": showProceduralTextureDialog(); break;
                }
            } else if (menuName.equals("VIEW")) {
                if (action.equals("Console")) showConsole();
                else if (action.equals("Asset Browser")) showAssetBrowser();
                else if (action.equals("Rig Editor")) showRigEditor();
                else if (action.equals("Facial Rig")) showFacialRigEditor();
                else if (action.equals("Animation Clips")) showRigAnimationClips();
                else if (action.equals("Script Console")) showScriptConsole();
                else if (action.equals("MCP Bridge")) showMcpBridgeDialog();
            } else {
                new AlertDialog.Builder(this)
                    .setTitle("CINEMATIC ENGINE")
                    .setMessage("Mobile-first 3D scene and animation editor.\n\n"
                        + "Native C++ engine • OpenGL ES 3 • ARMv7 Android")
                    .setPositiveButton("CLOSE", null)
                    .show();
            }
            return true;
        });
        popup.show();
    }

    private void showCameraProjectionMenu(View anchor) {
        PopupMenu popup = new PopupMenu(this, anchor);
        popup.getMenu().add("Perspective");
        popup.getMenu().add("Orthographic");
        popup.getMenu().add("View: Front");
        popup.getMenu().add("View: Back");
        popup.getMenu().add("View: Left");
        popup.getMenu().add("View: Right");
        popup.getMenu().add("View: Top");
        popup.getMenu().add("View: Bottom");
        popup.getMenu().add("Frame Selected");
        popup.getMenu().add("Camera Settings");
        popup.setOnMenuItemClickListener(item -> {
            final String title = item.getTitle().toString();
            if (title.equals("Frame Selected")) {
                if (view != null) view.queueEvent(() -> {
                    final boolean framed = NativeBridge.frameSelected();
                    if (!framed) runOnUiThread(() -> Toast.makeText(this,
                        "Select an object before framing the camera",
                        Toast.LENGTH_SHORT).show());
                });
                return true;
            }
            if (title.equals("Camera Settings")) {
                showCameraLensSettings();
                return true;
            }
            if (title.startsWith("View: ")) {
                final String presetName = title.substring(6);
                final int preset = presetName.equals("Front") ? 0 :
                    presetName.equals("Back") ? 1 : presetName.equals("Left") ? 2 :
                    presetName.equals("Right") ? 3 : presetName.equals("Top") ? 4 : 5;
                if (view != null) {
                    view.queueEvent(() -> {
                        final boolean applied = NativeBridge.setCameraView(preset);
                        if (!applied)
                            runOnUiThread(() -> Toast.makeText(this,
                                "Camera view change failed", Toast.LENGTH_SHORT).show());
                    });
                }
                return true;
            }
            final int requested = title.equals("Orthographic") ? 1 : 0;
            if (view == null) return true;
            view.queueEvent(() -> {
                final boolean applied = NativeBridge.setCameraProjection(requested);
                runOnUiThread(() -> {
                    if (!applied) {
                        Toast.makeText(this, "Camera projection change failed",
                            Toast.LENGTH_SHORT).show();
                        return;
                    }
                    projectionMode = requested;
                    if (projectionLabel != null)
                        projectionLabel.setText(requested == 1 ?
                            "ORTHOGRAPHIC  ▾" : "PERSPECTIVE  ▾");
                });
            });
            return true;
        });
        popup.show();
    }

    private void showCameraLensSettings() {
        if (view == null) return;
        view.queueEvent(() -> {
            final String encoded = NativeBridge.getCameraLens();
            runOnUiThread(() -> {
                String[] defaults = {"60", "0.1", "1000", "10"};
                String[] values = encoded == null ? new String[0] : encoded.split("\\|", -1);
                if (values.length != 4) values = defaults;
                LinearLayout content = new LinearLayout(this);
                content.setOrientation(LinearLayout.VERTICAL);
                content.setPadding(dp(14), dp(8), dp(14), dp(4));
                String[] labels = {"VERTICAL FIELD OF VIEW (5–170°)",
                    "NEAR CLIP (0.01–10)", "FAR CLIP (GREATER THAN NEAR)",
                    "ORTHOGRAPHIC HEIGHT (0.1–1000)"};
                EditText[] fields = new EditText[values.length];
                for (int i = 0; i < fields.length; i++) {
                    content.addView(label(labels[i], 10, MUTED));
                    EditText input = new EditText(this);
                    input.setSingleLine(true);
                    input.setTextColor(TEXT);
                    input.setText(values[i]);
                    input.setInputType(android.text.InputType.TYPE_CLASS_NUMBER |
                        android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL);
                    fields[i] = input;
                    content.addView(input, new LinearLayout.LayoutParams(-1, dp(40)));
                }
                new AlertDialog.Builder(this)
                    .setTitle("CAMERA LENS SETTINGS")
                    .setMessage("Lens values apply to both projection modes; field of view is used in perspective mode.")
                    .setView(content)
                    .setNegativeButton("CANCEL", null)
                    .setPositiveButton("APPLY", (dialog, which) -> {
                        try {
                            final float fov = Float.parseFloat(fields[0].getText().toString().trim());
                            final float near = Float.parseFloat(fields[1].getText().toString().trim());
                            final float far = Float.parseFloat(fields[2].getText().toString().trim());
                            final float orthoHeight = Float.parseFloat(fields[3].getText().toString().trim());
                            if (!Float.isFinite(fov) || !Float.isFinite(near) ||
                                !Float.isFinite(far) || !Float.isFinite(orthoHeight) ||
                                fov < 5.0f || fov > 170.0f || near < 0.01f || near > 10.0f ||
                                far <= near || far > 100000.0f ||
                                orthoHeight < 0.1f || orthoHeight > 1000.0f) {
                                Toast.makeText(this, "Camera lens values are outside supported limits",
                                    Toast.LENGTH_LONG).show();
                                return;
                            }
                            if (view == null) return;
                            view.queueEvent(() -> {
                                final boolean applied = NativeBridge.setCameraLens(
                                    fov, near, far, orthoHeight);
                                runOnUiThread(() -> Toast.makeText(this,
                                    applied ? "Camera lens settings applied" :
                                        "Camera lens update failed",
                                    Toast.LENGTH_LONG).show());
                            });
                        } catch (NumberFormatException error) {
                            Toast.makeText(this, "Enter valid camera lens values",
                                Toast.LENGTH_SHORT).show();
                        }
                    })
                    .show();
            });
        });
    }

    private View buildToolbar() {
        HorizontalScrollView scroll = new HorizontalScrollView(this);
        scroll.setHorizontalScrollBarEnabled(false);
        scroll.setBackgroundColor(0xFF172231);
        LinearLayout tools = new LinearLayout(this);
        tools.setGravity(Gravity.CENTER_VERTICAL);
        tools.setPadding(dp(4), 0, dp(4), 0);
        String[] names = {"SELECT", "MOVE", "ROTATE", "SCALE", "CUBE", "SPHERE",
            "PLANE", "DUPLICATE", "DELETE", "UNDO", "REDO", "VERT", "EDGE",
            "FACE", "EXTRUDE", "INSET", "SUBDIV"};
        for (String name : names) {
            Button b = toolButton(name, name.equals("SELECT") || name.equals("MOVE"));
            b.setOnClickListener(v -> handleTool(name));
            tools.addView(b);
        }
        scroll.addView(tools);
        return scroll;
    }

    private View buildHierarchy() {
        LinearLayout panel = panelColumn("SCENE HIERARCHY");
        panel.addView(treeRow("▾  ◈  Scene", true));
        hierarchyContent = new LinearLayout(this);
        hierarchyContent.setOrientation(LinearLayout.VERTICAL);
        hierarchyContent.setPadding(dp(2), dp(5), dp(2), dp(5));
        TextView waiting = label("Waiting for native scene…", 10, MUTED);
        waiting.setPadding(dp(4), dp(4), dp(4), dp(4));
        hierarchyContent.addView(waiting);
        panel.addView(hierarchyContent);
        LinearLayout selectionActions = new LinearLayout(this);
        selectionActions.setOrientation(LinearLayout.HORIZONTAL);
        multiSelectButton = actionButton("MULTI SELECT", false);
        multiSelectButton.setOnClickListener(v -> {
            multiSelectEnabled = !multiSelectEnabled;
            final Long primary = multiSelectEnabled || multiSelectedEntities.isEmpty()
                ? null : multiSelectedEntities.iterator().next();
            multiSelectedEntities.clear();
            multiSelectButton.setText(multiSelectEnabled ? "MULTI SELECT: ON" :
                "MULTI SELECT");
            if (primary != null && view != null)
                view.queueEvent(() -> NativeBridge.selectSceneEntity(primary));
            refreshProperties();
        });
        selectionActions.addView(multiSelectButton,
            new LinearLayout.LayoutParams(0, dp(32), 1));
        Button clearSelection = actionButton("CLEAR", false);
        clearSelection.setOnClickListener(v -> {
            multiSelectedEntities.clear();
            if (view != null) view.queueEvent(() -> {
                NativeBridge.clearSceneSelection();
                refreshStatusOnGlThread();
                refreshPropertiesOnGlThread();
            });
        });
        selectionActions.addView(clearSelection,
            new LinearLayout.LayoutParams(dp(54), dp(32)));
        panel.addView(selectionActions);
        Button groupTransform = actionButton("GROUP TRANSFORM", false);
        groupTransform.setOnClickListener(v -> showGroupTransformDialog());
        panel.addView(groupTransform);
        Button groupSelected = actionButton("GROUP SELECTED", false);
        groupSelected.setOnClickListener(v -> {
            if (view == null) return;
            view.queueEvent(() -> {
                final long groupId = NativeBridge.groupSelectedSceneEntities();
                runOnUiThread(() -> {
                    if (groupId > 0) {
                        multiSelectedEntities.clear();
                        if (multiSelectEnabled) multiSelectedEntities.add(groupId);
                    }
                });
                refreshStatusOnGlThread();
                refreshPropertiesOnGlThread();
                if (groupId == 0) runOnUiThread(() ->
                    Toast.makeText(this,
                        "Select two or more sibling objects to group",
                        Toast.LENGTH_LONG).show());
            });
        });
        panel.addView(groupSelected);
        panel.addView(new View(this), new LinearLayout.LayoutParams(1, dp(5)));
        Button next = actionButton("SELECT NEXT OBJECT", true);
        next.setOnClickListener(v -> runNative(() -> NativeBridge.selectNext()));
        panel.addView(next);
        Button add = actionButton("+ ADD PRIMITIVE", false);
        add.setOnClickListener(v -> createPrimitive(0));
        panel.addView(add);
        return panel;
    }

    private View buildInspector() {
        LinearLayout panel = panelColumn("PROPERTIES");
        TextView selected = label("◉  SELECTED OBJECT", 11, 0xFF72B5FF);
        selected.setPadding(dp(7), dp(7), dp(7), dp(4));
        panel.addView(selected);
        inspector = label("Loading selected object…", 10, TEXT);
        inspector.setPadding(dp(7), dp(5), dp(7), dp(8));
        panel.addView(inspector);
        panel.addView(section("TRANSFORM"));
        panel.addView(label("Position   X   Y   Z", 10, MUTED));
        panel.addView(label("Rotation   X   Y   Z", 10, MUTED));
        panel.addView(label("Scale      X   Y   Z", 10, MUTED));
        Button editTransform = actionButton("EDIT TRANSFORM", true);
        editTransform.setOnClickListener(v -> showTransformEditor());
        panel.addView(editTransform);
        panel.addView(section("ANIMATION"));
        panel.addView(label("Clip: Current transform", 10, TEXT));
        panel.addView(label("Playback: 60 FPS timeline", 10, MUTED));
        panel.addView(section("MATERIALS"));
        panel.addView(label("Base color, roughness and metallic", 10, MUTED));
        Button editMaterial = actionButton("EDIT MATERIAL", true);
        editMaterial.setOnClickListener(v -> showMaterialEditor());
        panel.addView(editMaterial);
        panel.addView(section("PHYSICS"));
        panel.addView(label("Physics subsystem linked", 10, MUTED));
        Button refresh = actionButton("REFRESH PROPERTIES", false);
        refresh.setOnClickListener(v -> refreshProperties());
        panel.addView(refresh);
        LinearLayout quick = new LinearLayout(this);
        quick.setOrientation(LinearLayout.HORIZONTAL);
        Button toolbox = actionButton("TOOLBOX", false);
        toolbox.setOnClickListener(v -> Toast.makeText(this, "Modeling tools are available in the top toolbar.", Toast.LENGTH_SHORT).show());
        Button quickActions = actionButton("QUICK ACTIONS", false);
        quickActions.setOnClickListener(v -> refreshProperties());
        quick.addView(toolbox, new LinearLayout.LayoutParams(0, dp(32), 1));
        quick.addView(quickActions, new LinearLayout.LayoutParams(0, dp(32), 1));
        panel.addView(quick);
        panel.addView(section("CREATION TOOLS"));
        Button character = actionButton("CREATE RIGGED CHARACTER", true);
        character.setOnClickListener(v -> runNative(() -> NativeBridge.createCharacter()));
        panel.addView(character);
        Button rigEditor = actionButton("OPEN RIG EDITOR", false);
        rigEditor.setOnClickListener(v -> showRigEditor());
        panel.addView(rigEditor);
        Button rigKeyframe = actionButton("ADD RIG KEYFRAME", false);
        rigKeyframe.setOnClickListener(v -> recordRigKeyframe());
        panel.addView(rigKeyframe);
        Button rigClips = actionButton("ANIMATION CLIPS", false);
        rigClips.setOnClickListener(v -> showRigAnimationClips());
        panel.addView(rigClips);
        Button environment = actionButton("GENERATE TERRAIN", true);
        environment.setOnClickListener(v -> showEnvironmentSettings());
        panel.addView(environment);
        Button sceneGenerator = actionButton("GENERATE SCENE LAYOUT", false);
        sceneGenerator.setOnClickListener(v -> showSceneGeneratorDialog());
        panel.addView(sceneGenerator);
        panel.addView(section("LIGHTING"));
        panel.addView(label("Directional light intensity", 10, MUTED));
        SeekBar lightIntensity = new SeekBar(this);
        lightIntensity.setMax(300);
        lightIntensity.setProgress(120);
        lightIntensity.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            public void onProgressChanged(SeekBar bar, int progress, boolean fromUser) {
                if (fromUser && view != null)
                    view.queueEvent(() -> NativeBridge.setLightingIntensity(progress / 100.0f));
            }
            public void onStartTrackingTouch(SeekBar bar) {}
            public void onStopTrackingTouch(SeekBar bar) {}
        });
        panel.addView(lightIntensity, new LinearLayout.LayoutParams(-1, dp(32)));
        panel.addView(section("VFX"));
        vfxToggleButton = actionButton("START PARTICLES", true);
        vfxToggleButton.setOnClickListener(v -> {
            if (view == null) return;
            view.queueEvent(() -> {
                final boolean enabled = NativeBridge.toggleVfx();
                final int count = NativeBridge.getVfxCount();
                runOnUiThread(() -> {
                    vfxToggleButton.setText(enabled ? "STOP PARTICLES" : "START PARTICLES");
                    Toast.makeText(this,
                        enabled ? "Particle emitter active (" + count + ")" :
                            "Particle emitter stopped",
                        Toast.LENGTH_SHORT).show();
                });
            });
        });
        panel.addView(vfxToggleButton);
        Button burstVfx = actionButton("BURST PARTICLES", false);
        burstVfx.setOnClickListener(v -> {
            if (view == null) return;
            view.queueEvent(() -> {
                NativeBridge.burstVfx();
                final int count = NativeBridge.getVfxCount();
                runOnUiThread(() -> Toast.makeText(this,
                    "Live particles: " + count, Toast.LENGTH_SHORT).show());
            });
        });
        panel.addView(burstVfx);
        Button vfxSettings = actionButton("VFX SETTINGS", false);
        vfxSettings.setOnClickListener(v -> showVfxSettings());
        panel.addView(vfxSettings);
        Button volumetricSettings = actionButton("VOLUMETRIC WEATHER", false);
        volumetricSettings.setOnClickListener(v -> showVolumetricWeatherSettings());
        panel.addView(volumetricSettings);
        panel.addView(section("PROJECT"));
        Button saveProject = actionButton("SAVE PROJECT", true);
        saveProject.setOnClickListener(v -> saveProject());
        panel.addView(saveProject);
        Button loadProject = actionButton("LOAD PROJECT", false);
        loadProject.setOnClickListener(v -> loadProject());
        panel.addView(loadProject);
        Button exportProject = actionButton("EXPORT PROJECT ZIP", false);
        exportProject.setOnClickListener(v -> startProjectExport());
        panel.addView(exportProject);
        return panel;
    }

    private View buildAxisControls() {
        LinearLayout bar = new LinearLayout(this);
        bar.setOrientation(LinearLayout.HORIZONTAL);
        bar.setGravity(Gravity.CENTER);
        bar.setPadding(dp(4), dp(2), dp(4), dp(2));
        bar.setBackgroundColor(0xDD172231);
        String[] axes = {"X", "Y", "Z"};
        for (int axis = 0; axis < 3; axis++) {
            final int axisIndex = axis;
            TextView axisLabel = label(axes[axis], 10, 0xFF72B5FF);
            axisLabel.setGravity(Gravity.CENTER);
            bar.addView(axisLabel, new LinearLayout.LayoutParams(dp(14), dp(28)));
            Button negative = toolButton("−", false);
            negative.setTextSize(12);
            negative.setMinHeight(0);
            negative.setMinimumHeight(0);
            negative.setOnClickListener(v -> applyAxisDelta(axisIndex, -1.0f));
            bar.addView(negative, new LinearLayout.LayoutParams(dp(24), dp(28)));
            Button positive = toolButton("+", false);
            positive.setTextSize(12);
            positive.setMinHeight(0);
            positive.setMinimumHeight(0);
            positive.setOnClickListener(v -> applyAxisDelta(axisIndex, 1.0f));
            bar.addView(positive, new LinearLayout.LayoutParams(dp(30), dp(28)));
            if (axis < 2) {
                View separator = new View(this);
                separator.setBackgroundColor(0xFF40536A);
                bar.addView(separator,
                    new LinearLayout.LayoutParams(dp(1), dp(20)));
            }
        }
        return bar;
    }

    private void applyAxisDelta(int axis, float direction) {
        if (view == null) return;
        final int activeMode = mode;
        if (activeMode == 3) {
            Toast.makeText(this, "Choose MOVE, ROTATE, SCALE or a mesh mode first",
                Toast.LENGTH_SHORT).show();
            return;
        }

        final float amount = direction *
            (activeMode == 1 ? 0.08726646f : 0.1f);
        view.queueEvent(() -> {
            float x = axis == 0 ? amount : 0.0f;
            float y = axis == 1 ? amount : 0.0f;
            float z = axis == 2 ? amount : 0.0f;
            if (activeMode == 4)
                NativeBridge.moveMeshSelection(x, y, z);
            else
                NativeBridge.editSelected(x, y, z);
            refreshPropertiesOnGlThread();
        });
    }

    private View buildTimeline() {
        LinearLayout panel = new LinearLayout(this);
        panel.setOrientation(LinearLayout.VERTICAL);
        panel.setPadding(dp(7), dp(3), dp(7), dp(3));
        panel.setBackgroundColor(PANEL);
        LinearLayout head = new LinearLayout(this);
        head.setGravity(Gravity.CENTER_VERTICAL);
        TextView title = label("◷  TIMELINE", 13, TEXT);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        head.addView(title, new LinearLayout.LayoutParams(0, dp(30), 1));
        addTimelineButton(head, "KEY", () -> runNative(() -> NativeBridge.addTransformKeyframe()));
        addTimelineButton(head, "PLAY", () -> {
            timelinePlaying = true;
            runNative(() -> NativeBridge.playTimeline());
            scheduleTimelineRefresh();
        });
        addTimelineButton(head, "PAUSE", () -> {
            timelinePlaying = false;
            runNative(() -> NativeBridge.pauseTimeline());
        });
        addTimelineButton(head, "−10F", () -> seekFrame(-10));
        addTimelineButton(head, "+10F", () -> seekFrame(10));
        frameLabel = label("FRAME 0", 10, 0xFF72B5FF);
        head.addView(frameLabel);
        panel.addView(head);

        timelineScrubber = new SeekBar(this);
        timelineScrubber.setMax(300);
        timelineScrubber.setProgress(0);
        timelineScrubber.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            public void onProgressChanged(SeekBar s, int p, boolean user) {
                if (user) frameLabel.setText("FRAME " + p);
            }
            public void onStartTrackingTouch(SeekBar s) {}
            public void onStopTrackingTouch(SeekBar s) {
                final float frame = s.getProgress();
                view.queueEvent(() -> {
                    NativeBridge.seekTimeline(frame);
                    refreshTimeline();
                });
            }
        });
        panel.addView(timelineScrubber, new LinearLayout.LayoutParams(-1, dp(32)));
        TextView tracks = label("◉  Selected Object Transform       ◆ Position       ◆ Rotation       ◆ Scale",
            10, MUTED);
        tracks.setPadding(dp(5), 0, 0, 0);
        panel.addView(tracks);
        return panel;
    }

    private void showNodeGraph() {
        android.app.Dialog dialog = new android.app.Dialog(this);
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(0xFF0A111B);
        LinearLayout toolbar = new LinearLayout(this);
        toolbar.setOrientation(LinearLayout.HORIZONTAL);
        toolbar.setGravity(Gravity.CENTER_VERTICAL);
        toolbar.setBackgroundColor(0xFF101D2B);
        NodeGraphCanvas graph = new NodeGraphCanvas(this);
        android.content.SharedPreferences prefs = getSharedPreferences("cinematic_node_graph", MODE_PRIVATE);
        String saved = prefs.getString("state", "");
        if (!saved.isEmpty()) {
            NativeBridge.nodeGraphLoadState(saved);
            graph.refresh();
        }
        String[] names = {"VALUE", "ADD", "MULT", "OUTPUT", "CONNECT A", "CONNECT B", "ZOOM +", "ZOOM -", "DELETE", "SAVE", "CLOSE"};
        for (String name : names) {
            Button button = toolButton(name, name.equals("SAVE"));
            button.setTextSize(8);
            button.setOnClickListener(v -> {
                switch (name) {
                    case "VALUE": graph.addNode(0); break;
                    case "ADD": graph.addNode(1); break;
                    case "MULT": graph.addNode(2); break;
                    case "OUTPUT": graph.addNode(3); break;
                    case "CONNECT A": graph.setConnectInput(0); break;
                    case "CONNECT B": graph.setConnectInput(1); break;
                    case "ZOOM +": graph.zoomBy(1.2f); break;
                    case "ZOOM -": graph.zoomBy(0.8333333f); break;
                    case "DELETE": graph.deleteSelected(); break;
                    case "SAVE":
                        String state = NativeBridge.nodeGraphSaveState();
                        if (!state.isEmpty()) {
                            prefs.edit().putString("state", state).apply();
                            Toast.makeText(this, "Node graph saved on this device", Toast.LENGTH_SHORT).show();
                        } else Toast.makeText(this, "Graph could not be saved", Toast.LENGTH_SHORT).show();
                        break;
                    case "CLOSE": dialog.dismiss(); break;
                }
            });
            toolbar.addView(button, new LinearLayout.LayoutParams(0, dp(42), 1));
        }
        root.addView(toolbar, new LinearLayout.LayoutParams(-1, dp(44)));
        root.addView(graph, new LinearLayout.LayoutParams(-1, 0, 1));
        dialog.setContentView(root);
        dialog.show();
        if (dialog.getWindow() != null)
            dialog.getWindow().setLayout(-1, -1);
    }

    private View buildBottomNavigation() {
        LinearLayout nav = new LinearLayout(this);
        nav.setGravity(Gravity.CENTER_VERTICAL);
        nav.setBackgroundColor(0xFF0B111A);
        String[] tabs = {"▣ VIEWPORT", "◷ TIMELINE", "›_ CONSOLE", "⬡ ASSET BROWSER", "✦ AI ASSISTANT", "⌘ NODE GRAPH", "⚙ PROJECT SETTINGS"};
        for (String tab : tabs) {
            Button b = toolButton(tab, tab.startsWith("▣"));
            b.setOnClickListener(v -> {
                if (tab.contains("CONSOLE")) {
                    showConsole();
                } else if (tab.contains("ASSET")) {
                    showAssetBrowser();
                } else if (tab.contains("AI ASSISTANT")) {
                    showAiAssistant();
                } else if (tab.contains("NODE GRAPH")) {
                    showNodeGraph();
                } else if (tab.contains("PROJECT")) {
                    showProjectSettings();
                } else if (tab.contains("TIMELINE")) {
                    Toast.makeText(this, "Timeline dock is directly above.", Toast.LENGTH_SHORT).show();
                }
            });
            nav.addView(b, new LinearLayout.LayoutParams(0, -1, 1));
        }
        return nav;
    }

    private ScrollView wrapPanel(View content) {
        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.setVerticalScrollBarEnabled(false);
        scroll.addView(content);
        return scroll;
    }

    private LinearLayout panelColumn(String title) {
        LinearLayout panel = new LinearLayout(this);
        panel.setOrientation(LinearLayout.VERTICAL);
        panel.setPadding(dp(4), dp(4), dp(4), dp(4));
        panel.setBackgroundColor(PANEL);
        TextView heading = label(title, 11, TEXT);
        heading.setTypeface(Typeface.DEFAULT_BOLD);
        heading.setPadding(dp(6), dp(5), dp(3), dp(7));
        panel.addView(heading);
        View line = new View(this);
        line.setBackgroundColor(0xFF34465B);
        panel.addView(line, new LinearLayout.LayoutParams(-1, dp(1)));
        return panel;
    }

    private TextView treeRow(String text, boolean selected) {
        TextView row = label(text, 10, selected ? Color.WHITE : MUTED);
        row.setPadding(dp(5), dp(5), dp(2), dp(5));
        if (selected) row.setBackgroundColor(0xFF245A99);
        return row;
    }

    private TextView section(String name) {
        TextView t = label(name, 10, 0xFF72B5FF);
        t.setTypeface(Typeface.DEFAULT_BOLD);
        t.setBackgroundColor(PANEL_ALT);
        t.setPadding(dp(7), dp(5), dp(4), dp(5));
        return t;
    }

    private TextView label(String text, int size, int color) {
        TextView t = new TextView(this);
        t.setText(text);
        t.setTextSize(size);
        t.setTextColor(color);
        t.setGravity(Gravity.CENTER_VERTICAL);
        return t;
    }

    private Button toolButton(String text, boolean active) {
        Button b = new Button(this);
        b.setText(text);
        b.setTextSize(9);
        b.setTextColor(active ? Color.WHITE : TEXT);
        b.setAllCaps(false);
        b.setMinWidth(0);
        b.setMinimumWidth(0);
        b.setPadding(dp(5), 0, dp(5), 0);
        b.setBackgroundTintList(android.content.res.ColorStateList.valueOf(
            active ? BLUE : PANEL_ALT));
        return b;
    }

    private Button actionButton(String text, boolean primary) {
        Button b = toolButton(text, primary);
        b.setLayoutParams(new LinearLayout.LayoutParams(-1, dp(34)));
        return b;
    }

    private void addTimelineButton(LinearLayout row, String text, Runnable action) {
        Button b = toolButton(text, text.equals("PLAY"));
        b.setOnClickListener(v -> action.run());
        row.addView(b, new LinearLayout.LayoutParams(-2, dp(30)));
    }

    private void handleTool(String name) {
        switch (name) {
            case "SELECT":
                mode = 3;
                meshSelectionMode = -1;
                break;
            case "MOVE":
                mode = 0;
                meshSelectionMode = -1;
                view.queueEvent(() -> NativeBridge.setEditMode(0));
                break;
            case "ROTATE":
                mode = 1;
                meshSelectionMode = -1;
                view.queueEvent(() -> NativeBridge.setEditMode(1));
                break;
            case "SCALE":
                mode = 2;
                meshSelectionMode = -1;
                view.queueEvent(() -> NativeBridge.setEditMode(2));
                break;
            case "CUBE": createPrimitive(0); return;
            case "SPHERE": createPrimitive(1); return;
            case "PLANE": createPrimitive(2); return;
            case "DUPLICATE": runNative(() -> NativeBridge.duplicateSelected()); return;
            case "DELETE": runNative(() -> NativeBridge.deleteSelected()); return;
            case "UNDO": runNative(() -> NativeBridge.undo()); return;
            case "REDO": runNative(() -> NativeBridge.redo()); return;
            case "VERT":
                mode = 4; meshSelectionMode = 0;
                break;
            case "EDGE":
                mode = 4; meshSelectionMode = 1;
                break;
            case "FACE":
                mode = 4; meshSelectionMode = 2;
                break;
            case "EXTRUDE": runNative(() -> NativeBridge.extrudeSelectedFace(0.25f)); return;
            case "INSET": runNative(() -> NativeBridge.insetSelectedFace(0.2f)); return;
            case "SUBDIV": runNative(() -> NativeBridge.subdivideSelectedMesh()); return;
        }
        refreshProperties();
    }

private void showFacialRigEditor() {
        if (view == null) return;
        view.queueEvent(() -> {
            final String encoded = NativeBridge.getFacialRigControls();
            runOnUiThread(() -> {
                if (encoded == null || encoded.isEmpty()) {
                    Toast.makeText(this, "Create and select a rigged character first",
                        Toast.LENGTH_LONG).show();
                    return;
                }
                LinearLayout controls = new LinearLayout(this);
                controls.setOrientation(LinearLayout.VERTICAL);
                controls.setPadding(dp(14), dp(8), dp(14), dp(4));
                for (String line : encoded.split("\n")) {
                    String[] fields = line.split("\\|", 3);
                    if (fields.length != 3) continue;
                    final String name = fields[0];
                    final float initial = Float.parseFloat(fields[1]);
                    TextView heading = label(name.toUpperCase() + "  •  " +
                        fields[2] + " KEYFRAMES", 10, MUTED);
                    controls.addView(heading);
                    SeekBar slider = new SeekBar(this);
                    slider.setMax(100);
                    slider.setProgress(Math.round(initial * 100));
                    slider.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
                        @Override public void onProgressChanged(SeekBar bar, int progress, boolean fromUser) {
                            if (!fromUser || view == null) return;
                            final float weight = progress / 100.0f;
                            view.queueEvent(() -> NativeBridge.setFacialRigControl(name, weight));
                        }
                        @Override public void onStartTrackingTouch(SeekBar bar) {}
                        @Override public void onStopTrackingTouch(SeekBar bar) {}
                    });
                    controls.addView(slider, new LinearLayout.LayoutParams(-1, dp(40)));
                }
                ScrollView scroll = new ScrollView(this);
                scroll.addView(controls);
                new AlertDialog.Builder(this)
                    .setTitle("FACIAL RIG • BLENDSHAPE CONTROLS")
                    .setMessage("Adjust expression weights, then record all four controls at the current timeline frame.")
                    .setView(scroll)
                    .setNegativeButton("CLOSE", null)
                    .setNeutralButton("RECORD FACIAL KEYS", (dialog, which) -> {
                        if (view == null) return;
                        view.queueEvent(() -> {
                            final boolean added = NativeBridge.addFacialKeyframes();
                            runOnUiThread(() -> Toast.makeText(this,
                                added ? "Facial keyframes recorded" :
                                    "Could not record facial keyframes",
                                Toast.LENGTH_LONG).show());
                        });
                    })
                    .setPositiveButton("DONE", null)
                    .show();
            });
        });
    }

        private void showRigAnimationClips() {
        if (view == null) return;
        view.queueEvent(() -> {
            final String encoded = NativeBridge.getRigAnimationClips();
            final String hierarchy = NativeBridge.getRigHierarchy();
            runOnUiThread(() -> {
                if (encoded == null || encoded.isEmpty()) {
                    if (hierarchy == null || hierarchy.isEmpty()) {
                        Toast.makeText(this, "Select a rigged character first",
                            Toast.LENGTH_SHORT).show();
                    } else {
                        new AlertDialog.Builder(this)
                            .setTitle("RIG ANIMATION")
                            .setMessage("Create an empty clip for manual keyframing or generate a cyclic walk clip.")
                            .setNegativeButton("GENERATE WALK CYCLE", (dialog, which) ->
                                generateRigWalkCycle())
                            .setPositiveButton("NEW CLIP", (dialog, which) ->
                                showCreateRigAnimationClipDialog())
                            .show();
                    }
                    return;
                }
                String[] lines = encoded.split("\n");
                java.util.ArrayList<String> rows = new java.util.ArrayList<>();
                for (String line : lines) {
                    String[] fields = line.split("\\|", 4);
                    if (fields.length == 4)
                        rows.add(fields[1] + "  •  " + fields[3] +
                            " tracks  •  " + fields[2] + " s");
                }
                new AlertDialog.Builder(this)
                    .setTitle("RIG ANIMATION CLIPS")
                    .setItems(rows.toArray(new String[0]), (dialog, which) -> {
                        String[] fields = lines[which].split("\\|", 4);
                        if (fields.length != 4) return;
                        final int index = Integer.parseInt(fields[0]);
                        if (view == null) return;
                        view.queueEvent(() -> {
                            final boolean selected = NativeBridge.selectRigAnimationClip(index);
                            runOnUiThread(() -> Toast.makeText(this,
                                selected ? "Animation clip selected" :
                                    "Could not select animation clip",
                                Toast.LENGTH_SHORT).show());
                        });
                    })
                    .setNegativeButton("GENERATE WALK CYCLE", (dialog, which) ->
                        generateRigWalkCycle())
                    .setNeutralButton("NEW CLIP", (dialog, which) ->
                        showCreateRigAnimationClipDialog())
                    .setPositiveButton("CLOSE", null)
                    .show();
            });
        });
    }

private void generateRigWalkCycle() {
        if (view == null) return;
        view.queueEvent(() -> {
            final boolean generated = NativeBridge.generateRigWalkCycle();
            runOnUiThread(() -> Toast.makeText(this,
                generated ? "Procedural walk cycle generated and selected" :
                    "Could not generate a walk cycle for the selected rig",
                Toast.LENGTH_LONG).show());
        });
    }

        private void showCreateRigAnimationClipDialog() {
        EditText name = new EditText(this);
        name.setSingleLine(true);
        name.setTextColor(TEXT);
        name.setHint("Animation clip name");
        name.setText("Animation " + (System.currentTimeMillis() % 10000));
        new AlertDialog.Builder(this)
            .setTitle("CREATE ANIMATION CLIP")
            .setView(name)
            .setNegativeButton("CANCEL", null)
            .setPositiveButton("CREATE", (dialog, which) -> {
                String clipName = name.getText().toString().trim();
                if (clipName.isEmpty()) return;
                if (view == null) return;
                view.queueEvent(() -> {
                    final boolean created = NativeBridge.createRigAnimationClip(clipName);
                    runOnUiThread(() -> Toast.makeText(this,
                        created ? "Animation clip created" :
                            "Clip name is invalid or already exists",
                        Toast.LENGTH_LONG).show());
                });
            })
            .show();
    }

    private void recordRigKeyframe() {
        if (view == null) return;
        view.queueEvent(() -> {
            final boolean added = NativeBridge.addRigKeyframe();
            runOnUiThread(() -> Toast.makeText(this,
                added ? "Rig keyframe recorded" :
                    "Select a rigged character before adding a keyframe",
                Toast.LENGTH_LONG).show());
        });
    }

    private void showRigEditor() {
        if (view == null) return;
        view.queueEvent(() -> {
            final String encoded = NativeBridge.getRigHierarchy();
            runOnUiThread(() -> {
                if (encoded == null || encoded.isEmpty()) {
                    Toast.makeText(this,
                        "Select a character created with CREATE RIGGED CHARACTER",
                        Toast.LENGTH_LONG).show();
                    return;
                }
                java.util.ArrayList<String> rows = new java.util.ArrayList<>();
                for (String row : encoded.split("\n")) {
                    String[] fields = row.split("\\|", 6);
                    if (fields.length == 6)
                        rows.add(fields[0] + "  " + fields[2] +
                            "  (parent " + fields[1] + ")");
                }
                if (rows.isEmpty()) {
                    Toast.makeText(this, "Rig data is unavailable",
                        Toast.LENGTH_SHORT).show();
                    return;
                }
                String[] labels = rows.toArray(new String[0]);
                new AlertDialog.Builder(this)
                    .setTitle("SKELETON RIG • " + labels.length + " BONES")
                    .setItems(labels, (dialog, which) -> {
                        String[] fields = encoded.split("\n")[which].split("\\|", 6);
                        if (fields.length != 6) return;
                        editRigBone(Integer.parseInt(fields[0]),
                            Float.parseFloat(fields[3]),
                            Float.parseFloat(fields[4]),
                            Float.parseFloat(fields[5]));
                    })
                    .setNegativeButton("LEFT ARM IK", (dialog, which) -> showRigIKDialog(true))
                    .setNeutralButton("RIGHT ARM IK", (dialog, which) -> showRigIKDialog(false))
                    .setPositiveButton("CLOSE", null)
                    .show();
            });
        });
    }

    private void showRigIKDialog(boolean leftArm) {
        LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);
        content.setPadding(dp(14), dp(8), dp(14), dp(4));
        EditText[] fields = new EditText[3];
        String[] axes = {"TARGET X", "TARGET Y", "TARGET Z"};
        float[] defaults = {leftArm ? -0.52f : 0.52f, 1.75f, 0.0f};
        for (int i = 0; i < fields.length; i++) {
            content.addView(label(axes[i], 10, MUTED));
            EditText input = new EditText(this);
            input.setSingleLine(true);
            input.setTextColor(TEXT);
            input.setInputType(android.text.InputType.TYPE_CLASS_NUMBER |
                android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL |
                android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
            input.setText(Float.toString(defaults[i]));
            fields[i] = input;
            content.addView(input, new LinearLayout.LayoutParams(-1, dp(42)));
        }
        new AlertDialog.Builder(this)
            .setTitle(leftArm ? "LEFT ARM TWO-BONE IK" : "RIGHT ARM TWO-BONE IK")
            .setMessage("Target coordinates are in scene space. The generated arm is planar.")
            .setView(content)
            .setNegativeButton("CANCEL", null)
            .setPositiveButton("SOLVE", (dialog, which) -> {
                try {
                    final float x = Float.parseFloat(fields[0].getText().toString().trim());
                    final float y = Float.parseFloat(fields[1].getText().toString().trim());
                    final float z = Float.parseFloat(fields[2].getText().toString().trim());
                    final int shoulder = leftArm ? 3 : 6;
                    final int elbow = leftArm ? 4 : 7;
                    final int hand = leftArm ? 5 : 8;
                    if (view == null) return;
                    view.queueEvent(() -> {
                        final boolean solved = NativeBridge.solveRigTwoBoneIK(
                            shoulder, elbow, hand, x, y, z, leftArm);
                        refreshPropertiesOnGlThread();
                        runOnUiThread(() -> Toast.makeText(this,
                            solved ? "Arm IK solved" :
                                "IK target unreachable or rig not planar",
                            Toast.LENGTH_LONG).show());
                    });
                } catch (NumberFormatException error) {
                    Toast.makeText(this, "Enter valid target coordinates",
                        Toast.LENGTH_SHORT).show();
                }
            })
            .show();
    }

    private void editRigBone(int boneIndex, float rx, float ry, float rz) {
        LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);
        content.setPadding(dp(14), dp(8), dp(14), dp(4));
        EditText[] fields = new EditText[3];
        String[] axes = {"ROTATION X (radians)", "ROTATION Y (radians)",
            "ROTATION Z (radians)"};
        float[] values = {rx, ry, rz};
        for (int i = 0; i < fields.length; i++) {
            content.addView(label(axes[i], 10, MUTED));
            EditText input = new EditText(this);
            input.setSingleLine(true);
            input.setTextColor(TEXT);
            input.setInputType(android.text.InputType.TYPE_CLASS_NUMBER |
                android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL |
                android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
            input.setText(Float.toString(values[i]));
            fields[i] = input;
            content.addView(input, new LinearLayout.LayoutParams(-1, dp(42)));
        }
        new AlertDialog.Builder(this)
            .setTitle("EDIT BONE ROTATION")
            .setView(content)
            .setNegativeButton("CANCEL", null)
            .setNeutralButton("RESET", (dialog, which) -> applyRigRotation(boneIndex, 0, 0, 0))
            .setPositiveButton("APPLY", (dialog, which) -> {
                try {
                    applyRigRotation(boneIndex,
                        Float.parseFloat(fields[0].getText().toString().trim()),
                        Float.parseFloat(fields[1].getText().toString().trim()),
                        Float.parseFloat(fields[2].getText().toString().trim()));
                } catch (NumberFormatException error) {
                    Toast.makeText(this, "Enter valid rotation values",
                        Toast.LENGTH_SHORT).show();
                }
            })
            .show();
    }

    private void applyRigRotation(int boneIndex, float x, float y, float z) {
        if (view == null) return;
        view.queueEvent(() -> {
            final boolean applied = NativeBridge.setRigBoneRotation(boneIndex, x, y, z);
            refreshPropertiesOnGlThread();
            if (!applied) runOnUiThread(() -> Toast.makeText(this,
                "Bone rotation could not be applied", Toast.LENGTH_SHORT).show());
        });
    }

    private void showTransformEditor() {
        if (view == null) return;
        view.queueEvent(() -> {
            final String encoded = NativeBridge.getSelectedTransform();
            runOnUiThread(() -> {
                String[] values = encoded == null ? new String[0] : encoded.split("\\|");
                if (values.length != 9) {
                    Toast.makeText(this, "Select an object before editing its transform",
                        Toast.LENGTH_SHORT).show();
                    return;
                }

                LinearLayout content = new LinearLayout(this);
                content.setOrientation(LinearLayout.VERTICAL);
                content.setPadding(dp(12), dp(8), dp(12), dp(4));
                EditText[] fields = new EditText[9];
                String[] groups = {"POSITION", "ROTATION", "SCALE"};
                String[] axes = {"X", "Y", "Z"};
                for (int group = 0; group < 3; group++) {
                    TextView heading = section(groups[group]);
                    content.addView(heading);
                    LinearLayout line = new LinearLayout(this);
                    line.setOrientation(LinearLayout.HORIZONTAL);
                    for (int axis = 0; axis < 3; axis++) {
                        int index = group * 3 + axis;
                        EditText input = new EditText(this);
                        input.setSingleLine(true);
                        input.setTextSize(13);
                        input.setTextColor(TEXT);
                        input.setHint(axes[axis]);
                        input.setInputType(android.text.InputType.TYPE_CLASS_NUMBER |
                            android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL |
                            android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
                        input.setText(values[index]);
                        fields[index] = input;
                        LinearLayout.LayoutParams params =
                            new LinearLayout.LayoutParams(0, dp(44), 1);
                        params.setMargins(dp(3), dp(3), dp(3), dp(3));
                        line.addView(input, params);
                    }
                    content.addView(line);
                }

                ScrollView scroll = new ScrollView(this);
                scroll.addView(content);
                new AlertDialog.Builder(this)
                    .setTitle("EDIT OBJECT TRANSFORM")
                    .setView(scroll)
                    .setNegativeButton("CANCEL", null)
                    .setPositiveButton("APPLY", (dialog, which) -> {
                        final float[] numbers = new float[9];
                        try {
                            for (int i = 0; i < fields.length; i++)
                                numbers[i] = Float.parseFloat(
                                    fields[i].getText().toString().trim());
                        } catch (NumberFormatException error) {
                            Toast.makeText(this, "Enter valid numbers in all fields",
                                Toast.LENGTH_SHORT).show();
                            return;
                        }
                        view.queueEvent(() -> {
                            final boolean applied = NativeBridge.setSelectedTransform(
                                numbers[0], numbers[1], numbers[2],
                                numbers[3], numbers[4], numbers[5],
                                numbers[6], numbers[7], numbers[8]);
                            refreshPropertiesOnGlThread();
                            if (!applied) runOnUiThread(() ->
                                Toast.makeText(this, "Transform update failed",
                                    Toast.LENGTH_SHORT).show());
                        });
                    })
                    .show();
            });
        });
    }

    private void showMaterialEditor() {
        if (view == null) return;
        view.queueEvent(() -> {
            final String encoded = NativeBridge.getSelectedMaterial();
            runOnUiThread(() -> {
                String[] values = encoded == null ? new String[0] : encoded.split("\\|");
                if (values.length != 5) {
                    Toast.makeText(this, "Select an object with a material first",
                        Toast.LENGTH_SHORT).show();
                    return;
                }

                String[] labels = {"RED", "GREEN", "BLUE", "ROUGHNESS", "METALLIC"};
                EditText[] fields = new EditText[5];
                LinearLayout content = new LinearLayout(this);
                content.setOrientation(LinearLayout.VERTICAL);
                content.setPadding(dp(14), dp(8), dp(14), dp(4));
                for (int i = 0; i < fields.length; i++) {
                    TextView label = label(labels[i], 10, MUTED);
                    content.addView(label);
                    EditText input = new EditText(this);
                    input.setSingleLine(true);
                    input.setTextColor(TEXT);
                    input.setText(values[i]);
                    input.setInputType(android.text.InputType.TYPE_CLASS_NUMBER |
                        android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL |
                        android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
                    fields[i] = input;
                    content.addView(input,
                        new LinearLayout.LayoutParams(-1, dp(42)));
                }

                new AlertDialog.Builder(this)
                    .setTitle("EDIT MATERIAL")
                    .setView(content)
                    .setNegativeButton("CANCEL", null)
                    .setPositiveButton("APPLY", (dialog, which) -> {
                        final float[] numbers = new float[5];
                        try {
                            for (int i = 0; i < fields.length; i++)
                                numbers[i] = Float.parseFloat(
                                    fields[i].getText().toString().trim());
                        } catch (NumberFormatException error) {
                            Toast.makeText(this, "Enter valid material values",
                                Toast.LENGTH_SHORT).show();
                            return;
                        }
                        view.queueEvent(() -> {
                            final boolean applied = NativeBridge.setSelectedMaterial(
                                numbers[0], numbers[1], numbers[2],
                                numbers[3], numbers[4]);
                            refreshPropertiesOnGlThread();
                            if (!applied) runOnUiThread(() ->
                                Toast.makeText(this, "Material update failed",
                                    Toast.LENGTH_SHORT).show());
                        });
                    })
                    .show();
            });
        });
    }


    private void showAiAssistant() {
        LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);
        content.setPadding(dp(12), dp(8), dp(12), dp(4));
        content.addView(label("LOCAL MODEL • Inference runs on this same Android device; no cloud request.", 11, MUTED));
        EditText prompt = new EditText(this);
        prompt.setTextColor(TEXT);
        prompt.setHintTextColor(MUTED);
        prompt.setHint("Ask about modeling, materials, animation, rigging or VFX…");
        prompt.setMinLines(3);
        prompt.setMaxLines(5);
        prompt.setInputType(android.text.InputType.TYPE_CLASS_TEXT | android.text.InputType.TYPE_TEXT_FLAG_MULTI_LINE);
        content.addView(prompt, new LinearLayout.LayoutParams(-1, dp(88)));
        content.addView(label("Endpoint: 127.0.0.1:9931 • llama.cpp OpenAI-compatible server", 10, MUTED));
        new AlertDialog.Builder(this)
            .setTitle("CINEMATIC LOCAL AI")
            .setView(content)
            .setNegativeButton("CLOSE", null)
            .setNeutralButton("PREVIEW EDITOR ACTION", (dialog, which) -> {
                final String request = prompt.getText().toString().trim();
                if (request.isEmpty() || view == null) return;
                view.queueEvent(() -> {
                    final String preview = NativeBridge.previewAiPrompt(request);
                    runOnUiThread(() -> new AlertDialog.Builder(this)
                        .setTitle("OFFLINE ACTION PREVIEW")
                        .setMessage(preview == null ? "No plan returned." : preview)
                        .setNegativeButton("CANCEL", null)
                        .setPositiveButton("APPLY", (confirm, choice) -> {
                            if (view == null) return;
                            view.queueEvent(() -> {
                                final String result = NativeBridge.applyAiPrompt(request);
                                refreshPropertiesOnGlThread();
                                refreshStatusOnGlThread();
                                runOnUiThread(() -> new AlertDialog.Builder(this)
                                    .setTitle("EDITOR ACTION RESULT")
                                    .setMessage(result == null ? "No result returned." : result)
                                    .setPositiveButton("CLOSE", null).show());
                            });
                        }).show());
                });
            })
            .setPositiveButton("ASK LOCAL MODEL", (dialog, which) -> {
                final String request = prompt.getText().toString().trim();
                if (request.isEmpty()) return;
                final AlertDialog waiting = new AlertDialog.Builder(this)
                    .setTitle("LOCAL INFERENCE").setMessage("Waiting for the on-device model…")
                    .setCancelable(false).create();
                waiting.show();
                LocalLlmClient.ask(request, (answer, error) -> {
                    if (isFinishing()) return;
                    waiting.dismiss();
                    new AlertDialog.Builder(this)
                        .setTitle(error == null ? "LOCAL MODEL RESPONSE" : "LOCAL MODEL UNAVAILABLE")
                        .setMessage(error == null ? answer : error)
                        .setPositiveButton("CLOSE", null).show();
                });
            }).show();
    }

    private void showMcpBridgeDialog() {
        if (view == null) return;
        view.queueEvent(() -> {
            final String snapshot = NativeBridge.getMcpSceneSnapshot();
            runOnUiThread(() -> {
                String state = mcpBridgeServer == null
                    ? "Bridge stopped. Enable it to create a one-session pairing token."
                    : "Authenticated loopback bridge running on 127.0.0.1:39741.";
                new AlertDialog.Builder(this)
                    .setTitle("LIVE MCP EDITOR SESSION")
                    .setMessage(state + "\n\n" + (snapshot == null ? "Scene snapshot unavailable." : snapshot))
                    .setPositiveButton(mcpBridgeServer == null ? "START SECURE BRIDGE" : "BRIDGE ACTIVE", (d, w) -> {
                        if (mcpBridgeServer == null) startMcpBridge();
                        else Toast.makeText(this, "Secure MCP bridge is active on 127.0.0.1:39741", Toast.LENGTH_LONG).show();
                    })
                    .setNegativeButton("STOP / READ ONLY", (d, w) -> stopMcpBridge())
                    .setNeutralButton("CLOSE", null)
                    .show();
            });
        });
    }

    private void startMcpBridge() {
        if (mcpBridgeServer != null) return;
        byte[] random = new byte[32];
        new SecureRandom().nextBytes(random);
        StringBuilder encoded = new StringBuilder(random.length * 2);
        for (byte b : random) encoded.append(String.format(java.util.Locale.ROOT, "%02x", b & 255));
        String token = encoded.toString();
        try {
            mcpBridgeServer = new McpBridgeServer(token.getBytes(java.nio.charset.StandardCharsets.UTF_8), this::handleMcpRequest);
            mcpBridgeServer.start();
            if (view != null) view.queueEvent(() -> NativeBridge.setMcpMutationPermission(true));
            showMcpPairingToken(token);
        } catch (Exception error) {
            if (mcpBridgeServer != null) mcpBridgeServer.close();
            mcpBridgeServer = null;
            Toast.makeText(this, "Could not start secure MCP bridge: " + error.getMessage(), Toast.LENGTH_LONG).show();
        } finally {
            java.util.Arrays.fill(random, (byte) 0);
        }
    }

    private void showMcpPairingToken(String secret) {
        if (mcpBridgeServer == null || secret == null) return;
        new AlertDialog.Builder(this)
            .setTitle("MCP BRIDGE PAIRING TOKEN")
            .setMessage("Copy this token into the MCP host environment as CINEMATIC_BRIDGE_TOKEN. The endpoint is loopback-only at 127.0.0.1:39741. This token is shown once; stopping the bridge revokes it. Keep it private.\\n\\n" + secret)
            .setPositiveButton("COPY TOKEN", (d, w) -> {
                android.content.ClipboardManager clipboard =
                    (android.content.ClipboardManager)getSystemService(CLIPBOARD_SERVICE);
                if (clipboard != null) {
                    clipboard.setPrimaryClip(android.content.ClipData.newPlainText(
                        "CINEMATIC_BRIDGE_TOKEN", secret));
                    Toast.makeText(this, "Pairing token copied", Toast.LENGTH_SHORT).show();
                }
            })
            .setNegativeButton("CLOSE", null).show();
    }

    private static boolean bounded(double value, double minimum, double maximum) {
        return !Double.isNaN(value) && !Double.isInfinite(value) &&
            value >= minimum && value <= maximum;
    }

    private static long newMcpProposalId() {
        return (System.nanoTime() & 0x3fffffffffffffffL) | (1L << 62);
    }

    private void stopMcpBridge() {
        if (mcpBridgeServer != null) mcpBridgeServer.close();
        mcpBridgeServer = null;
        synchronized (mcpPending) { mcpPending.clear(); }
        if (view != null) view.queueEvent(() -> NativeBridge.setMcpMutationPermission(false));
        Toast.makeText(this, "MCP bridge stopped; editor is read-only to MCP.", Toast.LENGTH_SHORT).show();
    }

    private JSONObject handleMcpRequest(String method, JSONObject params) throws Exception {
        if (mcpBridgeServer == null) throw new SecurityException("MCP bridge is stopped");
        if ("session.inspect".equals(method) || "scene.inspect".equals(method) ||
            "selection.inspect".equals(method) || "history.inspect".equals(method)) {
            final String[] value = new String[1];
            final String[] material = new String[1];
            final String[] facial = new String[1];
            final String[] clips = new String[1];
            final String[] vfx = new String[1];
            final String[] weather = new String[1];
            final float[] lightIntensity = new float[1];
            CountDownLatch latch = new CountDownLatch(1);
            EngineView target = view;
            if (target == null) throw new IllegalStateException("Editor viewport is unavailable");
            target.queueEvent(() -> {
                try {
                    if ("selection.inspect".equals(method)) {
                        value[0] = NativeBridge.getSelectedProperties();
                        material[0] = NativeBridge.getSelectedMaterial();
                        facial[0] = NativeBridge.getFacialRigControls();
                        clips[0] = NativeBridge.getRigAnimationClips();
                        vfx[0] = NativeBridge.getVfxConfig();
                        weather[0] = NativeBridge.getVolumetricWeather();
                        lightIntensity[0] = NativeBridge.getMcpLightingIntensity();
                    } else value[0] = NativeBridge.getMcpSceneSnapshot();
                } finally { latch.countDown(); }
            });
            if (!latch.await(5, TimeUnit.SECONDS)) throw new IOException("Editor thread timed out");
            JSONObject result = new JSONObject();
            result.put("format", "cinematic-live-snapshot-v1");
            result.put("raw", value[0] == null ? "" : value[0]);
            if ("selection.inspect".equals(method)) {
                result.put("properties", value[0] == null ? "" : value[0]);
                result.put("material", material[0] == null ? "" : material[0]);
                result.put("facial_controls", facial[0] == null ? "" : facial[0]);
                result.put("animation_clips", clips[0] == null ? "" : clips[0]);
                result.put("vfx_config", vfx[0] == null ? "" : vfx[0]);
                result.put("volumetric_weather", weather[0] == null ? "" : weather[0]);
                result.put("lighting_intensity", lightIntensity[0]);
            }
            if ("history.inspect".equals(method)) {
                String[] lines = (value[0] == null ? "" : value[0]).split("\\n");
                if (lines.length > 0) {
                    String[] session = lines[0].split("\\|");
                    if (session.length >= 6) {
                        result.put("can_undo", "1".equals(session[4]));
                        result.put("can_redo", "1".equals(session[5]));
                    }
                }
            }
            return result;
        }
        if ("operation.propose".equals(method)) {
            JSONObject operation = params.optJSONObject("operation");
            if (operation == null) throw new IllegalArgumentException("operation object required");
            String kind = operation.optString("kind", "");
            long entity = operation.optLong("entity_id", 0);
            final String[] response = new String[1];
            CountDownLatch latch = new CountDownLatch(1);
            EngineView target = view;
            if (target == null) throw new IllegalStateException("Editor viewport is unavailable");
            boolean nativeProposal = "rename".equals(kind) || "delete".equals(kind) || "transform".equals(kind);
            final long[] proposalId = new long[1];
            final boolean[] destructive = new boolean[1];
            final String[] summary = new String[1];
            target.queueEvent(() -> {
                try {
                    if ("rename".equals(kind)) response[0] = NativeBridge.proposeMcpRename(entity, operation.optString("name", ""));
                    else if ("delete".equals(kind)) response[0] = NativeBridge.proposeMcpDelete(entity);
                    else if ("transform".equals(kind)) {
                        JSONArray p = operation.optJSONArray("position");
                        JSONArray r = operation.optJSONArray("rotation");
                        JSONArray s = operation.optJSONArray("scale");
                        if (p == null || r == null || s == null || p.length()!=3 || r.length()!=3 || s.length()!=3)
                            response[0] = "ERROR|transform requires 3-value position, rotation and scale arrays";
                        else response[0] = NativeBridge.proposeMcpTransform(entity,
                            (float)p.optDouble(0), (float)p.optDouble(1), (float)p.optDouble(2),
                            (float)r.optDouble(0), (float)r.optDouble(1), (float)r.optDouble(2),
                            (float)s.optDouble(0), (float)s.optDouble(1), (float)s.optDouble(2));
                    } else if ("material".equals(kind)) {
                        JSONArray color = operation.optJSONArray("base_color");
                        double rough = operation.optDouble("roughness", -1);
                        double metal = operation.optDouble("metallic", -1);
                        if (entity <= 0 || color == null || color.length()!=3 ||
                            !bounded(color.optDouble(0,-1),0,1) || !bounded(color.optDouble(1,-1),0,1) ||
                            !bounded(color.optDouble(2,-1),0,1) || !bounded(rough,0,1) || !bounded(metal,0,1))
                            response[0] = "ERROR|material requires entity_id, base_color[3], roughness and metallic in [0,1]";
                        else { proposalId[0]=newMcpProposalId(); summary[0]="Set material on entity "+entity+" (RGB "+color.optDouble(0)+", "+color.optDouble(1)+", "+color.optDouble(2)+"; roughness "+rough+"; metallic "+metal+")"; }
                    } else if ("lighting".equals(kind)) {
                        double intensity=operation.optDouble("intensity",-1);
                        if (!bounded(intensity,0,3)) response[0]="ERROR|lighting intensity must be in [0,3]";
                        else { proposalId[0]=newMcpProposalId(); summary[0]="Set scene light intensity to "+intensity; }
                    } else if ("animation".equals(kind)) {
                        String channel=operation.optString("channel","");
                        double value=operation.optDouble("value",-1);
                        JSONArray rotation=operation.optJSONArray("rotation");
                        if (entity<=0 || !("facial_control".equals(channel) || "bone_rotation".equals(channel)))
                            response[0]="ERROR|animation requires a supported channel and entity_id";
                        else if ("facial_control".equals(channel) &&
                            (operation.optString("name","").isEmpty() || !bounded(value,0,1)))
                            response[0]="ERROR|facial control requires a name and value in [0,1]";
                        else if ("bone_rotation".equals(channel) &&
                            (operation.optInt("bone_index",-1)<0 || rotation==null || rotation.length()!=3 ||
                             !bounded(rotation.optDouble(0,999),-100,100) ||
                             !bounded(rotation.optDouble(1,999),-100,100) ||
                             !bounded(rotation.optDouble(2,999),-100,100)))
                            response[0]="ERROR|bone rotation requires bone_index and three finite values in [-100,100]";
                        else { proposalId[0]=newMcpProposalId(); summary[0]="Adjust "+channel+" on entity "+entity+("facial_control".equals(channel) ? " ("+operation.optString("name")+" = "+value+")" : " (bone "+operation.optInt("bone_index")+" rotation "+rotation.toString()+")"); }
                    } else if ("vfx".equals(kind)) {
                        JSONArray velocity=operation.optJSONArray("velocity");
                        double rate=operation.optDouble("emission_rate",-1), life=operation.optDouble("lifetime",-1);
                        double size=operation.optDouble("particle_size",-1), gravity=operation.optDouble("gravity_y",999);
                        int maximum=operation.optInt("maximum_particles",-1);
                        if (!bounded(rate,0,240) || !bounded(life,0.1,10) || !bounded(size,0.01,1) ||
                            !bounded(gravity,-20,20) || maximum<1 || maximum>256 || velocity==null || velocity.length()!=3 ||
                            !bounded(velocity.optDouble(0,999),-20,20) || !bounded(velocity.optDouble(1,999),-20,20) ||
                            !bounded(velocity.optDouble(2,999),-20,20))
                            response[0]="ERROR|invalid VFX emitter parameters or values outside supported limits";
                        else { proposalId[0]=newMcpProposalId(); summary[0]="Update particle emitter: rate "+rate+", lifetime "+life+", size "+size+", gravity "+gravity+", max particles "+maximum+", velocity "+velocity.toString(); }
                    } else if ("weather".equals(kind)) {
                        double density=operation.optDouble("density",-1);
                        double windX=operation.optDouble("wind_x",999);
                        double windZ=operation.optDouble("wind_z",999);
                        int steps=operation.optInt("steps",-1);
                        if (!bounded(density,0,1) || !bounded(windX,-3,3) ||
                            !bounded(windZ,-3,3) || steps<0 || steps>8)
                            response[0]="ERROR|weather requires density [0,1], wind components [-3,3] and steps [0,8]";
                        else { proposalId[0]=newMcpProposalId(); summary[0]="Set volumetric weather: density "+density+", wind "+windX+"/"+windZ+", steps "+steps; }
                    } else response[0] = "ERROR|unsupported operation kind";
                } finally { latch.countDown(); }
            });
            if (!latch.await(5, TimeUnit.SECONDS)) throw new IOException("Editor proposal timed out");
            if (nativeProposal) {
                if (response[0] == null || response[0].startsWith("ERROR|"))
                    throw new IllegalArgumentException(response[0] == null ? "Proposal failed" : response[0]);
                String[] parts = response[0].split("\\|", 3);
                proposalId[0] = Long.parseLong(parts[0]);
                destructive[0] = "1".equals(parts[1]);
                summary[0] = parts.length > 2 ? parts[2] : "AI editor operation";
            } else if (response[0] != null) {
                throw new IllegalArgumentException(response[0]);
            }
            JSONObject stored = new JSONObject(operation.toString());
            synchronized (mcpPending) {
                long now = System.currentTimeMillis();
                java.util.Iterator<Map.Entry<Long, McpPendingProposal>> iterator = mcpPending.entrySet().iterator();
                while (iterator.hasNext()) if (now - iterator.next().getValue().createdAt > 120000) iterator.remove();
                if (mcpPending.size() >= 128) throw new IllegalStateException("Too many pending MCP proposals");
                mcpPending.put(proposalId[0], new McpPendingProposal(summary[0], destructive[0], stored, nativeProposal));
            }
            JSONObject result = new JSONObject();
            result.put("proposal_id", proposalId[0]);
            result.put("summary", summary[0]);
            result.put("destructive", destructive[0]);
            result.put("requires_editor_confirmation", true);
            return result;
        }
        if ("operation.apply".equals(method)) {
            long proposalId = params.optLong("proposal_id", 0);
            McpPendingProposal pending;
            synchronized (mcpPending) { pending = mcpPending.get(proposalId); }
            if (pending == null || System.currentTimeMillis() - pending.createdAt > 120000) {
                synchronized (mcpPending) { mcpPending.remove(proposalId); }
                throw new IllegalArgumentException("Unknown or expired proposal");
            }
            final boolean[] approved = new boolean[1];
            CountDownLatch approvalLatch = new CountDownLatch(1);
            synchronized (mcpApprovalLock) {
                runOnUiThread(() -> {
                    AlertDialog.Builder approval = new AlertDialog.Builder(this)
                        .setTitle("AI EDITOR CHANGE")
                        .setMessage(pending.summary + "\n\nApply this change to the current scene?")
                        .setNegativeButton("REJECT", (d, w) -> approvalLatch.countDown())
                        .setPositiveButton("REVIEW / APPLY", (d, w) -> {
                            if (pending.destructive) {
                                new AlertDialog.Builder(this)
                                    .setTitle("CONFIRM DESTRUCTIVE CHANGE")
                                    .setMessage("This operation deletes scene content. Confirm only if the affected objects should be removed.")
                                    .setNegativeButton("CANCEL", (x, y) -> approvalLatch.countDown())
                                    .setPositiveButton("CONFIRM DELETE", (x, y) -> { approved[0] = true; approvalLatch.countDown(); })
                                    .show();
                            } else { approved[0] = true; approvalLatch.countDown(); }
                        });
                    approval.show();
                });
                if (!approvalLatch.await(60, TimeUnit.SECONDS)) throw new IOException("Editor approval timed out");
                    if (!approved[0]) throw new SecurityException("Operation rejected by editor user");
                }
            if (mcpBridgeServer == null) throw new SecurityException("MCP bridge was stopped before apply");
            final boolean[] applied = new boolean[1];
            CountDownLatch applyLatch = new CountDownLatch(1);
            EngineView target = view;
            if (target == null) throw new IllegalStateException("Editor viewport is unavailable");
            target.queueEvent(() -> {
                try {
                    if (mcpBridgeServer == null) return;
                    if (pending.nativeProposal) {
                        String result = NativeBridge.applyMcpOperation(proposalId, true, pending.destructive);
                        applied[0] = result != null && result.startsWith("OK|");
                    } else {
                        JSONObject op = pending.operation;
                        String kind = op.optString("kind", "");
                        long entity = op.optLong("entity_id", 0);
                        if ("material".equals(kind)) {
                            JSONArray color = op.optJSONArray("base_color");
                            applied[0] = NativeBridge.selectSceneEntity(entity) && color != null &&
                                NativeBridge.setSelectedMaterial((float)color.optDouble(0),
                                    (float)color.optDouble(1), (float)color.optDouble(2),
                                    (float)op.optDouble("roughness"), (float)op.optDouble("metallic"));
                        } else if ("lighting".equals(kind)) {
                            applied[0] = NativeBridge.setMcpLightingIntensity((float)op.optDouble("intensity"));
                        } else if ("animation".equals(kind)) {
                            applied[0] = NativeBridge.selectSceneEntity(entity);
                            if (applied[0] && "facial_control".equals(op.optString("channel")))
                                applied[0] = NativeBridge.setFacialRigControl(op.optString("name"),
                                    (float)op.optDouble("value"));
                            else if (applied[0] && "bone_rotation".equals(op.optString("channel"))) {
                                JSONArray rotation = op.optJSONArray("rotation");
                                applied[0] = rotation != null && NativeBridge.setRigBoneRotation(
                                    op.optInt("bone_index"), (float)rotation.optDouble(0),
                                    (float)rotation.optDouble(1), (float)rotation.optDouble(2));
                            } else applied[0] = false;
                        } else if ("vfx".equals(kind)) {
                            JSONArray velocity = op.optJSONArray("velocity");
                            applied[0] = velocity != null && NativeBridge.setMcpVfxConfig(
                                (float)op.optDouble("emission_rate"), (float)op.optDouble("lifetime"),
                                (float)op.optDouble("particle_size"), (float)op.optDouble("gravity_y"),
                                op.optInt("maximum_particles"), (float)velocity.optDouble(0),
                                (float)velocity.optDouble(1), (float)velocity.optDouble(2));
                        } else if ("weather".equals(kind)) {
                            applied[0] = NativeBridge.setMcpVolumetricWeather(
                                (float)op.optDouble("density"), (float)op.optDouble("wind_x"),
                                (float)op.optDouble("wind_z"), op.optInt("steps"));
                        }
                    }
                } finally { applyLatch.countDown(); }
            });
            if (!applyLatch.await(5, TimeUnit.SECONDS)) throw new IOException("Editor apply timed out");
            synchronized (mcpPending) { mcpPending.remove(proposalId); }
            if (!applied[0]) throw new IllegalStateException("Editor rejected operation; no change was confirmed");
            JSONObject result = new JSONObject();
            result.put("applied", true);
            result.put("proposal_id", proposalId);
            result.put("undo_available", true);
            return result;
        }
        throw new IllegalArgumentException("Unsupported live editor method");
    }

    @Override protected void onDestroy() {
        stopMcpBridge();
        super.onDestroy();
    }

    private void showScriptConsole() {
        EditText source = new EditText(this);
        source.setTextColor(TEXT);
        source.setHint("help\ncreate_cube\nset_light_intensity 1.5");
        source.setGravity(android.view.Gravity.TOP | android.view.Gravity.START);
        source.setMinLines(5);
        source.setMaxLines(10);
        source.setInputType(android.text.InputType.TYPE_CLASS_TEXT |
            android.text.InputType.TYPE_TEXT_FLAG_MULTI_LINE |
            android.text.InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        source.setText("help");
        new AlertDialog.Builder(this)
            .setTitle("EDITOR SCRIPT CONSOLE")
            .setMessage("One command per line. Execution is bounded to 64 commands per run.")
            .setView(source)
            .setNegativeButton("CANCEL", null)
            .setPositiveButton("RUN", (dialog, which) -> {
                final String script = source.getText().toString();
                if (view == null) return;
                view.queueEvent(() -> {
                    final String result = NativeBridge.runScriptCommand(script);
                    runOnUiThread(() -> new AlertDialog.Builder(this)
                        .setTitle("SCRIPT OUTPUT")
                        .setMessage(result == null ? "No output" : result)
                        .setPositiveButton("CLOSE", null)
                        .show());
                });
            })
            .show();
    }

    private void showConsole() {
        if (view == null) return;
        view.queueEvent(() -> {
            final String name = NativeBridge.getSelectedName();
            final String properties = NativeBridge.getSelectedProperties();
            final String hierarchy = NativeBridge.getSceneHierarchy();
            final String assets = NativeBridge.getAssetList();
            final String logs = NativeBridge.getConsoleLog();
            final float frame = NativeBridge.getTimelineFrame();
            runOnUiThread(() -> {
                int objects = hierarchy == null || hierarchy.isEmpty()
                    ? 0 : hierarchy.split("\n").length;
                int meshAssets = assets == null || assets.isEmpty()
                    ? 0 : assets.split("\n").length;
                String report = "RUNTIME STATUS: " + (name == null ? "Unavailable" : "Ready")
                    + "\nRenderer: OpenGL ES 3"
                    + "\nSelected: " + name
                    + "\nScene nodes: " + objects
                    + "\nMesh assets: " + meshAssets
                    + "\nTimeline frame: " + Math.round(frame)
                    + "\n\nSELECTED OBJECT\n" + properties
                    + "\n\nNATIVE DIAGNOSTICS\n" + logs;
                ScrollView scroll = new ScrollView(this);
                TextView output = label(report, 11, TEXT);
                output.setTypeface(Typeface.MONOSPACE);
                output.setTextIsSelectable(true);
                output.setPadding(dp(12), dp(10), dp(12), dp(10));
                scroll.addView(output, new ScrollView.LayoutParams(-1, -2));
                new AlertDialog.Builder(this)
                    .setTitle("ENGINE CONSOLE")
                    .setView(scroll)
                    .setNeutralButton("CLEAR LOG", (dialog, which) -> {
                        if (view != null)
                            view.queueEvent(() -> NativeBridge.clearConsoleLog());
                        showConsole();
                    })
                    .setPositiveButton("CLOSE", null)
                    .show();
            });
        });
    }

private void showVolumetricWeatherSettings() {
        if (view == null) return;
        view.queueEvent(() -> {
            final String encoded = NativeBridge.getVolumetricWeather();
            runOnUiThread(() -> {
                String[] values = encoded == null ? new String[0] : encoded.split("\\|", -1);
                if (values.length != 4) return;
                String[] labels = {"DENSITY (0–1)", "WIND X (-3–3)",
                    "WIND Z (-3–3)", "RAYMARCH STEPS (0–8)"};
                EditText[] fields = new EditText[4];
                LinearLayout content = new LinearLayout(this);
                content.setOrientation(LinearLayout.VERTICAL);
                content.setPadding(dp(14), dp(8), dp(14), dp(4));
                for (int i=0;i<4;i++) {
                    content.addView(label(labels[i],10,MUTED));
                    EditText field = new EditText(this);
                    field.setSingleLine(true);
                    field.setTextColor(TEXT);
                    field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER |
                        android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL |
                        android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
                    field.setText(values[i]);
                    fields[i]=field;
                    content.addView(field,new LinearLayout.LayoutParams(-1,dp(40)));
                }
                new AlertDialog.Builder(this)
                    .setTitle("GPU VOLUMETRIC WEATHER")
                    .setMessage("Mobile raymarching is capped at 8 steps. Density 0 disables the pass.")
                    .setView(content)
                    .setNegativeButton("CANCEL",null)
                    .setPositiveButton("APPLY",(dialog,which)->{
                        try {
                            final float density=Float.parseFloat(fields[0].getText().toString().trim());
                            final float windX=Float.parseFloat(fields[1].getText().toString().trim());
                            final float windZ=Float.parseFloat(fields[2].getText().toString().trim());
                            final int steps=Integer.parseInt(fields[3].getText().toString().trim());
                            if(view==null) return;
                            view.queueEvent(()->{
                                final boolean ok=NativeBridge.setVolumetricWeather(
                                    density,windX,windZ,steps);
                                runOnUiThread(()->Toast.makeText(this,
                                    ok?"GPU volumetric weather applied":
                                       "Values outside supported limits",
                                    Toast.LENGTH_LONG).show());
                            });
                        } catch(NumberFormatException error) {
                            Toast.makeText(this,"Enter valid numeric values",
                                Toast.LENGTH_SHORT).show();
                        }
                    }).show();
            });
        });
    }

        private void showVfxSettings() {
        if (view == null) return;
        view.queueEvent(() -> {
            final String encoded = NativeBridge.getVfxConfig();
            runOnUiThread(() -> {
                String[] values = encoded == null ? new String[0] : encoded.split("\\|", -1);
                if (values.length != 8) {
                    Toast.makeText(this, "VFX settings are unavailable",
                        Toast.LENGTH_SHORT).show();
                    return;
                }
                String[] labels = {"EMISSION RATE (PARTICLES/SEC)",
                    "PARTICLE LIFETIME (SEC)", "PARTICLE SIZE",
                    "GRAVITY Y", "MAXIMUM PARTICLES",
                    "VELOCITY X", "VELOCITY Y", "VELOCITY Z"};
                EditText[] fields = new EditText[8];
                LinearLayout content = new LinearLayout(this);
                content.setOrientation(LinearLayout.VERTICAL);
                content.setPadding(dp(14), dp(8), dp(14), dp(4));
                for (int i = 0; i < fields.length; i++) {
                    content.addView(label(labels[i], 10, MUTED));
                    EditText input = new EditText(this);
                    input.setSingleLine(true);
                    input.setTextColor(TEXT);
                    input.setInputType(i == 4
                        ? android.text.InputType.TYPE_CLASS_NUMBER |
                            android.text.InputType.TYPE_NUMBER_FLAG_SIGNED
                        : android.text.InputType.TYPE_CLASS_NUMBER |
                            android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL |
                            android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
                    input.setText(values[i]);
                    fields[i] = input;
                    content.addView(input, new LinearLayout.LayoutParams(-1, dp(40)));
                }
                new AlertDialog.Builder(this)
                    .setTitle("PARTICLE EMITTER SETTINGS")
                    .setMessage("Limits: 240 particles/sec, 10 sec lifetime, 256 particles.")
                    .setView(content)
                    .setNegativeButton("CANCEL", null)
                    .setPositiveButton("APPLY", (dialog, which) -> {
                        try {
                            final float rate = Float.parseFloat(fields[0].getText().toString().trim());
                            final float lifetime = Float.parseFloat(fields[1].getText().toString().trim());
                            final float size = Float.parseFloat(fields[2].getText().toString().trim());
                            final float gravity = Float.parseFloat(fields[3].getText().toString().trim());
                            final int maximum = Integer.parseInt(fields[4].getText().toString().trim());
                            final float vx = Float.parseFloat(fields[5].getText().toString().trim());
                            final float vy = Float.parseFloat(fields[6].getText().toString().trim());
                            final float vz = Float.parseFloat(fields[7].getText().toString().trim());
                            if (view == null) return;
                            view.queueEvent(() -> {
                                final boolean applied = NativeBridge.setVfxConfig(
                                    rate, lifetime, size, gravity, maximum, vx, vy, vz);
                                runOnUiThread(() -> Toast.makeText(this,
                                    applied ? "Particle settings applied" :
                                        "Settings are outside supported limits",
                                    Toast.LENGTH_LONG).show());
                            });
                        } catch (NumberFormatException error) {
                            Toast.makeText(this, "Enter valid numeric settings",
                                Toast.LENGTH_SHORT).show();
                        }
                    })
                    .show();
            });
        });
    }

    private void refreshPhysicsStatus() {
        if (view == null) return;
        view.queueEvent(() -> {
            final String encoded = NativeBridge.getPhysicsStatus();
            runOnUiThread(() -> updatePhysicsStatus(encoded));
        });
    }

    private void updatePhysicsStatus(String encoded) {
        if (encoded == null) return;
        String[] values = encoded.split("\\|", -1);
        if (values.length != 3) return;
        physicsRunning = values[0].equals("RUNNING");
        if (physicsToggleButton != null)
            physicsToggleButton.setText(physicsRunning ? "PAUSE PHYSICS" : "START PHYSICS");
        if (physicsStatusLabel != null)
            physicsStatusLabel.setText(values[0] + " • " + values[1] +
                " BODIES • " + values[2] + " COLLISIONS");
    }

private void showProceduralMeshDialog() {
        EditText prompt = new EditText(this);
        prompt.setTextColor(TEXT);
        prompt.setHintTextColor(MUTED);
        prompt.setHint("low-poly tree, rock, crystal, barrel, building or humanoid character");
        prompt.setText("low-poly crystal");
        new AlertDialog.Builder(this)
            .setTitle("PROCEDURAL MESH GENERATOR")
            .setMessage("Creates editable geometry locally and adds it to the current scene.")
            .setView(prompt)
            .setNegativeButton("CANCEL", null)
            .setPositiveButton("GENERATE", (dialog, which) -> {
                final String request = prompt.getText().toString().trim();
                if (request.isEmpty() || view == null) return;
                view.queueEvent(() -> {
                    final boolean created = NativeBridge.generateProceduralMesh(request);
                    refreshPropertiesOnGlThread();
                    refreshStatusOnGlThread();
                    runOnUiThread(() -> Toast.makeText(this,
                        created ? "Procedural mesh added to scene" :
                            "Unsupported prompt or mesh generation failed",
                        Toast.LENGTH_LONG).show());
                });
            }).show();
    }

    private void showProceduralTextureDialog() {
        EditText prompt = new EditText(this);
        prompt.setTextColor(TEXT);
        prompt.setHintTextColor(MUTED);
        prompt.setHint("weathered blue stone, bark, foliage, gold metal, ice…");
        prompt.setText("weathered blue stone");
        new AlertDialog.Builder(this)
            .setTitle("PROCEDURAL TEXTURE GENERATOR")
            .setMessage("Creates a 128×128 RGB PPM texture locally, then lets you save it.")
            .setView(prompt)
            .setNegativeButton("CANCEL", null)
            .setPositiveButton("GENERATE", (dialog, which) -> {
                final String request = prompt.getText().toString().trim();
                if (request.isEmpty() || view == null) return;
                view.queueEvent(() -> {
                    final byte[] bytes = NativeBridge.generateProceduralTexture(request);
                    runOnUiThread(() -> {
                        if (bytes == null || bytes.length == 0) {
                            Toast.makeText(this, "Texture generation failed",
                                Toast.LENGTH_LONG).show();
                            return;
                        }
                        pendingTextureExport = bytes;
                        Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT);
                        intent.addCategory(Intent.CATEGORY_OPENABLE);
                        intent.setType("application/octet-stream");
                        intent.putExtra(Intent.EXTRA_TITLE, "CINEMATIC_Texture.ppm");
                        startActivityForResult(intent, REQUEST_EXPORT_TEXTURE);
                    });
                });
            }).show();
    }

    private void writeTextureExport(Uri destination) {
        final byte[] bytes = pendingTextureExport;
        pendingTextureExport = null;
        if (bytes == null) return;
        new Thread(() -> {
            try (OutputStream output = getContentResolver().openOutputStream(destination)) {
                if (output == null) throw new IOException("Could not open texture destination");
                output.write(bytes);
                runOnUiThread(() -> Toast.makeText(this,
                    "Procedural texture exported", Toast.LENGTH_LONG).show());
            } catch (IOException error) {
                runOnUiThread(() -> Toast.makeText(this,
                    "Texture export failed: " + error.getMessage(),
                    Toast.LENGTH_LONG).show());
            }
        }, "CINEMATIC-texture-export").start();
    }

        private void showSceneGeneratorDialog() {
        LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);
        content.setPadding(dp(14), dp(8), dp(14), dp(4));
        content.addView(label("SCENE DESCRIPTION", 10, MUTED));
        EditText description = new EditText(this);
        description.setSingleLine(true);
        description.setTextColor(TEXT);
        description.setHint("forest, city, space, village, or custom objects");
        description.setText("forest environment");
        content.addView(description, new LinearLayout.LayoutParams(-1, dp(42)));

        content.addView(label("LAYOUT OBJECT COUNT (1–32)", 10, MUTED));
        EditText countInput = new EditText(this);
        countInput.setSingleLine(true);
        countInput.setTextColor(TEXT);
        countInput.setText("12");
        countInput.setInputType(android.text.InputType.TYPE_CLASS_NUMBER);
        content.addView(countInput, new LinearLayout.LayoutParams(-1, dp(40)));

        content.addView(label("OBJECT SPACING (0.5–10)", 10, MUTED));
        EditText spacingInput = new EditText(this);
        spacingInput.setSingleLine(true);
        spacingInput.setTextColor(TEXT);
        spacingInput.setText("3");
        spacingInput.setInputType(android.text.InputType.TYPE_CLASS_NUMBER |
            android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL);
        content.addView(spacingInput, new LinearLayout.LayoutParams(-1, dp(40)));

        new AlertDialog.Builder(this)
            .setTitle("PROCEDURAL SCENE GENERATOR")
            .setMessage("Creates a deterministic scene layout with primitive geometry. Forest, city, space and village prompts select different object styles.")
            .setView(content)
            .setNegativeButton("CANCEL", null)
            .setPositiveButton("GENERATE", (dialog, which) -> {
                final String prompt = description.getText().toString().trim();
                try {
                    final int count = Integer.parseInt(countInput.getText().toString().trim());
                    final float spacing = Float.parseFloat(spacingInput.getText().toString().trim());
                    if (prompt.isEmpty() || prompt.length() > 256 ||
                        count < 1 || count > 32 || !Float.isFinite(spacing) ||
                        spacing < 0.5f || spacing > 10.0f) {
                        Toast.makeText(this, "Scene generator settings are outside supported limits",
                            Toast.LENGTH_LONG).show();
                        return;
                    }
                    if (view == null) return;
                    view.queueEvent(() -> {
                        final boolean created = NativeBridge.createGeneratedScene(
                            prompt, count, spacing);
                        refreshStatusOnGlThread();
                        refreshPropertiesOnGlThread();
                        runOnUiThread(() -> Toast.makeText(this,
                            created ? "Scene layout generated" : "Scene generation failed",
                            Toast.LENGTH_LONG).show());
                    });
                } catch (NumberFormatException error) {
                    Toast.makeText(this, "Enter valid scene generator settings",
                        Toast.LENGTH_SHORT).show();
                }
            })
            .show();
    }

    private void showEnvironmentSettings() {
        LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);
        content.setPadding(dp(14), dp(8), dp(14), dp(4));
        String[] labels = {"GRID RESOLUTION (8–128)", "GRID SPACING (0.1–5)",
            "HEIGHT AMPLITUDE (0–20)", "NOISE FREQUENCY (0.01–2)", "RANDOM SEED"};
        String[] defaults = {"25", "0.5", "1.4", "0.16", "17"};
        EditText[] fields = new EditText[defaults.length];
        for (int i = 0; i < fields.length; i++) {
            content.addView(label(labels[i], 10, MUTED));
            EditText input = new EditText(this);
            input.setSingleLine(true);
            input.setTextColor(TEXT);
            input.setText(defaults[i]);
            input.setInputType(i == 0 || i == 4
                ? android.text.InputType.TYPE_CLASS_NUMBER
                : android.text.InputType.TYPE_CLASS_NUMBER |
                    android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL);
            fields[i] = input;
            content.addView(input, new LinearLayout.LayoutParams(-1, dp(40)));
        }
        new AlertDialog.Builder(this)
            .setTitle("PROCEDURAL TERRAIN")
            .setMessage("Generate a deterministic terrain mesh. Higher resolution creates more geometry.")
            .setView(content)
            .setNegativeButton("CANCEL", null)
            .setPositiveButton("GENERATE", (dialog, which) -> {
                try {
                    final int resolution = Integer.parseInt(fields[0].getText().toString().trim());
                    final float spacing = Float.parseFloat(fields[1].getText().toString().trim());
                    final float amplitude = Float.parseFloat(fields[2].getText().toString().trim());
                    final float frequency = Float.parseFloat(fields[3].getText().toString().trim());
                    final int seed = Integer.parseInt(fields[4].getText().toString().trim());
                    if (resolution < 8 || resolution > 128 || seed < 0 ||
                        !Float.isFinite(spacing) || spacing < 0.1f || spacing > 5.0f ||
                        !Float.isFinite(amplitude) || amplitude < 0.0f || amplitude > 20.0f ||
                        !Float.isFinite(frequency) || frequency < 0.01f || frequency > 2.0f) {
                        Toast.makeText(this, "Terrain settings are outside supported limits",
                            Toast.LENGTH_LONG).show();
                        return;
                    }
                    if (view == null) return;
                    view.queueEvent(() -> {
                        final boolean created = NativeBridge.createEnvironmentConfigured(
                            resolution, spacing, amplitude, frequency, seed);
                        refreshStatusOnGlThread();
                        refreshPropertiesOnGlThread();
                        runOnUiThread(() -> Toast.makeText(this,
                            created ? "Procedural terrain generated" :
                                "Terrain generation failed",
                            Toast.LENGTH_LONG).show());
                    });
                } catch (NumberFormatException error) {
                    Toast.makeText(this, "Enter valid terrain settings",
                        Toast.LENGTH_SHORT).show();
                }
            })
            .show();
    }

    private void showProjectSettings() {
        LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);
        content.setPadding(dp(14), dp(8), dp(14), dp(8));
        TextView location = label(
            "Project storage\n" + getFilesDir().getAbsolutePath() +
            "/CINEMATIC_Project", 12, TEXT);
        location.setPadding(0, dp(8), 0, dp(12));
        content.addView(location);
        TextView format = label("Native project package • scene, mesh and material data",
            11, MUTED);
        format.setPadding(0, 0, 0, dp(12));
        content.addView(format);
        Button save = actionButton("SAVE CURRENT PROJECT", true);
        save.setOnClickListener(v -> saveProject());
        content.addView(save);
        Button load = actionButton("LOAD SAVED PROJECT", false);
        load.setOnClickListener(v -> loadProject());
        content.addView(load);
        Button importZip = actionButton("IMPORT PROJECT ZIP", false);
        importZip.setOnClickListener(v -> startProjectImport());
        content.addView(importZip);
        new AlertDialog.Builder(this)
            .setTitle("PROJECT SETTINGS")
            .setView(content)
            .setPositiveButton("CLOSE", null)
            .show();
    }

    private void showAssetBrowser() {
        if (view == null) return;
        view.queueEvent(() -> {
            final String assets = NativeBridge.getAssetList();
            runOnUiThread(() -> {
                LinearLayout content = new LinearLayout(this);
                content.setOrientation(LinearLayout.VERTICAL);
                content.setPadding(dp(12), dp(6), dp(12), dp(4));

                EditText search = new EditText(this);
                search.setSingleLine(true);
                search.setTextColor(TEXT);
                search.setHint("Search asset name or ID");
                content.addView(search, new LinearLayout.LayoutParams(-1, dp(44)));

                TextView list = label("", 11, TEXT);
                list.setGravity(Gravity.TOP | Gravity.LEFT);
                list.setPadding(dp(5), dp(8), dp(5), dp(8));
                android.widget.ScrollView scroll = new android.widget.ScrollView(this);
                scroll.addView(list);
                content.addView(scroll, new LinearLayout.LayoutParams(-1, dp(155)));

                final String[] rows = assets == null || assets.isEmpty()
                    ? new String[0] : assets.split("\\n");
                final Runnable refresh = () -> {
                    String query = search.getText().toString().trim()
                        .toLowerCase(java.util.Locale.ROOT);
                    StringBuilder output = new StringBuilder();
                    int shown = 0;
                    for (String row : rows) {
                        String[] fields = row.split("\\|", 4);
                        if (fields.length != 4) continue;
                        String searchable = (fields[0] + " " + fields[1])
                            .toLowerCase(java.util.Locale.ROOT);
                        if (!query.isEmpty() && !searchable.contains(query)) continue;
                        output.append(fields[1]).append("\n")
                            .append("ID ").append(fields[0])
                            .append("  •  ").append(fields[2]).append(" vertices")
                            .append("  •  ").append(fields[3]).append(" faces\n\n");
                        shown++;
                    }
                    if (shown == 0) {
                        output.append(query.isEmpty()
                            ? "No mesh assets in this project."
                            : "No assets match “" + query + "”.");
                    } else {
                        output.append(shown).append(" asset")
                            .append(shown == 1 ? "" : "s").append(" shown");
                    }
                    list.setText(output.toString());
                };
                search.addTextChangedListener(new android.text.TextWatcher() {
                    @Override public void beforeTextChanged(
                        CharSequence text, int start, int count, int after) {}
                    @Override public void onTextChanged(
                        CharSequence text, int start, int before, int count) {
                        refresh.run();
                    }
                    @Override public void afterTextChanged(
                        android.text.Editable editable) {}
                });
                refresh.run();

                new AlertDialog.Builder(this)
                    .setTitle("PROJECT ASSETS")
                    .setView(content)
                    .setNegativeButton("EXPORT SELECTED OBJ", (dialog, which) -> startObjExport())
                    .setNeutralButton("IMPORT OBJ", (dialog, which) -> startObjImport())
                    .setPositiveButton("CLOSE", null)
                    .show();
            });
        });
    }

    private void startObjExport() {
        if (view == null) return;
        view.queueEvent(() -> {
            final String obj = NativeBridge.exportSelectedObj();
            final String name = NativeBridge.getSelectedName();
            runOnUiThread(() -> {
                if (obj == null || obj.isEmpty()) {
                    Toast.makeText(this, "Select a mesh before exporting OBJ",
                        Toast.LENGTH_SHORT).show();
                    return;
                }
                pendingObjExport = obj;
                Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT);
                intent.addCategory(Intent.CATEGORY_OPENABLE);
                intent.setType("model/obj");
                String safeName = name == null ? "CINEMATIC_Mesh" :
                    name.replaceAll("[^A-Za-z0-9._-]", "_");
                intent.putExtra(Intent.EXTRA_TITLE, safeName + ".obj");
                startActivityForResult(intent, REQUEST_EXPORT_OBJ);
            });
        });
    }

    private void startStlExport() {
        if (view == null) return;
        view.queueEvent(() -> {
            final byte[] bytes = NativeBridge.exportSelectedStl();
            final String name = NativeBridge.getSelectedName();
            runOnUiThread(() -> {
                if (bytes == null || bytes.length == 0) {
                    Toast.makeText(this, "Select a mesh before exporting STL",
                        Toast.LENGTH_SHORT).show();
                    return;
                }
                pendingStlExport = bytes;
                Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT);
                intent.addCategory(Intent.CATEGORY_OPENABLE);
                intent.setType("model/stl");
                String safeName = name == null ? "CINEMATIC_Mesh" :
                    name.replaceAll("[^A-Za-z0-9._-]", "_");
                intent.putExtra(Intent.EXTRA_TITLE, safeName + ".stl");
                startActivityForResult(intent, REQUEST_EXPORT_STL);
            });
        });
    }

    private void writeStlExport(Uri destination) {
        final byte[] contents = pendingStlExport;
        pendingStlExport = null;
        if (contents == null) return;
        new Thread(() -> {
            try (OutputStream output = getContentResolver().openOutputStream(destination)) {
                if (output == null) throw new IOException("Could not open export destination");
                output.write(contents);
                output.flush();
                runOnUiThread(() -> Toast.makeText(this,
                    "STL mesh exported successfully", Toast.LENGTH_LONG).show());
            } catch (IOException error) {
                runOnUiThread(() -> Toast.makeText(this,
                    "STL export failed: " + error.getMessage(),
                    Toast.LENGTH_LONG).show());
            }
        }, "CINEMATIC-STL-export").start();
    }

    private void writeObjExport(Uri destination) {
        final String contents = pendingObjExport;
        pendingObjExport = null;
        if (contents == null) return;
        new Thread(() -> {
            try (OutputStream output = getContentResolver().openOutputStream(destination);
                 OutputStreamWriter writer = output == null ? null :
                    new OutputStreamWriter(output, java.nio.charset.StandardCharsets.UTF_8)) {
                if (writer == null) throw new IOException("Could not open export destination");
                writer.write(contents);
                writer.flush();
                runOnUiThread(() -> Toast.makeText(this,
                    "OBJ mesh exported successfully", Toast.LENGTH_LONG).show());
            } catch (IOException error) {
                runOnUiThread(() -> Toast.makeText(this,
                    "OBJ export failed: " + error.getMessage(),
                    Toast.LENGTH_LONG).show());
            }
        }, "CINEMATIC-OBJ-export").start();
    }

    private void startObjImport() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("*/*");
        intent.putExtra(Intent.EXTRA_MIME_TYPES,
            new String[]{"model/obj", "model/stl", "text/plain", "application/octet-stream"});
        startActivityForResult(intent, REQUEST_IMPORT_OBJ);
    }

    private void importObjFromUri(Uri source) {
        String path = source.getLastPathSegment();
        if (path != null && path.toLowerCase(java.util.Locale.ROOT).endsWith(".stl")) {
            importStlFromUri(source);
            return;
        }
        new Thread(() -> {
            String contents;
            String name = source.getLastPathSegment();
            if (name == null || name.trim().isEmpty()) name = "Imported OBJ";
            try (InputStream input = getContentResolver().openInputStream(source);
                 ByteArrayOutputStream output = new ByteArrayOutputStream()) {
                if (input == null) throw new IOException("Could not open selected file");
                byte[] buffer = new byte[8192];
                int count;
                while ((count = input.read(buffer)) != -1) {
                    if (output.size() + count > MAX_OBJ_BYTES)
                        throw new IOException("OBJ file exceeds the 32 MiB import limit");
                    output.write(buffer, 0, count);
                }
                contents = new String(output.toByteArray(),
                    java.nio.charset.StandardCharsets.UTF_8);
            } catch (IOException error) {
                runOnUiThread(() -> Toast.makeText(this,
                    "OBJ import failed: " + error.getMessage(),
                    Toast.LENGTH_LONG).show());
                return;
            }
            final String assetName = name;
            if (view == null) return;
            view.queueEvent(() -> {
                final boolean imported = NativeBridge.importObjMesh(assetName, contents);
                refreshStatusOnGlThread();
                refreshPropertiesOnGlThread();
                runOnUiThread(() -> Toast.makeText(this,
                    imported ? "OBJ mesh imported" : "OBJ file contains no valid mesh",
                    Toast.LENGTH_LONG).show());
            });
        }, "CINEMATIC-OBJ-import").start();
    }

    private void importStlFromUri(Uri source) {
        new Thread(() -> {
            byte[] contents;
            String name = source.getLastPathSegment();
            if (name == null || name.trim().isEmpty()) name = "Imported STL";
            try (InputStream input = getContentResolver().openInputStream(source);
                 ByteArrayOutputStream output = new ByteArrayOutputStream()) {
                if (input == null) throw new IOException("Could not open selected file");
                byte[] buffer = new byte[8192];
                int count;
                while ((count = input.read(buffer)) != -1) {
                    if (output.size() + count > MAX_STL_BYTES)
                        throw new IOException("STL file exceeds the 64 MiB import limit");
                    output.write(buffer, 0, count);
                }
                contents = output.toByteArray();
            } catch (IOException error) {
                runOnUiThread(() -> Toast.makeText(this,
                    "STL import failed: " + error.getMessage(),
                    Toast.LENGTH_LONG).show());
                return;
            }
            final String assetName = name;
            if (view == null) return;
            view.queueEvent(() -> {
                final boolean imported = NativeBridge.importStlMesh(assetName, contents);
                refreshStatusOnGlThread();
                refreshPropertiesOnGlThread();
                runOnUiThread(() -> Toast.makeText(this,
                    imported ? "STL mesh imported" : "STL file contains no valid mesh",
                    Toast.LENGTH_LONG).show());
            });
        }, "CINEMATIC-STL-import").start();
    }

    private void loadProject() {
        if (view == null) return;
        final String directory = getFilesDir().getAbsolutePath() + "/CINEMATIC_Project";
        view.queueEvent(() -> {
            final boolean loaded = NativeBridge.loadProject(directory);
            refreshStatusOnGlThread();
            refreshPropertiesOnGlThread();
            runOnUiThread(() -> {
                if (loaded && vfxToggleButton != null)
                    vfxToggleButton.setText("START PARTICLES");
                if (loaded) refreshPhysicsStatus();
                Toast.makeText(this,
                    loaded ? "Project loaded successfully" : "Project load failed",
                    Toast.LENGTH_SHORT).show();
            });
        });
    }

    private static final class LimitedInputStream extends java.io.FilterInputStream {
        private final long maximum;
        private long consumed;

        LimitedInputStream(InputStream input, long maximum) {
            super(input);
            this.maximum = maximum;
        }

        private void account(long count) throws IOException {
            if (count > 0) {
                consumed += count;
                if (consumed > maximum)
                    throw new IOException("Compressed project exceeds 128 MiB");
            }
        }

        @Override public int read() throws IOException {
            int value = super.read();
            if (value != -1) account(1);
            return value;
        }

        @Override public int read(byte[] buffer, int offset, int length)
                throws IOException {
            int count = super.read(buffer, offset, length);
            account(count);
            return count;
        }
    }

    private void startProjectImport() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("application/zip");
        intent.putExtra(Intent.EXTRA_MIME_TYPES,
            new String[]{"application/zip", "application/x-zip-compressed"});
        startActivityForResult(intent, REQUEST_IMPORT_PROJECT);
    }

    private void importProjectZip(Uri source) {
        new Thread(() -> {
            File staging = new File(getFilesDir(), "CINEMATIC_Project_Import_Staging");
            File project = new File(getFilesDir(), "CINEMATIC_Project");
            try {
                deleteDirectory(staging);
                if (!staging.mkdirs() && !staging.isDirectory())
                    throw new IOException("Could not create project staging directory");
                long expanded = 0;
                int entries = 0;
                Set<String> paths = new HashSet<>();
                try (InputStream raw = getContentResolver().openInputStream(source)) {
                    if (raw == null) throw new IOException("Could not open project archive");
                    try (ZipInputStream zip = new ZipInputStream(
                            new LimitedInputStream(raw, MAX_PROJECT_ZIP_BYTES))) {
                    byte[] buffer = new byte[8192];
                    ZipEntry entry;
                    while ((entry = zip.getNextEntry()) != null) {
                        if (++entries > 10000)
                            throw new IOException("Project archive contains too many entries");
                        String name = entry.getName();
                        if (name == null || name.isEmpty() || name.startsWith("/") ||
                            name.startsWith("\\") || name.contains("\\") ||
                            name.contains(":"))
                            throw new IOException("Unsafe project archive path");
                        String[] parts = name.split("/");
                        for (String part : parts) {
                            if (part.equals("..") || part.equals("."))
                                throw new IOException("Unsafe project archive path");
                        }
                        File target = new File(staging, name);
                        String rootPath = staging.getCanonicalPath() + File.separator;
                        String canonicalPath = target.getCanonicalPath();
                        if (!canonicalPath.startsWith(rootPath))
                            throw new IOException("Project archive path escapes staging directory");
                        if (!paths.add(canonicalPath))
                            throw new IOException("Duplicate project archive entry");
                        if (entry.isDirectory()) {
                            if (!target.mkdirs() && !target.isDirectory())
                                throw new IOException("Could not create project directory");
                        } else {
                            File parent = target.getParentFile();
                            if (parent == null || (!parent.mkdirs() && !parent.isDirectory()))
                                throw new IOException("Could not create project asset directory");
                            try (OutputStream output = new java.io.FileOutputStream(target)) {
                                int count;
                                while ((count = zip.read(buffer)) != -1) {
                                    expanded += count;
                                    if (expanded > MAX_PROJECT_EXPANDED_BYTES)
                                        throw new IOException("Expanded project exceeds 256 MiB");
                                    output.write(buffer, 0, count);
                                }
                            }
                        }
                        zip.closeEntry();
                    }
                    }
                }
                File root = staging;
                if (!new File(root, "project.meta").isFile()) {
                    File candidate = null;
                    File[] children = staging.listFiles(File::isDirectory);
                    if (children != null) {
                        for (File child : children) {
                            if (!new File(child, "project.meta").isFile()) continue;
                            if (candidate != null)
                                throw new IOException("Archive contains multiple project roots");
                            candidate = child;
                        }
                    }
                    if (candidate != null) root = candidate;
                }
                if (!new File(root, "project.meta").isFile() ||
                    !new File(root, "scene/main.scene").isFile() ||
                    !new File(root, "materials/materials.dat").isFile() ||
                    !new File(root, "lighting/lighting.dat").isFile() ||
                    !new File(root, "animation/skeletons.dat").isFile() ||
                    !new File(root, "animation/clips.dat").isFile() ||
                    !new File(root, "assets/meshes").isDirectory())
                    throw new IOException("Archive is not a complete CINEMATIC project");
                final String importedPath = root.getAbsolutePath();
                if (view == null) throw new IOException("Editor is not available");
                view.queueEvent(() -> {
                    final boolean loaded = NativeBridge.loadProject(importedPath);
                    final boolean saved = loaded && NativeBridge.saveProject(
                        project.getAbsolutePath());
                    refreshStatusOnGlThread();
                    refreshPropertiesOnGlThread();
                    runOnUiThread(() -> Toast.makeText(this,
                        saved ? "Project imported successfully" :
                            loaded ? "Project loaded but could not be saved" :
                                "Project archive could not be loaded",
                        Toast.LENGTH_LONG).show());
                    new Thread(() -> deleteDirectory(staging),
                        "CINEMATIC-project-cleanup").start();
                });
            } catch (IOException error) {
                deleteDirectory(staging);
                runOnUiThread(() -> Toast.makeText(this,
                    "Project import failed: " + error.getMessage(),
                    Toast.LENGTH_LONG).show());
            }
        }, "CINEMATIC-project-import").start();
    }

    private void deleteDirectory(File directory) {
        if (directory == null || !directory.exists()) return;
        File[] children = directory.listFiles();
        if (children != null) {
            for (File child : children) {
                if (child.isDirectory()) deleteDirectory(child);
                else child.delete();
            }
        }
        directory.delete();
    }

    private void startProjectExport() {
        Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("application/zip");
        intent.putExtra(Intent.EXTRA_TITLE, "CINEMATIC_Project.zip");
        startActivityForResult(intent, REQUEST_EXPORT_PROJECT);
    }

    @Override protected void onActivityResult(
        int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (resultCode != RESULT_OK || data == null || data.getData() == null)
            return;

        if (requestCode == REQUEST_IMPORT_OBJ) {
            importObjFromUri(data.getData());
            return;
        }
        if (requestCode == REQUEST_EXPORT_OBJ) {
            writeObjExport(data.getData());
            return;
        }
        if (requestCode == REQUEST_EXPORT_STL) {
            writeStlExport(data.getData());
            return;
        }
        if (requestCode == REQUEST_IMPORT_PROJECT) {
            importProjectZip(data.getData());
            return;
        }
        if (requestCode != REQUEST_EXPORT_PROJECT) return;

        final Uri destination = data.getData();
        if (view == null) return;
        view.queueEvent(() -> {
            final boolean saved = NativeBridge.saveProject(
                getFilesDir().getAbsolutePath() + "/CINEMATIC_Project");
            runOnUiThread(() -> {
                if (vfxToggleButton != null)
                    vfxToggleButton.setText("START PARTICLES");
                if (!saved) {
                    Toast.makeText(this, "Project preparation failed",
                        Toast.LENGTH_LONG).show();
                    return;
                }
                new Thread(() -> writeProjectZip(destination),
                    "CINEMATIC-project-export").start();
            });
        });
    }

    private void writeProjectZip(Uri destination) {
        File root = new File(getFilesDir(), "CINEMATIC_Project");
        try (OutputStream output = getContentResolver().openOutputStream(destination);
             ZipOutputStream zip = output == null ? null : new ZipOutputStream(output)) {
            if (zip == null) throw new IOException("Could not open export destination");
            addDirectoryToZip(root, root, zip);
            zip.finish();
            runOnUiThread(() -> Toast.makeText(this,
                "Project ZIP exported successfully", Toast.LENGTH_LONG).show());
        } catch (IOException error) {
            runOnUiThread(() -> Toast.makeText(this,
                "Project export failed: " + error.getMessage(),
                Toast.LENGTH_LONG).show());
        }
    }

    private void addDirectoryToZip(
        File root, File current, ZipOutputStream zip) throws IOException {
        File[] children = current.listFiles();
        if (children == null) throw new IOException("Could not read project data");
        for (File child : children) {
            if (child.isDirectory()) {
                addDirectoryToZip(root, child, zip);
                continue;
            }
            String rootPath = root.getAbsolutePath();
            String entryName = child.getAbsolutePath()
                .substring(rootPath.length() + 1)
                .replace(File.separatorChar, '/');
            zip.putNextEntry(new ZipEntry(entryName));
            try (FileInputStream input = new FileInputStream(child)) {
                byte[] buffer = new byte[8192];
                int count;
                while ((count = input.read(buffer)) != -1)
                    zip.write(buffer, 0, count);
            }
            zip.closeEntry();
        }
    }

    private void saveProject() {
        if (view == null) return;
        final String directory = getFilesDir().getAbsolutePath() + "/CINEMATIC_Project";
        view.queueEvent(() -> {
            final boolean saved = NativeBridge.saveProject(directory);
            runOnUiThread(() -> {
                if (vfxToggleButton != null)
                    vfxToggleButton.setText("START PARTICLES");
                Toast.makeText(this,
                    saved ? "Project saved successfully" : "Project save failed",
                    Toast.LENGTH_SHORT).show();
            });
        });
    }

    private void createPrimitive(int type) {
        runNative(() -> NativeBridge.createPrimitive(type));
    }

    private void seekFrame(int delta) {
        view.queueEvent(() -> {
            NativeBridge.seekTimeline(Math.max(0, NativeBridge.getTimelineFrame() + delta));
            refreshTimeline();
        });
    }

    private void runNative(NativeAction action) {
        if (view == null) return;
        view.queueEvent(() -> {
            action.run();
            refreshStatusOnGlThread();
            refreshPropertiesOnGlThread();
        });
    }

    private void refreshStatusOnGlThread() {
        final String name = NativeBridge.getSelectedName();
        runOnUiThread(() -> {
            if (status != null) status.setText("Selected: " + name + "  |  " +
                new String[]{"MOVE", "ROTATE", "SCALE", "SELECT", "MESH"}[mode]);
        });
    }

    private void showGroupTransformDialog() {
        LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);
        content.setPadding(dp(10), dp(6), dp(10), dp(4));
        String[] groups = {"TRANSLATION", "ROTATION (DEGREES)", "SCALE FACTOR"};
        String[][] defaults = {
            {"0", "0", "0"},
            {"0", "0", "0"},
            {"1", "1", "1"}
        };
        EditText[][] fields = new EditText[3][3];
        for (int group = 0; group < 3; group++) {
            content.addView(label(groups[group], 10, MUTED));
            LinearLayout row = new LinearLayout(this);
            row.setOrientation(LinearLayout.HORIZONTAL);
            for (int axis = 0; axis < 3; axis++) {
                EditText input = new EditText(this);
                input.setSingleLine(true);
                input.setTextColor(TEXT);
                input.setText(defaults[group][axis]);
                input.setHint(new String[]{"X", "Y", "Z"}[axis]);
                input.setTextSize(11);
                input.setInputType(android.text.InputType.TYPE_CLASS_NUMBER |
                    android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL |
                    android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
                fields[group][axis] = input;
                LinearLayout.LayoutParams params =
                    new LinearLayout.LayoutParams(0, dp(38), 1);
                params.setMargins(dp(2), 0, dp(2), dp(2));
                row.addView(input, params);
            }
            content.addView(row);
        }

        content.addView(label("PIVOT", 10, MUTED));
        android.widget.RadioGroup pivot = new android.widget.RadioGroup(this);
        pivot.setOrientation(android.widget.RadioGroup.HORIZONTAL);
        String[] pivotLabels = {"ACTIVE", "MEDIAN", "WORLD"};
        for (int i = 0; i < pivotLabels.length; i++) {
            android.widget.RadioButton option = new android.widget.RadioButton(this);
            option.setId(101 + i);
            option.setText(pivotLabels[i]);
            option.setTextSize(9);
            option.setTextColor(TEXT);
            pivot.addView(option, new android.widget.RadioGroup.LayoutParams(
                0, dp(34), 1));
        }
        pivot.check(102);
        content.addView(pivot);

        android.widget.ScrollView scroll = new android.widget.ScrollView(this);
        scroll.addView(content);
        new AlertDialog.Builder(this)
            .setTitle("GROUP TRANSFORM")
            .setMessage("Apply one transform to all selected scene objects. Rotation values are degrees.")
            .setView(scroll)
            .setNegativeButton("CANCEL", null)
            .setPositiveButton("APPLY", (dialog, which) -> {
                try {
                    final float tx = Float.parseFloat(fields[0][0].getText().toString().trim());
                    final float ty = Float.parseFloat(fields[0][1].getText().toString().trim());
                    final float tz = Float.parseFloat(fields[0][2].getText().toString().trim());
                    final float rx = (float)Math.toRadians(Float.parseFloat(
                        fields[1][0].getText().toString().trim()));
                    final float ry = (float)Math.toRadians(Float.parseFloat(
                        fields[1][1].getText().toString().trim()));
                    final float rz = (float)Math.toRadians(Float.parseFloat(
                        fields[1][2].getText().toString().trim()));
                    final float sx = Float.parseFloat(fields[2][0].getText().toString().trim());
                    final float sy = Float.parseFloat(fields[2][1].getText().toString().trim());
                    final float sz = Float.parseFloat(fields[2][2].getText().toString().trim());
                    if (!Float.isFinite(tx) || !Float.isFinite(ty) || !Float.isFinite(tz) ||
                        !Float.isFinite(rx) || !Float.isFinite(ry) || !Float.isFinite(rz) ||
                        !Float.isFinite(sx) || !Float.isFinite(sy) || !Float.isFinite(sz) ||
                        sx == 0.0f || sy == 0.0f || sz == 0.0f) {
                        Toast.makeText(this, "Enter finite transform values and non-zero scale factors",
                            Toast.LENGTH_LONG).show();
                        return;
                    }
                    final int pivotMode = pivot.getCheckedRadioButtonId() - 101;
                    if (view == null) return;
                    view.queueEvent(() -> {
                        final boolean applied = NativeBridge.applyGroupTransform(
                            pivotMode, tx, ty, tz, rx, ry, rz, sx, sy, sz);
                        refreshStatusOnGlThread();
                        refreshPropertiesOnGlThread();
                        runOnUiThread(() -> Toast.makeText(this,
                            applied ? "Group transform applied" :
                                "Select scene objects before applying a group transform",
                            Toast.LENGTH_LONG).show());
                    });
                } catch (NumberFormatException error) {
                    Toast.makeText(this, "Enter valid group transform values",
                        Toast.LENGTH_SHORT).show();
                }
            })
            .show();
    }

    private void showHierarchyContextMenu(View anchor, long entityId,
                                          String currentName) {
        PopupMenu popup = new PopupMenu(this, anchor);
        popup.getMenu().add("Rename");
        popup.getMenu().add("Duplicate");
        popup.getMenu().add("Reparent");
        popup.getMenu().add("Ungroup");
        popup.getMenu().add("Delete");
        popup.setOnMenuItemClickListener(item -> {
            String action = item.getTitle().toString();
            if (action.equals("Rename")) {
                EditText nameInput = new EditText(this);
                nameInput.setSingleLine(true);
                nameInput.setText(currentName);
                nameInput.setSelection(nameInput.length());
                new AlertDialog.Builder(this)
                    .setTitle("RENAME SCENE OBJECT")
                    .setView(nameInput)
                    .setNegativeButton("CANCEL", null)
                    .setPositiveButton("RENAME", (dialog, which) -> {
                        String newName = nameInput.getText().toString().trim();
                        if (newName.isEmpty()) {
                            Toast.makeText(this, "Name cannot be empty",
                                Toast.LENGTH_SHORT).show();
                            return;
                        }
                        if (view == null) return;
                        view.queueEvent(() -> {
                            final boolean renamed =
                                NativeBridge.renameSceneEntity(entityId, newName);
                            refreshPropertiesOnGlThread();
                            if (!renamed) runOnUiThread(() ->
                                Toast.makeText(this, "Rename failed",
                                    Toast.LENGTH_SHORT).show());
                        });
                    })
                    .show();
            } else if (action.equals("Duplicate")) {
                if (view != null) view.queueEvent(() -> {
                    final long duplicate = NativeBridge.duplicateSceneEntity(entityId);
                    refreshStatusOnGlThread();
                    refreshPropertiesOnGlThread();
                    if (duplicate == 0) runOnUiThread(() ->
                        Toast.makeText(this, "Duplicate failed",
                            Toast.LENGTH_SHORT).show());
                });
            } else if (action.equals("Reparent")) {
                showReparentDialog(entityId);
            } else if (action.equals("Ungroup")) {
                if (view != null) view.queueEvent(() -> {
                    final boolean ungrouped = NativeBridge.ungroupSceneEntity(entityId);
                    runOnUiThread(() -> multiSelectedEntities.clear());
                    refreshStatusOnGlThread();
                    refreshPropertiesOnGlThread();
                    if (!ungrouped) runOnUiThread(() ->
                        Toast.makeText(this,
                            "Ungroup failed; select a group with children",
                            Toast.LENGTH_LONG).show());
                });
            } else if (action.equals("Delete")) {
                new AlertDialog.Builder(this)
                    .setTitle("DELETE SCENE OBJECT")
                    .setMessage("Delete " + currentName + " from this scene?")
                    .setNegativeButton("CANCEL", null)
                    .setPositiveButton("DELETE", (dialog, which) -> {
                        if (view == null) return;
                        view.queueEvent(() -> {
                            final boolean deleted = NativeBridge.deleteSceneEntity(entityId);
                            refreshStatusOnGlThread();
                            refreshPropertiesOnGlThread();
                            if (!deleted) runOnUiThread(() ->
                                Toast.makeText(this, "Delete failed",
                                    Toast.LENGTH_SHORT).show());
                        });
                    })
                    .show();
            }
            return true;
        });
        popup.show();
    }

    private void showReparentDialog(long entityId) {
        if (view == null) return;
        view.queueEvent(() -> {
            final String hierarchy = NativeBridge.getSceneHierarchy();
            runOnUiThread(() -> {
                java.util.ArrayList<Long> parentIds = new java.util.ArrayList<>();
                java.util.ArrayList<String> parentNames = new java.util.ArrayList<>();
                parentIds.add(0L);
                parentNames.add("Scene Root");
                if (hierarchy != null) {
                    for (String row : hierarchy.split("\\n")) {
                        String[] fields = row.split("\\|", 4);
                        if (fields.length < 4) continue;
                        try {
                            long candidate = Long.parseLong(fields[0]);
                            if (candidate == entityId) continue;
                            parentIds.add(candidate);
                            parentNames.add(fields[2]);
                        } catch (NumberFormatException ignored) {
                            // Ignore malformed hierarchy rows.
                        }
                    }
                }
                String[] options = parentNames.toArray(new String[0]);
                new AlertDialog.Builder(this)
                    .setTitle("REPARENT SCENE OBJECT")
                    .setItems(options, (dialog, which) -> {
                        final long parentId = parentIds.get(which);
                        if (view == null) return;
                        view.queueEvent(() -> {
                            final boolean moved =
                                NativeBridge.reparentSceneEntity(entityId, parentId);
                            refreshPropertiesOnGlThread();
                            if (!moved) runOnUiThread(() ->
                                Toast.makeText(this,
                                    "Reparent failed; a parent cannot be a descendant",
                                    Toast.LENGTH_LONG).show());
                        });
                    })
                    .setNegativeButton("CANCEL", null)
                    .show();
            });
        });
    }

    private void refreshProperties() {
        if (view != null) view.queueEvent(this::refreshPropertiesOnGlThread);
    }

    private void refreshPropertiesOnGlThread() {
        final String properties = NativeBridge.getSelectedProperties();
        final String name = NativeBridge.getSelectedName();
        refreshHierarchyOnGlThread();
        runOnUiThread(() -> {
            if (inspector != null) inspector.setText(name + "\n" + properties);
            if (status != null) status.setText("Selected: " + name);
        });
    }

    private void refreshHierarchyOnGlThread() {
        final String hierarchy = NativeBridge.getSceneHierarchy();
        final java.util.HashSet<Long> liveEntityIds = new java.util.HashSet<>();
        if (hierarchy != null && !hierarchy.isEmpty()) {
            for (String row : hierarchy.split("\\n")) {
                String[] fields = row.split("\\|", 4);
                if (fields.length < 4) continue;
                try {
                    liveEntityIds.add(Long.parseLong(fields[0]));
                } catch (NumberFormatException ignored) {
                    // Ignore malformed native hierarchy rows.
                }
            }
        }
        runOnUiThread(() -> {
            multiSelectedEntities.retainAll(liveEntityIds);
            if (hierarchyContent == null) return;
            hierarchyContent.removeAllViews();
            if (hierarchy == null || hierarchy.isEmpty()) {
                TextView empty = label("Scene is empty", 10, MUTED);
                empty.setPadding(dp(4), dp(5), dp(4), dp(5));
                hierarchyContent.addView(empty);
                return;
            }

            for (String row : hierarchy.split("\n")) {
                String[] fields = row.split("\\|", 4);
                if (fields.length < 4) continue;

                final long entityId;
                final long parentId;
                int kind = 0;
                try {
                    entityId = Long.parseLong(fields[0]);
                    parentId = Long.parseLong(fields[1]);
                    kind = Integer.parseInt(fields[3]);
                } catch (NumberFormatException ignored) {
                    continue;
                }

                String icon = kind == 1 ? "◇ " : kind == 2 ? "◉ " :
                    kind == 3 ? "☀ " : "◈ ";
                String selectionMark = multiSelectEnabled
                    ? (multiSelectedEntities.contains(entityId) ? "☑ " : "☐ ") : "";
                Button item = toolButton(selectionMark + icon + fields[2], false);
                item.setGravity(Gravity.CENTER_VERTICAL | Gravity.LEFT);
                item.setTextSize(10);
                item.setPadding(dp(parentId == 0 ? 5 : 14), 0, dp(3), 0);
                item.setOnClickListener(v -> {
                    if (view == null) return;
                    if (multiSelectEnabled) {
                        if (!multiSelectedEntities.contains(entityId) &&
                            multiSelectedEntities.size() >= 64) {
                            Toast.makeText(this, "Select up to 64 scene objects",
                                Toast.LENGTH_SHORT).show();
                            return;
                        }
                        if (!multiSelectedEntities.add(entityId))
                            multiSelectedEntities.remove(entityId);
                        final long[] selectedIds = new long[multiSelectedEntities.size()];
                        int selectedIndex = 0;
                        for (Long selectedId : multiSelectedEntities)
                            selectedIds[selectedIndex++] = selectedId;
                        view.queueEvent(() -> {
                            final boolean selected = selectedIds.length == 0
                                ? NativeBridge.clearSceneSelection()
                                : NativeBridge.selectSceneEntities(selectedIds);
                            refreshStatusOnGlThread();
                            refreshPropertiesOnGlThread();
                            if (!selected) runOnUiThread(() ->
                                Toast.makeText(this, "Could not update scene selection",
                                    Toast.LENGTH_SHORT).show());
                        });
                    } else {
                        multiSelectedEntities.clear();
                        view.queueEvent(() -> {
                            final boolean selected = NativeBridge.selectSceneEntity(entityId);
                            refreshStatusOnGlThread();
                            refreshPropertiesOnGlThread();
                            if (!selected) runOnUiThread(() ->
                                Toast.makeText(this, "Could not select scene object",
                                    Toast.LENGTH_SHORT).show());
                        });
                    }
                });
                item.setOnLongClickListener(v -> {
                    showHierarchyContextMenu(v, entityId, fields[2]);
                    return true;
                });
                hierarchyContent.addView(item,
                    new LinearLayout.LayoutParams(-1, dp(30)));
            }

            if (hierarchyContent.getChildCount() == 0) {
                TextView empty = label("No selectable scene objects", 10, MUTED);
                hierarchyContent.addView(empty);
            }
        });
    }

    private void scheduleTimelineRefresh() {
        uiHandler.postDelayed(() -> {
            if (!timelinePlaying || view == null) return;
            view.queueEvent(this::refreshTimeline);
            scheduleTimelineRefresh();
        }, 200);
    }

    private void refreshTimeline() {
        final float frame = NativeBridge.getTimelineFrame();
        runOnUiThread(() -> {
            int value = Math.max(0, Math.min(300, Math.round(frame)));
            if (frameLabel != null) frameLabel.setText("FRAME " + value);
            if (timelineScrubber != null &&
                !timelineScrubber.isPressed() &&
                timelineScrubber.getProgress() != value)
                timelineScrubber.setProgress(value);
        });
    }

    private int dp(float value) {
        return (int)(value * getResources().getDisplayMetrics().density + 0.5f);
    }

    @Override protected void onResume() {
        super.onResume();
        if (view != null) view.onResume();
    }

    @Override protected void onPause() {
        timelinePlaying = false;
        if (view != null) {
            view.queueEvent(() -> NativeBridge.pauseTimeline());
            view.onPause();
        }
        super.onPause();
    }

    private interface NativeAction { void run(); }

    final class EngineView extends GLSurfaceView {
        private final ScaleGestureDetector scale;
        private float lastX, lastY, downX, downY;
        private boolean dragging, touchMoved;

        EngineView() {
            super(MainActivity.this);
            setEGLContextClientVersion(3);
            setRenderer(new EngineRenderer());
            setRenderMode(GLSurfaceView.RENDERMODE_CONTINUOUSLY);
            scale = new ScaleGestureDetector(MainActivity.this,
                new ScaleGestureDetector.SimpleOnScaleGestureListener() {
                    @Override public boolean onScale(ScaleGestureDetector detector) {
                        final float factor = detector.getScaleFactor();
                        queueEvent(() -> NativeBridge.zoom(factor));
                        return true;
                    }
                });
        }

        @Override public boolean onTouchEvent(MotionEvent event) {
            scale.onTouchEvent(event);
            if (event.getPointerCount() > 1) {
                dragging = false;
                touchMoved = true;
                return true;
            }
            switch (event.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    lastX = downX = event.getX();
                    lastY = downY = event.getY();
                    dragging = true;
                    touchMoved = false;
                    return true;
                case MotionEvent.ACTION_MOVE:
                    if (dragging && !scale.isInProgress()) {
                        float x = event.getX(), y = event.getY();
                        float tx = x - downX, ty = y - downY;
                        if (!touchMoved && tx * tx + ty * ty > 64.0f) touchMoved = true;
                        if (touchMoved) {
                            final float dx = x - lastX, dy = y - lastY;
                            final int activeMode = mode;
                            queueEvent(() -> {
                                if (activeMode == 3) {
                                    NativeBridge.orbit(dx, dy);
                                } else if (activeMode == 0) {
                                    NativeBridge.editSelected(dx * 0.01f, -dy * 0.01f, 0.0f);
                                } else if (activeMode == 1) {
                                    NativeBridge.editSelected(dy * 0.01f, dx * 0.01f, 0.0f);
                                } else if (activeMode == 2) {
                                    float amount = (dx - dy) * 0.005f;
                                    NativeBridge.editSelected(amount, amount, amount);
                                } else if (activeMode == 4) {
                                    NativeBridge.moveMeshSelection(
                                        dx * 0.01f, -dy * 0.01f, 0.0f);
                                }
                                refreshPropertiesOnGlThread();
                            });
                        }
                        lastX = x; lastY = y;
                    }
                    return true;
                case MotionEvent.ACTION_UP:
                    if (dragging && !touchMoved) {
                        final float x = event.getX(), y = event.getY();
                        final int selectionMode = meshSelectionMode;
                        queueEvent(() -> {
                            NativeBridge.pickViewport(x, y, selectionMode);
                            refreshStatusOnGlThread();
                            refreshPropertiesOnGlThread();
                        });
                    }
                    dragging = false;
                    return true;
                case MotionEvent.ACTION_CANCEL:
                    dragging = false; touchMoved = false; return true;
                default: return true;
            }
        }
    }

    static final class EngineRenderer implements GLSurfaceView.Renderer {
        @Override public void onSurfaceCreated(
            javax.microedition.khronos.opengles.GL10 gl,
            javax.microedition.khronos.egl.EGLConfig config) {
            NativeBridge.init();
        }
        @Override public void onSurfaceChanged(
            javax.microedition.khronos.opengles.GL10 gl, int width, int height) {
            NativeBridge.resize(width, height);
        }
        @Override public void onDrawFrame(
            javax.microedition.khronos.opengles.GL10 gl) {
            NativeBridge.render();
        }
    }
}