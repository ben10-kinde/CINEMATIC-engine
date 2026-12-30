package com.cinematic.engine;

import android.os.Handler;

import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.InetAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.SecureRandom;
import android.util.Base64;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.Semaphore;

/** Authenticated loopback MCP bridge. All edits require an explicit editor approval. */
final class McpBridgeServer implements AutoCloseable {
    static final String PROTOCOL = "cinematic-editor-bridge/1";
    static final int PORT = 8765;
    static final int MAX_BODY = 64 * 1024;
    static final int MAX_HEADER = 8 * 1024;
    static final long APPROVAL_TIMEOUT_MS = 5 * 60 * 1000L;
    static final int MAX_CLIENTS = 8;

    interface Listener {
        JSONObject liveSnapshot() throws Exception;
        void onApprovalRequest(PendingAction action);
    }

    static final class PendingAction {
        final String id;
        final String action;
        final JSONObject arguments;
        final long createdAtMs = android.os.SystemClock.elapsedRealtime();
        volatile String state = "pending";
        volatile JSONObject result = new JSONObject();
        volatile long finishedAtMs;

        PendingAction(String id, String action, JSONObject arguments) {
            this.id = id;
            this.action = action;
            this.arguments = arguments;
        }
    }

    private final Handler mainHandler;
    private final Listener listener;
    private final String token;
    private final ConcurrentHashMap<String, PendingAction> pending = new ConcurrentHashMap<>();
    private final Semaphore clientSlots = new Semaphore(MAX_CLIENTS);
    private volatile boolean running;
    private ServerSocket serverSocket;
    private Thread acceptThread;

    McpBridgeServer(Handler mainHandler, Listener listener) throws IOException {
        this.mainHandler = mainHandler;
        this.listener = listener;
        byte[] secret = new byte[32];
        new SecureRandom().nextBytes(secret);
        this.token = Base64.encodeToString(secret, Base64.URL_SAFE | Base64.NO_WRAP | Base64.NO_PADDING);
        this.serverSocket = new ServerSocket(PORT, 8, InetAddress.getByName("127.0.0.1"));
    }

    String pairingToken() { return token; }
    String endpoint() { return "http://127.0.0.1:" + PORT; }

    void start() {
        if (running) return;
        running = true;
        acceptThread = new Thread(() -> {
            while (running) {
                try {
                    Socket socket = serverSocket.accept();
                    if (!clientSlots.tryAcquire()) {
                        try (Socket rejected = socket) {
                            writeResponse(rejected.getOutputStream(), 503,
                                new JSONObject().put("error", "server_busy"));
                        } catch (Exception ignored) {}
                        continue;
                    }
                    Thread worker = new Thread(() -> {
                        try { handle(socket); }
                        finally { clientSlots.release(); }
                    }, "cinematic-mcp-client");
                    worker.setDaemon(true);
                    worker.start();
                } catch (IOException error) {
                    if (running) running = false;
                }
            }
        }, "cinematic-mcp-accept");
        acceptThread.setDaemon(true);
        acceptThread.start();
    }

    boolean beginExecution(String requestId) {
        PendingAction action = pending.get(requestId);
        if (action == null) return false;
        synchronized (action) {
            if (!"pending".equals(action.state)) return false;
            if (isExpired(action)) {
                action.state = "expired";
                return false;
            }
            action.state = "executing";
            return true;
        }
    }

    void resolve(String requestId, boolean approved, JSONObject result) {
        PendingAction action = pending.get(requestId);
        if (action == null) return;
        synchronized (action) {
            if (approved && !"executing".equals(action.state)) return;
            if (!approved && !"pending".equals(action.state)) return;
            if (isExpired(action) && !"executing".equals(action.state)) {
                action.state = "expired";
                return;
            }
            action.result = result == null ? new JSONObject() : result;
            action.state = approved ? "approved" : "rejected";
            action.finishedAtMs = android.os.SystemClock.elapsedRealtime();
        }
    }

