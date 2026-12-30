package com.cinematic.engine;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.view.MotionEvent;
import android.view.View;

import java.util.ArrayList;
import java.util.List;

final class NodeGraphCanvas extends View {
    private static final class GraphNode {
        long id;
        String name, category;
        float x, y;
        String[] inputs, outputs;
    }
    private static final class Edge {
        long source, destination;
        String sourcePin, destinationPin;
    }

    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final List<GraphNode> nodes = new ArrayList<>();
    private final List<Edge> edges = new ArrayList<>();
    private final float density;
    private float panX, panY, zoom = 1.0f;
    private float lastX, lastY, dragOffsetX, dragOffsetY;
    private long selectedId, connectSource;
    private boolean dragging, panning, connectMode;
    private int connectInput;

    NodeGraphCanvas(Context context) {
        super(context);
        density = getResources().getDisplayMetrics().density;
        setLayerType(View.LAYER_TYPE_SOFTWARE, null);
        refresh();
    }

    void refresh() {
        nodes.clear();
        edges.clear();
        String snapshot = NativeBridge.nodeGraphGetSnapshot();
        if (snapshot != null) {
            for (String line : snapshot.split("\n")) {
                String[] f = line.split("\\|", -1);
                try {
                    if (f.length == 8 && f[0].equals("N")) {
                        GraphNode n = new GraphNode();
                        n.id = Long.parseLong(f[1]);
                        n.name = f[2];
                        n.category = f[3];
                        n.x = Float.parseFloat(f[4]);
                        n.y = Float.parseFloat(f[5]);
                        n.inputs = f[6].isEmpty() ? new String[0] : f[6].split(",");
                        n.outputs = f[7].isEmpty() ? new String[0] : f[7].split(",");
                        nodes.add(n);
                    } else if (f.length == 5 && f[0].equals("E")) {
                        Edge e = new Edge();
                        e.source = Long.parseLong(f[1]);
                        e.sourcePin = f[2];
                        e.destination = Long.parseLong(f[3]);
                        e.destinationPin = f[4];
                        edges.add(e);
                    }
                } catch (RuntimeException ignored) { }
            }
        }
        invalidate();
    }

    void addNode(int kind) {
        float x = 36 + nodes.size() * 28;
        float y = 42 + nodes.size() * 28;
        long id = NativeBridge.nodeGraphCreateNode(kind, x, y);
        if (id != 0) {
            NativeBridge.nodeGraphSelectNode(id);
            selectedId = id;
            refresh();
        }
    }

    void zoomBy(float factor) { zoom = Math.max(0.45f, Math.min(2.5f, zoom * factor)); invalidate(); }

    void setConnectInput(int input) {
        connectInput = Math.max(0, Math.min(1, input));
        connectMode = true;
        connectSource = 0;
        invalidate();
    }

    void deleteSelected() {
        NativeBridge.nodeGraphDeleteSelected();
        selectedId = 0;
        refresh();
    }

    private GraphNode find(long id) {
        for (GraphNode n : nodes) if (n.id == id) return n;
        return null;
    }

    private float nodeHeight(GraphNode n) {
        return 48 + Math.max(n.inputs.length, n.outputs.length) * 25;
    }

    private GraphNode hit(float x, float y) {
        for (int i = nodes.size() - 1; i >= 0; --i) {
            GraphNode n = nodes.get(i);
            if (x >= n.x && x <= n.x + 190 &&
                y >= n.y && y <= n.y + nodeHeight(n)) return n;
        }
        return null;
    }

    @Override protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        canvas.drawColor(0xFF0A111B);
        paint.setColor(0xFF1C2A3B);
        paint.setStrokeWidth(1);
        for (float x = 0; x < getWidth(); x += 32 * density)
            canvas.drawLine(x, 0, x, getHeight(), paint);
        for (float y = 0; y < getHeight(); y += 32 * density)
            canvas.drawLine(0, y, getWidth(), y, paint);

        canvas.save();
        canvas.translate(panX, panY);
        canvas.scale(zoom * density, zoom * density);

