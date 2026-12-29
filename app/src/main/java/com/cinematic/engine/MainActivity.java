package com.cinematic.engine;

import android.app.Activity;
import android.os.Bundle;
import android.graphics.Color;
import android.opengl.GLSurfaceView;
import android.view.MotionEvent;
import android.view.ScaleGestureDetector;
import android.view.Gravity;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.SeekBar;

public final class MainActivity extends Activity {
    private EngineView view;
    private TextView status;
    private TextView properties;
    private TextView frameStatus;
    private SeekBar timelineSeek;
    private int mode = 0;
    private boolean facePickMode = false;

    @Override
    public void onCreate(Bundle state) {
        super.onCreate(state);

        FrameLayout root = new FrameLayout(this);
        view = new EngineView();
        root.addView(view);

        LinearLayout top = new LinearLayout(this);
        top.setOrientation(LinearLayout.VERTICAL);
        top.setPadding(5, 5, 5, 5);
        top.setBackgroundColor(0xDD17212B);

        LinearLayout modes = new LinearLayout(this);
        modes.setGravity(Gravity.CENTER);

        String[] modeNames = {"MOVE", "ROTATE", "SCALE"};

        for (int i = 0; i < modeNames.length; i++) {
            final int selectedMode = i;
            Button button = makeButton(modeNames[i]);
            button.setOnClickListener(v -> {
                mode = selectedMode;
                view.queueEvent(
                    () -> NativeBridge.setEditMode(selectedMode)
                );
                view.queueEvent(this::refreshStatusOnGlThread);
            });
            modes.addView(button);
        }

        top.addView(modes);

        LinearLayout objects = new LinearLayout(this);
        objects.setGravity(Gravity.CENTER);

        addObjectButton(objects, "CUBE", 0);
        addObjectButton(objects, "SPHERE", 1);
        addObjectButton(objects, "PLANE", 2);

        Button duplicate = makeButton("DUP");
        duplicate.setOnClickListener(v -> {
            view.queueEvent(() -> {
                NativeBridge.duplicateSelected();
                refreshStatusOnGlThread();
            });
        });
        objects.addView(duplicate);

        Button delete = makeButton("DELETE");
        delete.setOnClickListener(v -> {
            view.queueEvent(() -> {
                NativeBridge.deleteSelected();
                refreshStatusOnGlThread();
            });
        });
        objects.addView(delete);

        Button next = makeButton("NEXT");
        next.setOnClickListener(v -> {
            view.queueEvent(() -> {
                NativeBridge.selectNext();
                refreshStatusOnGlThread();
            });
        });
        objects.addView(next);

        top.addView(objects);

        LinearLayout history = new LinearLayout(this);
        history.setGravity(Gravity.CENTER);

        Button undo = makeButton("UNDO");
        undo.setOnClickListener(v -> {
            view.queueEvent(() -> {
                NativeBridge.undo();
                refreshStatusOnGlThread();
            });
        });
        history.addView(undo);

        Button redo = makeButton("REDO");
        redo.setOnClickListener(v -> {
            view.queueEvent(() -> {
                NativeBridge.redo();
                refreshStatusOnGlThread();
            });
        });
        history.addView(redo);

        top.addView(history);

        LinearLayout modelling = new LinearLayout(this);
        modelling.setGravity(Gravity.CENTER);

        addModelButton(modelling, "VERT", () -> {
            facePickMode = false;
            view.queueEvent(() -> {
                NativeBridge.selectMeshElement(0, 0, false);
                refreshStatusOnGlThread();
            });
        });

        addModelButton(modelling, "EDGE", () -> {
            facePickMode = false;
            view.queueEvent(() -> {
                NativeBridge.selectMeshElement(1, 0, false);
                refreshStatusOnGlThread();
            });
        });

        addModelButton(modelling, "FACE", () -> {
            facePickMode = true;
            view.queueEvent(() -> {
                NativeBridge.selectMeshElement(2, 0, false);
                refreshStatusOnGlThread();
            });
        });

        addModelButton(modelling, "EXTRUDE", () -> {
            view.queueEvent(() -> {
                boolean ok = NativeBridge.extrudeSelectedFace(0.25f);
                refreshStatusOnGlThread();
            });
        });

        addModelButton(modelling, "INSET", () -> {
            view.queueEvent(() -> {
                NativeBridge.insetSelectedFace(0.2f);
                refreshStatusOnGlThread();
            });
        });

        addModelButton(modelling, "SUBDIV", () -> {
            view.queueEvent(() -> {
                NativeBridge.subdivideSelectedMesh();
                refreshStatusOnGlThread();
            });
        });

        addModelButton(modelling, "NORMALS", () -> {
            view.queueEvent(() -> {
                NativeBridge.recalculateMeshNormals();
                refreshStatusOnGlThread();
            });
        });

        top.addView(modelling);

        LinearLayout timeline = new LinearLayout(this);
        timeline.setGravity(Gravity.CENTER_VERTICAL);
        timeline.setOrientation(LinearLayout.HORIZONTAL);
        Button keyframe = makeButton("KEY");
        keyframe.setOnClickListener(v -> view.queueEvent(() -> {
            NativeBridge.addTransformKeyframe();
            refreshStatusOnGlThread();
        }));
        timeline.addView(keyframe);
        Button play = makeButton("PLAY");
        play.setOnClickListener(v -> view.queueEvent(NativeBridge::playTimeline));
        timeline.addView(play);
        Button pause = makeButton("PAUSE");
        pause.setOnClickListener(v -> view.queueEvent(NativeBridge::pauseTimeline));
        timeline.addView(pause);
        frameStatus = new TextView(this);
        frameStatus.setTextColor(Color.WHITE);
        frameStatus.setTextSize(10);
        frameStatus.setText("F 0");
        timeline.addView(frameStatus);
        timelineSeek = new SeekBar(this);
        timelineSeek.setMax(300);
        timelineSeek.setLayoutParams(new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1.0f));
        timelineSeek.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override public void onProgressChanged(SeekBar bar, int progress, boolean fromUser) {
                if (fromUser) view.queueEvent(() -> {
                    NativeBridge.seekTimeline(progress);
                    refreshStatusOnGlThread();
                });
                if (frameStatus != null) frameStatus.setText("F " + progress);
            }
            @Override public void onStartTrackingTouch(SeekBar bar) {}
            @Override public void onStopTrackingTouch(SeekBar bar) {}
        });
        timeline.addView(timelineSeek);
        top.addView(timeline);

        FrameLayout.LayoutParams topParams =
            new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.WRAP_CONTENT,
                Gravity.TOP
            );
        root.addView(top, topParams);

        LinearLayout bottom = new LinearLayout(this);
        bottom.setOrientation(LinearLayout.VERTICAL);
        bottom.setGravity(Gravity.CENTER);
        bottom.setPadding(5, 5, 5, 5);
        bottom.setBackgroundColor(0xDD17212B);

        status = new TextView(this);
        status.setTextColor(Color.WHITE);
        status.setTextSize(13);
        status.setGravity(Gravity.CENTER);
        status.setText("Selected: Cube | MOVE");
        bottom.addView(status);
        properties = new TextView(this);
        properties.setTextColor(0xFFD1D9E0);
        properties.setTextSize(10);
        properties.setGravity(Gravity.CENTER);
        properties.setText("Properties: Cube");
        bottom.addView(properties);

        LinearLayout axes = new LinearLayout(this);
        axes.setGravity(Gravity.CENTER);

        addAxisButton(axes, "-X", -1, 0, 0);
        addAxisButton(axes, "+X", 1, 0, 0);
        addAxisButton(axes, "-Y", 0, -1, 0);
        addAxisButton(axes, "+Y", 0, 1, 0);
        addAxisButton(axes, "-Z", 0, 0, -1);
        addAxisButton(axes, "+Z", 0, 0, 1);

        bottom.addView(axes);

        FrameLayout.LayoutParams bottomParams =
            new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.WRAP_CONTENT,
                Gravity.BOTTOM
            );
        root.addView(bottom, bottomParams);

        setContentView(root);
    }

    private Button makeButton(String label) {
        Button button = new Button(this);
        button.setText(label);
        button.setTextSize(10);
        button.setMinWidth(0);
        button.setMinimumWidth(0);
        button.setPadding(3, 0, 3, 0);
        return button;
    }


    private void addModelButton(
        LinearLayout parent, String label, Runnable action) {

        Button button = makeButton(label);
        button.setOnClickListener(v -> action.run());
        parent.addView(button);
    }

    private void addObjectButton(
        LinearLayout parent, String label, int type) {

        Button button = makeButton(label);
        button.setOnClickListener(v -> {
            view.queueEvent(() -> {
                NativeBridge.createPrimitive(type);
                refreshStatusOnGlThread();
            });
        });
        parent.addView(button);
    }

    private void addAxisButton(
        LinearLayout parent, String label,
        float x, float y, float z) {

        Button button = makeButton(label);
        button.setOnClickListener(v -> {
            final float step = mode == 1 ? 0.1f :
                               mode == 2 ? 0.1f : 0.25f;

            view.queueEvent(() -> {
                NativeBridge.editSelected(
                    x * step, y * step, z * step
                );
                refreshStatusOnGlThread();
            });
        });
        parent.addView(button);
    }

    private void updateStatus(String operation) {
        if (status != null)
            status.setText("Selected: " +
                NativeBridge.getSelectedName() + " | " + operation);
    }

    private void refreshStatusOnGlThread() {
        final String name = NativeBridge.getSelectedName();
        final String details = NativeBridge.getSelectedProperties();
        final int frame = Math.round(NativeBridge.getTimelineFrame());
        runOnUiThread(() -> {
            if (status != null)
                status.setText("Selected: " + name +
                    " | " + new String[]{"MOVE", "ROTATE", "SCALE"}[mode]);
            if (properties != null) properties.setText(details);
            if (frameStatus != null) frameStatus.setText("F " + frame);
            if (timelineSeek != null && !timelineSeek.isPressed())
                timelineSeek.setProgress(Math.max(0, Math.min(300, frame)));
        });
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (view != null) view.onResume();
    }

    @Override
    protected void onPause() {
        if (view != null) view.onPause();
        super.onPause();
    }

    final class EngineView extends GLSurfaceView {
        private final ScaleGestureDetector scale;
        private float lastX, lastY;
        private float downX, downY;
        private boolean dragging;
        private boolean touchMoved;

        EngineView() {
            super(MainActivity.this);
            setEGLContextClientVersion(3);
            setRenderer(new EngineRenderer());
            setRenderMode(GLSurfaceView.RENDERMODE_CONTINUOUSLY);

            scale = new ScaleGestureDetector(
                MainActivity.this,
                new ScaleGestureDetector.SimpleOnScaleGestureListener() {
                    @Override
                    public boolean onScale(ScaleGestureDetector detector) {
                        final float factor = detector.getScaleFactor();
                        queueEvent(() -> NativeBridge.zoom(factor));
                        return true;
                    }
                }
            );
        }

        @Override
        public boolean onTouchEvent(MotionEvent event) {
            scale.onTouchEvent(event);

            if (event.getPointerCount() > 1) {
                dragging = false;
                touchMoved = true;
                return true;
            }

            switch (event.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    lastX = event.getX();
                    lastY = event.getY();
                    downX = lastX;
                    downY = lastY;
                    dragging = true;
                    touchMoved = false;
                    return true;

                case MotionEvent.ACTION_MOVE:
                    if (dragging && !scale.isInProgress()) {
                        float x = event.getX();
                        float y = event.getY();

                        float totalX = x - downX;
                        float totalY = y - downY;

                        if (!touchMoved &&
                            totalX * totalX + totalY * totalY > 64.0f) {
                            touchMoved = true;
                        }

                        if (touchMoved) {
                            final float dx = x - lastX;
                            final float dy = y - lastY;
                            queueEvent(() ->
                                NativeBridge.orbit(dx, dy));
                        }

                        lastX = x;
                        lastY = y;
                    }
                    return true;

                case MotionEvent.ACTION_UP:
                    if (dragging && !touchMoved) {
                        final float x = event.getX();
                        final float y = event.getY();
                        final boolean faces = facePickMode;

                        queueEvent(() -> {
                            NativeBridge.pickViewport(x, y, faces);
                            refreshStatusOnGlThread();
                        });
                    }

                    dragging = false;
                    return true;

                case MotionEvent.ACTION_CANCEL:
                    dragging = false;
                    touchMoved = false;
                    return true;

                default:
                    return true;
            }
        }
    }

    static final class EngineRenderer implements GLSurfaceView.Renderer {
        @Override
        public void onSurfaceCreated(
            javax.microedition.khronos.opengles.GL10 gl,
            javax.microedition.khronos.egl.EGLConfig config) {
            NativeBridge.init();
        }

        @Override
        public void onSurfaceChanged(
            javax.microedition.khronos.opengles.GL10 gl,
            int width, int height) {
            NativeBridge.resize(width, height);
        }

        @Override
        public void onDrawFrame(
            javax.microedition.khronos.opengles.GL10 gl) {
            NativeBridge.render();
        }
    }
}
