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

/** Authenticated loopback MCP bridge. All edits require an explicit editor approval. */
final class McpBridgeServer implements AutoCloseable {
    static final String PROTOCOL = "cinematic-editor-bridge/1";
    static final int PORT = 8765;
    static final int MAX_BODY = 64 * 1024;
    static final int MAX_HEADER = 8 * 1024;

    interface Listener {
        JSONObject liveSnapshot() throws Exception;
        void onApprovalRequest(PendingAction action);
    }

    static final class PendingAction {
        final String id;
        final String action;
        final JSONObject arguments;
        volatile String state = "pending";
        volatile JSONObject result = new JSONObject();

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
                    Thread worker = new Thread(() -> handle(socket), "cinematic-mcp-client");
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

    void resolve(String requestId, boolean approved, JSONObject result) {
        PendingAction action = pending.get(requestId);
        if (action == null || !"pending".equals(action.state)) return;
        action.result = result == null ? new JSONObject() : result;
        action.state = approved ? "approved" : "rejected";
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

    private JSONObject requestAction(JSONObject request) throws Exception {
        String actionName = request.optString("action");
        if (!isAllowedAction(actionName)) return errorResponse("action_not_allowed");
        JSONObject args = request.optJSONObject("arguments");
        if (args == null) return errorResponse("arguments_must_be_object");
        if (pending.size() >= 32) return errorResponse("approval_queue_full");
        String id = request.optString("request_id");
        if (id.length() < 16 || id.length() > 128 ||
                !id.matches("[A-Za-z0-9_-]+") || pending.containsKey(id))
            return errorResponse("invalid_or_duplicate_request_id");
        PendingAction action = new PendingAction(id, actionName, args);
        pending.put(id, action);
        mainHandler.post(() -> listener.onApprovalRequest(action));
        return new JSONObject().put("protocol", PROTOCOL).put("status", "pending")
            .put("request_id", id).put("approval_state", "pending");
    }

    private JSONObject actionStatus(JSONObject request) throws Exception {
        String id = request.optString("request_id");
        PendingAction action = pending.get(id);
        if (action == null) return errorResponse("request_not_found");
        JSONObject response = new JSONObject().put("protocol", PROTOCOL)
            .put("request_id", id).put("approval_state", action.state);
        if ("pending".equals(action.state)) return response.put("status", "pending");
        if ("rejected".equals(action.state)) {
            pending.remove(id);
            return response.put("status", "rejected");
        }
        pending.remove(id);
        return response.put("status", "ok").put("result", action.result);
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
            code == 431 ? "Request Header Fields Too Large" : "Bad Request";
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