    private void handle(Socket socket) {
        try (Socket client = socket) {
            client.setSoTimeout(3000);
            InputStream input = client.getInputStream();
            OutputStream output = client.getOutputStream();
            String requestLine = readLine(input, 2048);
            if (requestLine == null || !requestLine.equals("POST /mcp/bridge/v1 HTTP/1.1")) {
                writeResponse(output, 404, new JSONObject().put("error", "not_found"));
                return;
            }
            String auth = null;
            int contentLength = -1;
            int headerBytes = requestLine.length();
            while (true) {
                String line = readLine(input, MAX_HEADER);
                if (line == null) throw new IOException("Incomplete HTTP headers");
                headerBytes += line.length() + 2;
                if (headerBytes > MAX_HEADER) {
                    writeResponse(output, 431, new JSONObject().put("error", "headers_too_large"));
                    return;
                }
                if (line.isEmpty()) break;
                int split = line.indexOf(':');
                if (split <= 0) continue;
                String key = line.substring(0, split).trim().toLowerCase(java.util.Locale.ROOT);
                String value = line.substring(split + 1).trim();
                if ("authorization".equals(key)) auth = value;
                if ("content-length".equals(key)) {
                    try { contentLength = Integer.parseInt(value); }
                    catch (NumberFormatException ignored) { contentLength = -1; }
                }
            }
            byte[] expected = ("Bearer " + token).getBytes(StandardCharsets.UTF_8);
            byte[] supplied = auth == null ? new byte[0] : auth.getBytes(StandardCharsets.UTF_8);
            if (!MessageDigest.isEqual(expected, supplied)) {
                writeResponse(output, 401, new JSONObject().put("error", "unauthorized"));
                return;
            }
            if (contentLength < 0 || contentLength > MAX_BODY) {
                writeResponse(output, 413, new JSONObject().put("error", "invalid_content_length"));
                return;
            }
            byte[] body = readExactly(input, contentLength);
            JSONObject request = new JSONObject(new String(body, StandardCharsets.UTF_8));
            if (!PROTOCOL.equals(request.optString("protocol"))) {
                writeResponse(output, 400, errorResponse("protocol_mismatch"));
                return;
            }
            String method = request.optString("method");
            JSONObject response;
            if ("scene.snapshot".equals(method)) {
                JSONObject snapshot = listener.liveSnapshot();
                response = new JSONObject().put("protocol", PROTOCOL)
                    .put("status", "ok").put("snapshot", snapshot);
            } else if ("action.request".equals(method)) {
                response = requestAction(request);
            } else if ("action.status".equals(method)) {
                response = actionStatus(request);
            } else {
                response = errorResponse("unknown_method");
            }
            writeResponse(output, 200, response);
        } catch (Exception ignored) {
            // Do not leak request contents, tokens, or stack traces to the socket.
        }
    }

    private static boolean onlyKeys(JSONObject args, String... keys) {
        if (args.length() != keys.length) return false;
        for (String key : keys) if (!args.has(key)) return false;
        return true;
    }

    private static double boundedNumber(JSONObject args, String key, double min, double max) {
        Object value = args.opt(key);
        if (!(value instanceof Number)) return Double.NaN;
        double number = ((Number)value).doubleValue();
        return Double.isNaN(number) || Double.isInfinite(number) || number < min || number > max
            ? Double.NaN : number;
    }

    private static long integer(JSONObject args, String key, long min, long max) {
        double value = boundedNumber(args, key, min, max);
        if (Double.isNaN(value) || value != Math.rint(value)) return Long.MIN_VALUE;
        return (long)value;
    }