        for (Edge e : edges) {
            GraphNode s = find(e.source), d = find(e.destination);
            if (s == null || d == null) continue;
            float sx = s.x + 190, sy = s.y + 48;
            int input = 0;
            for (int i = 0; i < d.inputs.length; i++)
                if (d.inputs[i].equals(e.destinationPin)) input = i;
            float ex = d.x, ey = d.y + 48 + input * 25;
            Path path = new Path();
            path.moveTo(sx, sy);
            path.cubicTo(sx + 55, sy, ex - 55, ey, ex, ey);
            paint.setColor(0xFF58A6FF);
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(2.5f);
            canvas.drawPath(path, paint);
            paint.setStyle(Paint.Style.FILL);
        }

        for (GraphNode n : nodes) {
            RectF body = new RectF(n.x, n.y, n.x + 190, n.y + nodeHeight(n));
            paint.setColor(n.id == selectedId ? 0xFF1C4772 : 0xFF182638);
            canvas.drawRoundRect(body, 9, 9, paint);
            paint.setColor(n.id == selectedId ? 0xFF3185D5 : 0xFF30465F);
            canvas.drawRoundRect(new RectF(n.x, n.y, n.x + 190, n.y + 36), 9, 9, paint);
            paint.setColor(0xFFFFFFFF);
            paint.setTextSize(13);
            paint.setFakeBoldText(true);
            canvas.drawText(n.name, n.x + 10, n.y + 23, paint);
            paint.setFakeBoldText(false);
            paint.setColor(0xFF9EB2C9);
            paint.setTextSize(10);
            canvas.drawText(n.category, n.x + 10, n.y + 47, paint);
            for (int i = 0; i < n.inputs.length; i++) {
                float py = n.y + 58 + i * 25;
                paint.setColor(0xFF54C6A5);
                canvas.drawCircle(n.x, py - 3, 4, paint);
                paint.setColor(0xFFD7E2EF);
                paint.setTextSize(11);
                canvas.drawText(n.inputs[i], n.x + 10, py, paint);
            }
            for (int i = 0; i < n.outputs.length; i++) {
                float py = n.y + 58 + i * 25;
                paint.setColor(0xFFFFC66D);
                canvas.drawCircle(n.x + 190, py - 3, 4, paint);
                paint.setColor(0xFFD7E2EF);
                paint.setTextSize(11);
                float tw = paint.measureText(n.outputs[i]);
                canvas.drawText(n.outputs[i], n.x + 180 - tw, py, paint);
            }
        }
        canvas.restore();

        if (connectMode) {
            paint.setColor(0xFFFFD479);
            paint.setTextSize(12 * density);
            canvas.drawText(connectSource == 0
                ? "CONNECT: tap a source node, then a destination"
                : "CONNECT: choose destination node", 12 * density, 22 * density, paint);
        }
    }

    @Override public boolean onTouchEvent(MotionEvent event) {
        float gx = (event.getX() - panX) / (zoom * density);
        float gy = (event.getY() - panY) / (zoom * density);
        switch (event.getActionMasked()) {
            case MotionEvent.ACTION_DOWN: {
                lastX = event.getX();
                lastY = event.getY();
                GraphNode n = hit(gx, gy);
                if (connectMode && n != null) {
                    if (connectSource == 0) {
                        connectSource = n.id;
                    } else {
                        boolean ok = NativeBridge.nodeGraphConnect(
                            connectSource, n.id, connectInput);
                        connectSource = 0;
                        connectMode = false;
                        refresh();
                    }
                    return true;
                }
                if (n != null) {
                    selectedId = n.id;
                    NativeBridge.nodeGraphSelectNode(n.id);
                    dragOffsetX = gx - n.x;
                    dragOffsetY = gy - n.y;
                    dragging = true;
                    invalidate();
                } else {
                    panning = true;
                }
                return true;
            }
            case MotionEvent.ACTION_MOVE:
                if (dragging && selectedId != 0) {
                    NativeBridge.nodeGraphMoveNode(selectedId,
                        gx - dragOffsetX, gy - dragOffsetY);
                    refresh();
                } else if (panning) {
                    panX += event.getX() - lastX;
                    panY += event.getY() - lastY;
                    invalidate();
                }
                lastX = event.getX();
                lastY = event.getY();
                return true;
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_CANCEL:
                dragging = false;
                panning = false;
                return true;
            default: return true;
        }
    }
}
