package com.cinematic.engine;

import org.json.JSONObject;
import org.json.JSONException;

import java.io.BufferedReader;
import java.io.BufferedWriter;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStreamWriter;
import java.net.InetAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.SecureRandom;
import javax.crypto.Mac;
import javax.crypto.spec.SecretKeySpec;
import java.util.concurrent.Semaphore;

/** Authenticated, loopback-only, one-request-per-connection MCP editor bridge. */
final class McpBridgeServer implements AutoCloseable {
    interface RequestHandler {
        JSONObject handle(String method, JSONObject params) throws Exception;
    }

    static final int PORT = 39741;
    static final int MAX_FRAME = 1024 * 1024;
    private final byte[] token;
    private final RequestHandler handler;
    private final Semaphore workers = new Semaphore(4);
    private volatile boolean running;
    private ServerSocket server;
    private Thread acceptThread;

    McpBridgeServer(byte[] token, RequestHandler handler) {
        if (token == null || token.length < 32 || token.length > 4096)
            throw new IllegalArgumentException("Bridge token must be 32–4096 bytes");
        this.token = token.clone();
        this.handler = handler;
    }

    synchronized void start() throws IOException {
        if (running) return;
        server = new ServerSocket(PORT, 8, InetAddress.getByName("127.0.0.1"));
        running = true;
        acceptThread = new Thread(this::acceptLoop, "CINEMATIC-MCP-Bridge");
        acceptThread.setDaemon(true);
        acceptThread.start();
    }

    private void acceptLoop() {
        while (running) {
            try {
                Socket socket = server.accept();
                if (!workers.tryAcquire()) { socket.close(); continue; }
                socket.setSoTimeout(10000);
                Thread worker = new Thread(() -> {
                    try { serve(socket); }
                    finally { workers.release(); }
                }, "CINEMATIC-MCP-Client");
                worker.setDaemon(true);
                worker.start();
            } catch (IOException e) {
                if (running) android.util.Log.w("CINEMATIC-MCP", "Bridge accept failed", e);
            }
        }
    }

    private void serve(Socket socket) {
        try (Socket s = socket;
             BufferedReader in = new BufferedReader(new InputStreamReader(s.getInputStream(), StandardCharsets.UTF_8));
             BufferedWriter out = new BufferedWriter(new OutputStreamWriter(s.getOutputStream(), StandardCharsets.UTF_8))) {
            byte[] nonce = new byte[32];
            new SecureRandom().nextBytes(nonce);
            JSONObject challenge = new JSONObject();
            challenge.put("type", "challenge");
            challenge.put("nonce", hex(nonce));
            writeFrame(out, challenge);

            JSONObject auth = new JSONObject(readFrame(in));
            String proof = auth.optString("proof", "");
            String expected = hex(hmac(nonce));
            if (!"authenticate".equals(auth.optString("type")) ||
                !MessageDigest.isEqual(expected.getBytes(StandardCharsets.US_ASCII),
                                       proof.getBytes(StandardCharsets.US_ASCII))) {
                JSONObject denied = new JSONObject();
                denied.put("type", "error");
                denied.put("message", "Authentication failed");
                writeFrame(out, denied);
                return;
            }
            JSONObject accepted = new JSONObject();
            accepted.put("type", "authenticated");
            writeFrame(out, accepted);

            JSONObject request = new JSONObject(readFrame(in));
            int id = request.optInt("id", -1);
            String method = request.optString("method", "");
            JSONObject params = request.optJSONObject("params");
            if (params == null) params = new JSONObject();
            JSONObject response = new JSONObject();
            response.put("id", id);
            try {
                if (id < 0) throw new IllegalArgumentException("Invalid request ID");
                JSONObject result = handler.handle(method, params);
                response.put("ok", true);
                response.put("result", result == null ? new JSONObject() : result);
            } catch (Exception e) {
                response.put("ok", false);
                response.put("error", e.getMessage() == null ? "Editor request rejected" : e.getMessage());
            }
            writeFrame(out, response);
        } catch (Exception e) {
            android.util.Log.w("CINEMATIC-MCP", "Rejected bridge connection", e);
        }
    }

    private byte[] hmac(byte[] nonce) throws Exception {
        Mac mac = Mac.getInstance("HmacSHA256");
        mac.init(new SecretKeySpec(token, "HmacSHA256"));
        return mac.doFinal(nonce);
    }

    private static String readFrame(BufferedReader in) throws IOException {
        StringBuilder b = new StringBuilder();
        for (int i = 0; i <= MAX_FRAME; i++) {
            int ch = in.read();
            if (ch < 0) throw new IOException("Bridge connection closed");
            if (ch == '\n') {
                String frame = b.toString();
                if (frame.getBytes(StandardCharsets.UTF_8).length > MAX_FRAME)
                    throw new IOException("Bridge frame exceeds 1 MiB");
                return frame;
            }
            if (ch != '\r') b.append((char) ch);
        }
        throw new IOException("Bridge frame exceeds 1 MiB");
    }

    private static void writeFrame(BufferedWriter out, JSONObject value) throws IOException {
        String text = value.toString();
        if (text.getBytes(StandardCharsets.UTF_8).length > MAX_FRAME)
            throw new IOException("Bridge response exceeds 1 MiB");
        out.write(text);
        out.write("\n");
        out.flush();
    }

    private static String hex(byte[] bytes) {
        StringBuilder out = new StringBuilder(bytes.length * 2);
        for (byte b : bytes) out.append(String.format(java.util.Locale.ROOT, "%02x", b & 255));
        return out.toString();
    }

    @Override public synchronized void close() {
        running = false;
        try { if (server != null) server.close(); } catch (IOException ignored) {}
        server = null;
        if (token != null) java.util.Arrays.fill(token, (byte) 0);
    }
}