    private static boolean validActionArguments(String action, JSONObject args) {
        if ("scene.create_entity".equals(action))
            return onlyKeys(args, "primitive_type") && integer(args, "primitive_type", 0, 2) != Long.MIN_VALUE;
        if ("scene.duplicate_entity".equals(action) || "scene.delete_entity".equals(action))
            return onlyKeys(args, "entity_id") && integer(args, "entity_id", 1, Long.MAX_VALUE) != Long.MIN_VALUE;
        if ("scene.rename_entity".equals(action)) {
            if (!onlyKeys(args, "entity_id", "name") ||
                    integer(args, "entity_id", 1, Long.MAX_VALUE) == Long.MIN_VALUE) return false;
            Object name = args.opt("name");
            if (!(name instanceof String)) return false;
            String text = (String)name;
            if (text.isEmpty() || text.length() > 96) return false;
            for (int i = 0; i < text.length(); i++) if (Character.isISOControl(text.charAt(i))) return false;
            return true;
        }
        if ("scene.reparent_entity".equals(action))
            return onlyKeys(args, "entity_id", "parent_id") &&
                integer(args, "entity_id", 1, Long.MAX_VALUE) != Long.MIN_VALUE &&
                integer(args, "parent_id", 0, Long.MAX_VALUE) != Long.MIN_VALUE;
        if ("scene.set_transform".equals(action)) {
            if (!onlyKeys(args, "entity_id", "px", "py", "pz", "rx", "ry", "rz", "sx", "sy", "sz") ||
                    integer(args, "entity_id", 1, Long.MAX_VALUE) == Long.MIN_VALUE) return false;
            for (String key : new String[]{"px","py","pz","rx","ry","rz"})
                if (Double.isNaN(boundedNumber(args, key, -1000000.0, 1000000.0))) return false;
            for (String key : new String[]{"sx","sy","sz"})
                if (Double.isNaN(boundedNumber(args, key, 0.001, 1000.0))) return false;
            return true;
        }
        if ("material.set_properties".equals(action)) {
            if (!onlyKeys(args, "entity_id", "r", "g", "b", "roughness", "metallic") ||
                    integer(args, "entity_id", 1, Long.MAX_VALUE) == Long.MIN_VALUE) return false;
            for (String key : new String[]{"r","g","b","roughness","metallic"})
                if (Double.isNaN(boundedNumber(args, key, 0.0, 1.0))) return false;
            return true;
        }
        if ("lighting.set_intensity".equals(action))
            return onlyKeys(args, "value") && !Double.isNaN(boundedNumber(args, "value", 0.0, 3.0));
        if ("animation.add_keyframe".equals(action)) return args.length() == 0;
        if ("animation.select_clip".equals(action))
            return onlyKeys(args, "index") && integer(args, "index", 0, 64) != Long.MIN_VALUE;
        if ("vfx.set_emitter".equals(action)) {
            if (!onlyKeys(args, "emission_rate", "lifetime", "size", "gravity_y",
                    "maximum_particles", "vx", "vy", "vz")) return false;
            return !Double.isNaN(boundedNumber(args, "emission_rate", 0.0, 240.0)) &&
                !Double.isNaN(boundedNumber(args, "lifetime", 0.1, 10.0)) &&
                !Double.isNaN(boundedNumber(args, "size", 0.01, 1.0)) &&
                !Double.isNaN(boundedNumber(args, "gravity_y", -20.0, 20.0)) &&
                integer(args, "maximum_particles", 1, 256) != Long.MIN_VALUE &&
                !Double.isNaN(boundedNumber(args, "vx", -20.0, 20.0)) &&
                !Double.isNaN(boundedNumber(args, "vy", -20.0, 20.0)) &&
                !Double.isNaN(boundedNumber(args, "vz", -20.0, 20.0));
        }
        if ("vfx.set_weather".equals(action)) {
            return onlyKeys(args, "density", "wind_x", "wind_z", "steps") &&
                !Double.isNaN(boundedNumber(args, "density", 0.0, 1.0)) &&
                !Double.isNaN(boundedNumber(args, "wind_x", -3.0, 3.0)) &&
                !Double.isNaN(boundedNumber(args, "wind_z", -3.0, 3.0)) &&
                integer(args, "steps", 0, 8) != Long.MIN_VALUE;
        }
        return false;
    }

    private static boolean isExpired(PendingAction action) {
        return android.os.SystemClock.elapsedRealtime() - action.createdAtMs > APPROVAL_TIMEOUT_MS;
    }

    private void pruneExpiredRequests() {
        for (PendingAction action : pending.values()) {
            synchronized (action) {
                if ("pending".equals(action.state) && isExpired(action)) {
                    action.state = "expired";
                    action.finishedAtMs = android.os.SystemClock.elapsedRealtime();
                }
                // Bound abandoned terminal entries so clients that never poll cannot fill the queue.
                if (("expired".equals(action.state) || "approved".equals(action.state) ||
                        "rejected".equals(action.state)) && action.finishedAtMs > 0 &&
                        android.os.SystemClock.elapsedRealtime() - action.finishedAtMs >
                            APPROVAL_TIMEOUT_MS * 2) {
                    pending.remove(action.id, action);
                }
            }
        }
    }

