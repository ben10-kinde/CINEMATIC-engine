package com.cinematic.engine;

import android.app.Activity;
import android.os.Bundle;
import android.os.Handler;
import android.graphics.Color;
import android.graphics.Typeface;
import android.opengl.GLSurfaceView;
import android.view.MotionEvent;
import android.view.ScaleGestureDetector;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.TextView;

public final class MainActivity extends Activity {
    private static final int BG = 0xFF101820;
    private static final int PANEL = 0xFF18232E;
    private static final int PANEL_ALT = 0xFF202E3A;
    private static final int ACCENT = 0xFF39B9D8;
    private EngineView view;
    private TextView status, properties, frameLabel;
    private LinearLayout hierarchy;
    private LinearLayout leftPanel, rightPanel;
    private SeekBar timelineSeek;
    private int mode = 0;
    private boolean facePickMode = false;
    private boolean playing = false;
    private boolean updatingSeek = false;
    private final Handler handler = new Handler();
    private final Runnable playbackTick = new Runnable() {
        @Override public void run() {
            if (!playing || view == null) return;
            view.queueEvent(() -> {
                float frame = NativeBridge.advanceTimeline(1.0f / 30.0f);
                runOnUiThread(() -> updateTimelineFrame(frame));
            });
            handler.postDelayed(this, 33);
        }
    };

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().getDecorView().setSystemUiVisibility(
            View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION |
            View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY |
            View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
        );

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(BG);

