package com.cinematic.engine;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.BufferedReader;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/** OpenAI-compatible cloud planner. Credentials are supplied per request and never persisted. */
final class AiCloudClient {
    private static final List<String> ALLOWED = Arrays.asList(
        "create_cube", "create_sphere", "create_plane", "duplicate_selected",
        "delete_selected", "start_vfx", "stop_vfx", "burst_particles"
    );

    static final class Plan {
        final List<String> commands;
        final String explanation;
        Plan(List<String> commands, String explanation) {
            this.commands = commands;
            this.explanation = explanation;
        }
    }

    static Plan createPlan(String endpoint, String model, String apiKey,
                           String prompt) throws Exception {
        if (endpoint == null || !endpoint.startsWith("https://"))
            throw new IllegalArgumentException("Use an HTTPS OpenAI-compatible endpoint.");
        if (model == null || model.trim().isEmpty() ||
            apiKey == null || apiKey.trim().isEmpty())
            throw new IllegalArgumentException("Model and API key are required.");
        if (prompt == null || prompt.trim().isEmpty() || prompt.length() > 2048)
            throw new IllegalArgumentException("Prompt must contain 1–2048 characters.");

        JSONObject body = new JSONObject();
        body.put("model", model.trim());
        body.put("temperature", 0);
        body.put("response_format", new JSONObject().put("type", "json_object"));
        JSONArray messages = new JSONArray();
        messages.put(new JSONObject().put("role", "system").put("content",
            "You plan actions for a 3D editor. Return only JSON: {\"explanation\":\"...\",\"actions\":[\"command\"]}. " +
            "Allowed commands only: " + ALLOWED.toString() +
            ". Never return code, arguments, URLs, or other commands. Use at most 8 actions."));
        messages.put(new JSONObject().put("role", "user").put("content", prompt));
        body.put("messages", messages);

        HttpURLConnection connection = (HttpURLConnection) new URL(endpoint).openConnection();
        connection.setRequestMethod("POST");
        connection.setConnectTimeout(15000);
        connection.setReadTimeout(45000);
        connection.setDoOutput(true);
        connection.setRequestProperty("Authorization", "Bearer " + apiKey.trim());
        connection.setRequestProperty("Content-Type", "application/json; charset=utf-8");
        byte[] payload = body.toString().getBytes(StandardCharsets.UTF_8);
        connection.setFixedLengthStreamingMode(payload.length);
        try {
            try (OutputStream out = connection.getOutputStream()) { out.write(payload); }
            int status = connection.getResponseCode();
            InputStream stream = status >= 200 && status < 300
                ? connection.getInputStream() : connection.getErrorStream();
            StringBuilder raw = new StringBuilder();
            try (BufferedReader reader = new BufferedReader(
                    new InputStreamReader(stream, StandardCharsets.UTF_8))) {
                String line;
                while ((line = reader.readLine()) != null && raw.length() < 262144)
                    raw.append(line);
            }
            if (status < 200 || status >= 300)
                throw new IllegalStateException("Cloud provider HTTP " + status + ": " + raw);
            JSONObject response = new JSONObject(raw.toString());
            String content = response.getJSONArray("choices").getJSONObject(0)
                .getJSONObject("message").getString("content");
            JSONObject plan = new JSONObject(content);
            JSONArray actions = plan.getJSONArray("actions");
            if (actions.length() < 1 || actions.length() > 8)
                throw new IllegalArgumentException("Cloud plan must contain 1–8 actions.");
            List<String> commands = new ArrayList<>();
            for (int i = 0; i < actions.length(); i++) {
                String command = actions.getString(i);
                if (!ALLOWED.contains(command))
                    throw new SecurityException("Cloud returned a disallowed editor action.");
                commands.add(command);
            }
            return new Plan(commands, plan.optString("explanation", "Cloud AI proposed editor actions."));
        } finally {
            connection.disconnect();
        }
    }

    private AiCloudClient() {}
}