    private JSONObject requestAction(JSONObject request) throws Exception {
        pruneExpiredRequests();
        String actionName = request.optString("action");
        if (!isAllowedAction(actionName)) return errorResponse("action_not_allowed");
        JSONObject args = request.optJSONObject("arguments");
        if (args == null) return errorResponse("arguments_must_be_object");
        if (!validActionArguments(actionName, args)) return errorResponse("invalid_action_arguments");
        String id = request.optString("request_id");
        if (id.length() < 16 || id.length() > 128 ||
                !id.matches("[A-Za-z0-9_-]+"))
            return errorResponse("invalid_or_duplicate_request_id");
        PendingAction action = new PendingAction(id, actionName, args);
        synchronized (pending) {
            if (pending.size() >= 32) return errorResponse("approval_queue_full");
            if (pending.putIfAbsent(id, action) != null)
                return errorResponse("invalid_or_duplicate_request_id");
        }
        mainHandler.post(() -> listener.onApprovalRequest(action));
        return new JSONObject().put("protocol", PROTOCOL).put("status", "pending")
            .put("request_id", id).put("approval_state", "pending");
    }

    private JSONObject actionStatus(JSONObject request) throws Exception {
        String id = request.optString("request_id");
        PendingAction action = pending.get(id);
        if (action == null) return errorResponse("request_not_found");
        synchronized (action) {
            if ("pending".equals(action.state) && isExpired(action)) {
                action.state = "expired";
                action.finishedAtMs = android.os.SystemClock.elapsedRealtime();
            }
            if ("executing".equals(action.state)) return new JSONObject().put("protocol", PROTOCOL)
                .put("request_id", id).put("approval_state", "pending").put("status", "pending");
            JSONObject response = new JSONObject().put("protocol", PROTOCOL)
                .put("request_id", id).put("approval_state", action.state);
            if ("pending".equals(action.state)) return response.put("status", "pending");
            if ("expired".equals(action.state)) {
                pending.remove(id, action);
                return response.put("status", "expired");
            }
            if ("rejected".equals(action.state)) {
                pending.remove(id, action);
                return response.put("status", "rejected");
            }
            pending.remove(id, action);
            return response.put("status", "ok").put("result", action.result);
        }
    }

    private static boolean isAllowedAction(String action) {
        switch (action) {
            case "scene.create_entity":
            case "scene.duplicate_entity":
            case "scene.delete_entity":
            case "scene.rename_entity":
            case "scene.reparent_entity":
            case "scene.set_transform":
            case "material.set_properties":
            case "lighting.set_intensity":
            case "animation.add_keyframe":
            case "animation.select_clip":
            case "vfx.set_emitter":
            case "vfx.set_weather":
                return true;
            default: return false;
        }
    }

    private static JSONObject errorResponse(String message) throws Exception {
        return new JSONObject().put("protocol", PROTOCOL).put("status", "error")
            .put("error", message);
    }

    private static String readLine(InputStream input, int limit) throws IOException {
        ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        int value;
        while ((value = input.read()) != -1) {
            if (value == '\n') break;
            if (value != '\r') bytes.write(value);
            if (bytes.size() > limit) throw new IOException("HTTP line too long");
        }
        if (value == -1 && bytes.size() == 0) return null;
        return bytes.toString("UTF-8");
    }

    private static byte[] readExactly(InputStream input, int length) throws IOException {
        byte[] data = new byte[length];
        int offset = 0;
        while (offset < length) {
            int count = input.read(data, offset, length - offset);
            if (count < 0) throw new IOException("Incomplete HTTP body");
            offset += count;
        }
        return data;
    }

    private static void writeResponse(OutputStream output, int code, JSONObject body) throws IOException {
        byte[] data = body.toString().getBytes(StandardCharsets.UTF_8);
        String status = code == 200 ? "OK" : code == 401 ? "Unauthorized" :
            code == 404 ? "Not Found" : code == 413 ? "Payload Too Large" :
            code == 431 ? "Request Header Fields Too Large" :
            code == 503 ? "Service Unavailable" : "Bad Request";
        String header = "HTTP/1.1 " + code + " " + status + "\r\n" +
            "Content-Type: application/json; charset=utf-8\r\n" +
            "Content-Length: " + data.length + "\r\n" +
            "Connection: close\r\n\r\n";
        output.write(header.getBytes(StandardCharsets.US_ASCII));
        output.write(data);
        output.flush();
    }

    @Override public void close() {
        running = false;
        if (serverSocket != null) {
            try { serverSocket.close(); } catch (IOException ignored) {}
        }
        pending.clear();
    }
}