        root.addView(buildTopBar(), new LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT, dp(46)));

        LinearLayout workspace = new LinearLayout(this);
        workspace.setOrientation(LinearLayout.HORIZONTAL);
        workspace.setBackgroundColor(BG);

        leftPanel = buildToolsPanel();
        workspace.addView(leftPanel, new LinearLayout.LayoutParams(dp(154),
            LinearLayout.LayoutParams.MATCH_PARENT));

        FrameLayout viewport = new FrameLayout(this);
        view = new EngineView();
        viewport.addView(view, new FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));
        status = text("Cube selected  •  MOVE", 11, Color.WHITE);
        status.setBackgroundColor(0xAA101820);
        status.setPadding(dp(9), dp(5), dp(9), dp(5));
        FrameLayout.LayoutParams statusParams = new FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.WRAP_CONTENT, FrameLayout.LayoutParams.WRAP_CONTENT,
            Gravity.BOTTOM | Gravity.LEFT);
        statusParams.setMargins(dp(8), 0, 0, dp(8));
        viewport.addView(status, statusParams);
        workspace.addView(viewport, new LinearLayout.LayoutParams(0,
            LinearLayout.LayoutParams.MATCH_PARENT, 1));

        rightPanel = buildInspectorPanel();
        workspace.addView(rightPanel, new LinearLayout.LayoutParams(dp(194),
            LinearLayout.LayoutParams.MATCH_PARENT));

        root.addView(workspace, new LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT, 0, 1));
        root.addView(buildTimelinePanel(), new LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT, dp(102)));

        setContentView(root);
        refreshEditorPanels();
    }

    private View buildTopBar() {
        LinearLayout bar = new LinearLayout(this);
        bar.setGravity(Gravity.CENTER_VERTICAL);
        bar.setPadding(dp(8), 0, dp(8), 0);
        bar.setBackgroundColor(0xFF0B1219);
        TextView brand = text("CINEMATIC", 14, ACCENT);
        brand.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        bar.addView(brand, new LinearLayout.LayoutParams(dp(112), -2));
        addTopButton(bar, "TOOLS", () -> togglePanel(leftPanel));
        addTopButton(bar, "MOVE", () -> setMode(0));
        addTopButton(bar, "ROT", () -> setMode(1));
        addTopButton(bar, "SCALE", () -> setMode(2));
        addTopButton(bar, "UNDO", () -> runNative(NativeBridge::undo));
        addTopButton(bar, "REDO", () -> runNative(NativeBridge::redo));
        addTopButton(bar, "INSPECT", () -> togglePanel(rightPanel));
        return bar;
    }

    private LinearLayout buildToolsPanel() {
        LinearLayout panel = panelColumn();
        panel.addView(sectionTitle("CREATE"));
        addPanelButton(panel, "+ Cube", () -> createObject(0));
        addPanelButton(panel, "+ Sphere", () -> createObject(1));
        addPanelButton(panel, "+ Plane", () -> createObject(2));
        panel.addView(sectionTitle("OBJECT"));
        addPanelButton(panel, "Duplicate", () -> runNative(NativeBridge::duplicateSelected));
        addPanelButton(panel, "Delete", () -> runNative(NativeBridge::deleteSelected));
        addPanelButton(panel, "Select next", () -> runNative(NativeBridge::selectNext));
        panel.addView(sectionTitle("MESH EDIT"));
        addPanelButton(panel, "Vertex select", () -> setMeshMode(0));
        addPanelButton(panel, "Edge select", () -> setMeshMode(1));
        addPanelButton(panel, "Face select", () -> setMeshMode(2));
        addPanelButton(panel, "Extrude face", () -> runNative(() -> NativeBridge.extrudeSelectedFace(0.25f)));
        addPanelButton(panel, "Inset face", () -> runNative(() -> NativeBridge.insetSelectedFace(0.2f)));
        addPanelButton(panel, "Subdivide", () -> runNative(NativeBridge::subdivideSelectedMesh));
        addPanelButton(panel, "Recalculate normals", () -> runNative(NativeBridge::recalculateMeshNormals));
        panel.addView(sectionTitle("TRANSFORM"));
        addAxisPair(panel, "-X", -1, 0, 0, "+X", 1, 0, 0);
        addAxisPair(panel, "-Y", 0, -1, 0, "+Y", 0, 1, 0);
        addAxisPair(panel, "-Z", 0, 0, -1, "+Z", 0, 0, 1);
        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.addView(panel);
        LinearLayout wrapper = new LinearLayout(this);
        wrapper.setOrientation(LinearLayout.VERTICAL);
        wrapper.setBackgroundColor(PANEL);
        wrapper.addView(scroll);
        return wrapper;
    }

    private LinearLayout buildInspectorPanel() {
        LinearLayout panel = panelColumn();
        panel.addView(sectionTitle("SCENE HIERARCHY"));
        hierarchy = new LinearLayout(this);
        hierarchy.setOrientation(LinearLayout.VERTICAL);
        hierarchy.setPadding(dp(3), dp(3), dp(3), dp(8));
        panel.addView(hierarchy);
        panel.addView(sectionTitle("PROPERTIES"));
        properties = text("Select an object", 10, 0xFFD5E0E8);
        properties.setPadding(dp(5), dp(5), dp(5), dp(8));
        panel.addView(properties);
        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.addView(panel);
        LinearLayout wrapper = new LinearLayout(this);
        wrapper.setOrientation(LinearLayout.VERTICAL);
        wrapper.setBackgroundColor(PANEL);
        wrapper.addView(scroll);
        return wrapper;
    }

    private View buildTimelinePanel() {
        LinearLayout panel = new LinearLayout(this);
        panel.setOrientation(LinearLayout.VERTICAL);
        panel.setPadding(dp(8), dp(4), dp(8), dp(4));
        panel.setBackgroundColor(0xFF0B1219);
        LinearLayout head = new LinearLayout(this);
        head.setGravity(Gravity.CENTER_VERTICAL);
        TextView title = text("TIMELINE", 11, ACCENT);
        title.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        head.addView(title, new LinearLayout.LayoutParams(dp(90), -2));
        addTopButton(head, "KEYFRAME", () -> runNative(NativeBridge::addTransformKeyframe));
        addTopButton(head, "PLAY", this::startPlayback);
        addTopButton(head, "PAUSE", this::stopPlayback);
        frameLabel = text("FRAME 0", 10, Color.WHITE);
        head.addView(frameLabel);
        panel.addView(head);
        timelineSeek = new SeekBar(this);
        timelineSeek.setMax(240);
        timelineSeek.setProgress(0);
        timelineSeek.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override public void onProgressChanged(SeekBar seekBar, int progress, boolean fromUser) {
                if (fromUser) updateTimelineFrame(progress);
            }
            @Override public void onStartTrackingTouch(SeekBar seekBar) { stopPlayback(); }
            @Override public void onStopTrackingTouch(SeekBar seekBar) {
                int frame = seekBar.getProgress();
                if (view != null) view.queueEvent(() -> NativeBridge.seekTimeline(frame));
            }
        });
        panel.addView(timelineSeek, new LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT, dp(38)));
        TextView range = text("0                    60                    120                    180                    240", 9, 0xFF8193A1);
        panel.addView(range);
        return panel;
    }

    private LinearLayout panelColumn() {
        LinearLayout p = new LinearLayout(this);
        p.setOrientation(LinearLayout.VERTICAL);
        p.setPadding(dp(5), dp(4), dp(5), dp(4));
        p.setBackgroundColor(PANEL);
        return p;
    }

    private TextView sectionTitle(String value) {
        TextView t = text(value, 10, ACCENT);
        t.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        t.setPadding(dp(5), dp(9), dp(3), dp(4));
        return t;
    }

    private TextView text(String value, float size, int color) {
        TextView t = new TextView(this);
        t.setText(value);
        t.setTextSize(size);
        t.setTextColor(color);
        return t;
    }

    private Button button(String label) {
        Button b = new Button(this);
        b.setText(label);
        b.setTextSize(9);
        b.setTextColor(Color.WHITE);
        b.setAllCaps(false);
        b.setMinWidth(0);
        b.setMinimumWidth(0);
        b.setMinHeight(0);
        b.setMinimumHeight(0);
        b.setPadding(dp(5), 0, dp(5), 0);
        b.setBackgroundTintList(android.content.res.ColorStateList.valueOf(PANEL_ALT));
        return b;
    }

    private void addTopButton(LinearLayout parent, String label, Runnable action) {
        Button b = button(label);
        b.setTextSize(9);
        b.setOnClickListener(v -> action.run());
        parent.addView(b, new LinearLayout.LayoutParams(-2, dp(34)));
    }

    private void addPanelButton(LinearLayout parent, String label, Runnable action) {
        Button b = button(label);
        b.setGravity(Gravity.CENTER_VERTICAL | Gravity.LEFT);
        b.setOnClickListener(v -> action.run());
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT, dp(32));
        lp.bottomMargin = dp(3);
        parent.addView(b, lp);
    }

    private void addAxisPair(LinearLayout parent,
        String negativeLabel, float nx, float ny, float nz,
        String positiveLabel, float px, float py, float pz) {
        LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.HORIZONTAL);
        Button negative = button(negativeLabel);
        Button positive = button(positiveLabel);
        negative.setOnClickListener(v -> transformAxis(nx, ny, nz));
        positive.setOnClickListener(v -> transformAxis(px, py, pz));
        LinearLayout.LayoutParams cell = new LinearLayout.LayoutParams(0, dp(32), 1);
        cell.setMargins(0, 0, dp(3), dp(3));
        row.addView(negative, cell);
        LinearLayout.LayoutParams other = new LinearLayout.LayoutParams(0, dp(32), 1);
        other.setMargins(dp(3), 0, 0, dp(3));
        row.addView(positive, other);
        parent.addView(row);
    }

    private void togglePanel(View panel) {
        panel.setVisibility(panel.getVisibility() == View.VISIBLE ? View.GONE : View.VISIBLE);
    }

    private void setMode(int selected) {
        mode = selected;
        view.queueEvent(() -> {
            NativeBridge.setEditMode(selected);
            refreshEditorPanelsOnGlThread();
        });
    }

    private void setMeshMode(int selected) {
        facePickMode = selected == 2;
        view.queueEvent(() -> {
            NativeBridge.clearMeshSelection();
            NativeBridge.selectMeshElement(selected, 0, false);
            refreshEditorPanelsOnGlThread();
        });
    }

    private void createObject(int type) {
        view.queueEvent(() -> {
            NativeBridge.createPrimitive(type);
            refreshEditorPanelsOnGlThread();
        });
    }

    private void transformAxis(float x, float y, float z) {
        final float step = mode == 0 ? 0.25f : 0.1f;
        view.queueEvent(() -> {
            NativeBridge.editSelected(x * step, y * step, z * step);
            refreshEditorPanelsOnGlThread();
        });
    }

    private interface NativeBooleanAction { boolean run(); }
    private void runNative(NativeBooleanAction action) {
        if (view == null) return;
        view.queueEvent(() -> {
            boolean ok = action.run();
            refreshEditorPanelsOnGlThread();
            if (!ok) runOnUiThread(() -> {
                if (status != null) status.setText("Operation unavailable for current selection");
            });
        });
    }

    private void refreshEditorPanelsOnGlThread() {
        final String name = NativeBridge.getSelectedName();
        final String props = NativeBridge.getSelectedProperties();
        final String tree = NativeBridge.getSceneHierarchy();
        runOnUiThread(() -> {
            if (status != null) status.setText(name + "  •  " + new String[]{"MOVE", "ROTATE", "SCALE"}[mode]);
            if (properties != null) properties.setText(props);
            if (hierarchy != null) rebuildHierarchy(tree);
        });
    }

    private void refreshEditorPanels() {
        if (view != null) view.queueEvent(this::refreshEditorPanelsOnGlThread);
    }

    private void rebuildHierarchy(String data) {
        hierarchy.removeAllViews();
        if (data == null || data.trim().isEmpty()) {
            hierarchy.addView(text("Scene is empty", 10, 0xFFD5E0E8));
            return;
        }
        for (String line : data.split("\\n")) {
            String[] fields = line.split("\\t", -1);
            if (fields.length < 4) continue;
            final long id;
            try { id = Long.parseLong(fields[0]); }
            catch (NumberFormatException ignored) { continue; }
            final String objectName = fields[1].isEmpty() ? "Object" : fields[1];
            final String[] kinds = {"EMPTY", "MESH", "CAMERA", "LIGHT"};
            int kindIndex = 0;
            try { kindIndex = Integer.parseInt(fields[2]); }
            catch (NumberFormatException ignored) { }
            final String kind = kindIndex >= 0 && kindIndex < kinds.length
                ? kinds[kindIndex] : "OBJECT";
            final boolean selected = "1".equals(fields[3]);
            Button item = button((selected ? "◆ " : "  ") + objectName + "  ·  " + kind);
            item.setGravity(Gravity.CENTER_VERTICAL | Gravity.LEFT);
            item.setTextColor(selected ? ACCENT : 0xFFD5E0E8);
            item.setBackgroundTintList(android.content.res.ColorStateList.valueOf(
                selected ? 0xFF294252 : PANEL_ALT));
            item.setOnClickListener(v -> view.queueEvent(() -> {
                NativeBridge.selectEntity(id);
                refreshEditorPanelsOnGlThread();
            }));
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, dp(30));
            lp.bottomMargin = dp(2);
            hierarchy.addView(item, lp);
        }
    }

    private void updateTimelineFrame(float frame) {
        int value = Math.max(0, Math.min(240, Math.round(frame)));
        if (frameLabel != null) frameLabel.setText("FRAME " + value);
        if (timelineSeek != null && !updatingSeek) {
            updatingSeek = true;
            timelineSeek.setProgress(value);
            updatingSeek = false;
        }
    }

    private void startPlayback() {
        if (playing || view == null) return;
        playing = true;
        view.queueEvent(NativeBridge::playTimeline);
        handler.post(playbackTick);
    }

    private void stopPlayback() {
        playing = false;
        handler.removeCallbacks(playbackTick);
        if (view != null) view.queueEvent(NativeBridge::pauseTimeline);
    }

    private int dp(float value) {
        return (int)(value * getResources().getDisplayMetrics().density + 0.5f);
    }

    @Override protected void onResume() {
        super.onResume();
        if (view != null) view.onResume();
    }

    @Override protected void onPause() {
        stopPlayback();
        if (view != null) view.onPause();
        super.onPause();
    }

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
                        if (!touchMoved && (x-downX)*(x-downX)+(y-downY)*(y-downY) > 64f)
                            touchMoved = true;
                        if (touchMoved) {
                            final float dx = x-lastX, dy = y-lastY;
                            queueEvent(() -> NativeBridge.orbit(dx, dy));
                        }
                        lastX = x; lastY = y;
                    }
                    return true;
                case MotionEvent.ACTION_UP:
                    if (dragging && !touchMoved) {
                        final float x = event.getX(), y = event.getY();
                        final boolean faces = facePickMode;
                        queueEvent(() -> {
                            NativeBridge.pickViewport(x, y, faces);
                            refreshEditorPanelsOnGlThread();
                        });
                    }
                    dragging = false;
                    return true;
                case MotionEvent.ACTION_CANCEL:
                    dragging = false;
                    touchMoved = false;
                    return true;
                default: return true;
            }
        }
    }

    static final class EngineRenderer implements GLSurfaceView.Renderer {
        @Override public void onSurfaceCreated(javax.microedition.khronos.opengles.GL10 gl,
            javax.microedition.khronos.egl.EGLConfig config) { NativeBridge.init(); }
        @Override public void onSurfaceChanged(javax.microedition.khronos.opengles.GL10 gl,
            int width, int height) { NativeBridge.resize(width, height); }
        @Override public void onDrawFrame(javax.microedition.khronos.opengles.GL10 gl) {
            NativeBridge.render();
        }
    }
}
