#include "cinematic/ai_engine.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

namespace cinematic::ai {
namespace {
std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}
bool has(const std::string& text, const char* token) {
    return text.find(token) != std::string::npos;
}
Action action(ActionKind kind, const char* label, const char* script = "") {
    return {kind, label, script, true};
}
}

bool Plan::valid() const {
    if (actions.empty() || actions.size() > 16) return false;
    for (const auto& item : actions) {
        if (item.kind == ActionKind::Unknown || item.label.empty()) return false;
        if (item.script.size() > 256) return false;
    }
    return true;
}

bool LocalProvider::plan(const Prompt& prompt, Plan& output,
                         std::string& error) const {
    const std::string text = lower(prompt.text);
    if (text.empty() || text.size() > 2048) {
        error = "Prompt must contain 1 to 2048 characters";
        return false;
    }
    output = {};
    output.provider = ProviderKind::Local;

    if (has(text, "help") || has(text, "what can you do")) {
        output.explanation = "Available offline actions: create primitives, duplicate or delete the selected object, select the next object, and control the particle emitter.";
        output.actions.push_back(action(ActionKind::Help, "Show available commands", "help"));
    } else if (has(text, "sphere")) {
        output.explanation = "Create a sphere in the current scene.";
        output.actions.push_back(action(ActionKind::CreateSphere, "Create sphere", "create_sphere"));
    } else if (has(text, "plane")) {
        output.explanation = "Create a plane in the current scene.";
        output.actions.push_back(action(ActionKind::CreatePlane, "Create plane", "create_plane"));
    } else if (has(text, "cube") || has(text, "box")) {
        output.explanation = "Create a cube in the current scene.";
        output.actions.push_back(action(ActionKind::CreateCube, "Create cube", "create_cube"));
    } else if (has(text, "duplicate") || has(text, "copy selected")) {
        output.explanation = "Duplicate the currently selected scene object.";
        output.actions.push_back(action(ActionKind::DuplicateSelected, "Duplicate selected object", "duplicate_selected"));
    } else if (has(text, "delete") || has(text, "remove selected")) {
        output.explanation = "Delete the currently selected scene object.";
        output.actions.push_back(action(ActionKind::DeleteSelected, "Delete selected object", "delete_selected"));
    } else if (has(text, "next object") || has(text, "select next")) {
        output.explanation = "Select the next scene object.";
        output.actions.push_back(action(ActionKind::SelectNext, "Select next object", "select_next"));
    } else if (has(text, "burst") && (has(text, "particle") || has(text, "effect"))) {
        output.explanation = "Trigger a particle burst.";
        output.actions.push_back(action(ActionKind::BurstParticles, "Burst particles", "burst_particles"));
    } else if (has(text, "start") && (has(text, "particle") || has(text, "vfx"))) {
        output.explanation = "Start the particle emitter.";
        output.actions.push_back(action(ActionKind::StartParticles, "Start particles", "start_vfx"));
    } else if (has(text, "stop") && (has(text, "particle") || has(text, "vfx"))) {
        output.explanation = "Stop the particle emitter.";
        output.actions.push_back(action(ActionKind::StopParticles, "Stop particles", "stop_vfx"));
    } else {
        error = "The offline assistant does not recognize that request yet. Try: create a cube, create a sphere, duplicate selected, delete selected, or help.";
        return false;
    }
    return true;
}

CloudProvider::CloudProvider(CloudTransport transport)
    : transport_(std::move(transport)) {}

bool CloudProvider::plan(const Prompt& prompt, Plan& output,
                         std::string& error) const {
    if (!transport_) {
        error = "Cloud AI is not configured. Connect a provider through the host application's secure transport settings.";
        return false;
    }
    std::string response;
    if (!transport_(prompt.text, response, error)) return false;
    // Cloud output is not executable by default. A host-side, schema-aware
    // adapter must convert it to an allow-listed Plan before it can be applied.
    error = "Cloud response received but no trusted plan decoder is installed; no editor action was executed.";
    return false;
}

AIEngine::AIEngine() : cloud_(CloudTransport{}) {}

void AIEngine::setCloudTransport(CloudTransport transport) {
    cloud_ = CloudProvider(std::move(transport));
}

bool AIEngine::validate(const Plan& plan, std::string& error) {
    if (!plan.valid()) {
        error = "AI plan is empty, oversized or contains an unsupported action";
        return false;
    }
    for (const auto& item : plan.actions) {
        if (item.script.find('\n') != std::string::npos ||
            item.script.find(';') != std::string::npos) {
            error = "AI plan contains a multi-command script";
            return false;
        }
    }
    return true;
}

bool AIEngine::createPlan(const Prompt& prompt, Plan& output,
                          std::string& error) const {
    bool ok = false;
    if (prompt.preferredProvider == ProviderKind::Cloud) {
        ok = cloud_.plan(prompt, output, error);
        if (!ok) return false;
    } else {
        ok = local_.plan(prompt, output, error);
    }
    return ok && validate(output, error);
}

} // namespace cinematic::ai
