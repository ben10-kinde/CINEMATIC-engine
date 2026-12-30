#include "cinematic/scripting_system.hpp"

#include <algorithm>
#include <cmath>

namespace cinematic {

bool ScriptingSystem::registerCommand(const ScriptCommand& command) {
    if (command.name.empty() || command.cost == 0 ||
        !command.execute || commands_.count(command.name))
        return false;

    commands_.emplace(command.name, command);
    return true;
}

bool ScriptingSystem::registerExtension(
    const ScriptExtension& extension) {

    if (extension.name.empty()) return false;

    for (const auto& existing : extensions_)
        if (existing.name == extension.name) return false;

    for (const auto& capability : extension.capabilities)
        if (capability.empty()) return false;

    extensions_.push_back(extension);
    return true;
}

bool ScriptingSystem::createScript(
    std::uint64_t id,
    const std::string& name,
    std::uint64_t budget) {

    if (id == 0 || name.empty() || budget == 0 ||
        scripts_.count(id)) return false;

    ScriptInstance instance;
    instance.id = id;
    instance.name = name;
    instance.remainingBudget = budget;

    scripts_.emplace(id, std::move(instance));
    return true;
}

bool ScriptingSystem::start(std::uint64_t id) {
    auto it = scripts_.find(id);
    if (it == scripts_.end() || it->second.running ||
        it->second.remainingBudget == 0) return false;

    it->second.running = true;
    return true;
}

bool ScriptingSystem::stop(std::uint64_t id) {
    auto it = scripts_.find(id);
    if (it == scripts_.end() || !it->second.running)
        return false;

    it->second.running = false;
    return true;
}

bool ScriptingSystem::setVariable(
    std::uint64_t id,
    const std::string& name,
    const ScriptValue& value) {

    auto it = scripts_.find(id);
    if (it == scripts_.end() || name.empty()) return false;

    if (const auto* number = std::get_if<double>(&value))
        if (!std::isfinite(*number)) return false;

    it->second.variables[name] = value;
    return true;
}

const ScriptValue* ScriptingSystem::getVariable(
    std::uint64_t id,
    const std::string& name) const {

    auto script = scripts_.find(id);
    if (script == scripts_.end()) return nullptr;

    auto variable = script->second.variables.find(name);
    if (variable == script->second.variables.end()) return nullptr;

    return &variable->second;
}

bool ScriptingSystem::execute(
    std::uint64_t id,
    const std::string& command,
    const std::vector<ScriptValue>& arguments) {

    auto script = scripts_.find(id);
    auto operation = commands_.find(command);

    if (script == scripts_.end() ||
        operation == commands_.end() ||
        !script->second.running) return false;

    auto& instance = script->second;
    const auto& registered = operation->second;

    if (instance.remainingBudget < registered.cost)
        return false;

    // Charge the budget before execution so failed commands
    // cannot bypass the runtime instruction limit.
    instance.remainingBudget -= registered.cost;

    bool success = false;
    try {
        success = registered.execute(instance, arguments);
    } catch (...) {
        success = false;
    }

    if (instance.remainingBudget == 0)
        instance.running = false;

    return success;
}

bool ScriptingSystem::hasCapability(
    const std::string& extension,
    const std::string& capability) const {

    for (const auto& item : extensions_) {
        if (item.name != extension || !item.enabled)
            continue;

        return std::find(item.capabilities.begin(),
                         item.capabilities.end(),
                         capability) != item.capabilities.end();
    }

    return false;
}

const ScriptInstance* ScriptingSystem::getScript(
    std::uint64_t id) const {

    auto it = scripts_.find(id);
    return it == scripts_.end() ? nullptr : &it->second;
}

const std::vector<ScriptExtension>&
ScriptingSystem::extensions() const {
    return extensions_;
}

bool ScriptingSystem::validate() const {
    for (const auto& entry : scripts_) {
        const auto& script = entry.second;
        if (entry.first == 0 || script.id != entry.first ||
            script.name.empty()) return false;

        for (const auto& variable : script.variables) {
            if (variable.first.empty()) return false;
            if (const auto* number =
                    std::get_if<double>(&variable.second))
                if (!std::isfinite(*number)) return false;
        }
    }

    for (const auto& command : commands_) {
        if (command.first.empty() ||
            command.second.cost == 0 ||
            !command.second.execute) return false;
    }

    for (const auto& extension : extensions_) {
        if (extension.name.empty()) return false;
        for (const auto& capability : extension.capabilities)
            if (capability.empty()) return false;
    }

    return true;
}

} // namespace cinematic
