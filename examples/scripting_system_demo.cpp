#include "cinematic/scripting_system.hpp"

#include <cstdlib>
#include <iostream>
#include <limits>

using namespace cinematic;

static void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

int main() {
    ScriptingSystem runtime;

    check(runtime.registerCommand({
        "set_speed", 2,
        [](ScriptInstance& script,
           const std::vector<ScriptValue>& args) {
            if (args.size() != 1 ||
                !std::holds_alternative<double>(args[0]))
                return false;

            script.variables["speed"] = args[0];
            return true;
        }
    }), "register set_speed command");

    check(!runtime.registerCommand({
        "set_speed", 1,
        [](ScriptInstance&, const std::vector<ScriptValue>&) {
            return true;
        }
    }), "reject duplicate command");

    check(runtime.registerCommand({
        "set_enabled", 1,
        [](ScriptInstance& script,
           const std::vector<ScriptValue>& args) {
            if (args.size() != 1 ||
                !std::holds_alternative<bool>(args[0]))
                return false;

            script.variables["enabled"] = args[0];
            return true;
        }
    }), "register set_enabled command");

    check(runtime.registerExtension({
        "camera_tools", {"camera.read", "camera.animate"}, true
    }), "register extension");

    check(!runtime.registerExtension({
        "camera_tools", {"camera.delete"}, true
    }), "reject duplicate extension");

    check(runtime.hasCapability("camera_tools", "camera.read"),
          "capability lookup");
    check(!runtime.hasCapability("camera_tools", "camera.delete"),
          "reject missing capability");

    check(runtime.createScript(1, "Camera Controller", 5),
          "create script");
    check(!runtime.createScript(1, "Duplicate", 5),
          "reject duplicate script");
    check(!runtime.createScript(2, "Invalid", 0),
          "reject zero budget");

    check(runtime.setVariable(1, "label", std::string("Main Camera")),
          "set string variable");
    check(runtime.setVariable(1, "enabled", true),
          "set boolean variable");
    check(runtime.setVariable(1, "speed", 2.5),
          "set numeric variable");

    check(!runtime.setVariable(
        1, "invalid", std::numeric_limits<double>::infinity()),
        "reject non-finite variable");

    check(runtime.start(1), "start script");
    check(!runtime.start(1), "reject duplicate start");

    check(runtime.execute(1, "set_speed", {4.0}),
          "execute speed command");

    const auto* speed = runtime.getVariable(1, "speed");
    check(speed && std::get<double>(*speed) == 4.0,
          "command updates variable");

    check(runtime.execute(1, "set_enabled", {false}),
          "execute enabled command");

    check(!runtime.execute(1, "unknown"),
          "reject unknown command");

    const auto* script = runtime.getScript(1);
    check(script && script->remainingBudget == 2,
          "instruction budget is charged");

    check(runtime.execute(1, "set_enabled", {true}),
          "consume remaining budget");

    script = runtime.getScript(1);
    check(script && script->remainingBudget == 1,
          "remaining budget tracked");

    check(runtime.execute(1, "set_enabled", {false}),
          "final budget unit executes");

    script = runtime.getScript(1);
    check(script && !script->running &&
          script->remainingBudget == 0,
          "budget exhaustion stops script");

    check(!runtime.execute(1, "set_enabled", {true}),
          "reject execution after budget exhaustion");
    check(runtime.validate(), "runtime validation");

    std::cout << "SCRIPTING SYSTEM: ALL CHECKS PASSED\n";
    return 0;
}
