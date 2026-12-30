package com.cinematic.engine;

import android.os.Handler;
import android.os.Looper;
import org.json.JSONArray;
import org.json.JSONObject;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

final class LocalLlmClient {
    interface Callback { void complete(String answer, String error); }
    private static final ExecutorService WORKER = Executors.newSingleThreadExecutor();
    private static final Handler MAIN = new Handler(Looper.getMainLooper());
    private static final String ENDPOINT = "http://127.0.0.1:9931/v1/chat/completions";
    private static final int MAX_RESPONSE_BYTES = 1024 * 1024;
    private LocalLlmClient() {}

    static void ask(String prompt, Callback callback) {
        if (prompt == null || prompt.trim().isEmpty() || prompt.length() > 4096) {
            MAIN.post(() -> callback.complete(null, "Prompt must contain 1 to 4096 characters."));
            return;
        }
        WORKER.execute(() -> {
            HttpURLConnection connection = null;
            String answer = null, error = null;
            try {
                JSONObject body = new JSONObject();
                body.put("model", "local");
                body.put("temperature", 0.3);
                body.put("max_tokens", 512);
                body.put("stream", false);
                JSONArray messages = new JSONArray();
                JSONObject system = new JSONObject();
                system.put("role", "system");
                system.put("content", "You are the local assistant inside CINEMATIC, a 3D scene, modeling, animation and VFX editor. Give concise practical workflow guidance. Never claim to have changed a scene; the user must explicitly apply editor actions.");
                messages.put(system);
                JSONObject user = new JSONObject();
                user.put("role", "user");
                user.put("content", prompt.trim());
                messages.put(user);
                body.put("messages", messages);
                connection = (HttpURLConnection) new URL(ENDPOINT).openConnection();
                connection.setRequestMethod("POST");
                connection.setConnectTimeout(2500);
                connection.setReadTimeout(120000);
                connection.setDoOutput(true);
                connection.setUseCaches(false);
                connection.setRequestProperty("Content-Type", "application/json; charset=utf-8");
                connection.setRequestProperty("Accept", "application/json");
                byte[] payload = body.toString().getBytes(StandardCharsets.UTF_8);
                connection.setFixedLengthStreamingMode(payload.length);
                try (OutputStream output = connection.getOutputStream()) { output.write(payload); }
                int status = connection.getResponseCode();
                InputStream stream = status >= 200 && status < 300
                    ? connection.getInputStream() : connection.getErrorStream();
                String response = readBounded(stream);
                if (status < 200 || status >= 300) {
                    error = "Local model server returned HTTP " + status + ": " +
                        response.substring(0, Math.min(500, response.length()));
                } else {
                    JSONArray choices = new JSONObject(response).optJSONArray("choices");
                    JSONObject choice = choices == null || choices.length() == 0
                        ? null : choices.optJSONObject(0);
                    JSONObject message = choice == null ? null : choice.optJSONObject("message");
                    answer = message == null ? null : message.optString("content", "").trim();
                    if (answer == null || answer.isEmpty()) error = "The local model returned no answer.";
                }
            } catch (Exception failure) {
                error = "Cannot reach llama.cpp at 127.0.0.1:9931. Start llama-server in Termux with your GGUF model, then retry. (" +
                    failure.getClass().getSimpleName() + ")";
            } finally {
                if (connection != null) connection.disconnect();
            }
            final String result = answer, failure = error;
            MAIN.post(() -> callback.complete(result, failure));
        });
    }

    private static String readBounded(InputStream input) throws Exception {
        if (input == null) return "";
        try (InputStream stream = input; ByteArrayOutputStream output = new ByteArrayOutputStream()) {
            byte[] buffer = new byte[8192];
            int total = 0, count;
            while ((count = stream.read(buffer)) != -1) {
                total += count;
                if (total > MAX_RESPONSE_BYTES) throw new IllegalStateException("Response exceeded 1 MiB");
                output.write(buffer, 0, count);
            }
            return output.toString("UTF-8");
        }
    }
}
