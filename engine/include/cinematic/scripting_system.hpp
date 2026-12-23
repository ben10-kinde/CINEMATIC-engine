#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <variant>
#include <vector>

namespace cinematic {

using ScriptValue = std::variant<bool, double, std::string>;

struct ScriptInstance {
    std::uint64_t id = 0;
    std::string name;
    bool running = false;
    std::uint64_t remainingBudget = 0;
    std::map<std::string, ScriptValue> variables;
};

struct ScriptCommand {
    std::string name;
    std::uint64_t cost = 1;
    std::function<bool(ScriptInstance&,
                       const std::vector<ScriptValue>&)> execute;
};

struct ScriptExtension {
    std::string name;
    std::vector<std::string> capabilities;
    bool enabled = true;
};

class ScriptingSystem {
public:
    bool registerCommand(const ScriptCommand& command);
    bool registerExtension(const ScriptExtension& extension);

    bool createScript(std::uint64_t id,
                      const std::string& name,
                      std::uint64_t budget);

    bool start(std::uint64_t id);
    bool stop(std::uint64_t id);

    bool setVariable(std::uint64_t id,
                     const std::string& name,
                     const ScriptValue& value);

    const ScriptValue* getVariable(std::uint64_t id,
                                   const std::string& name) const;

    bool execute(std::uint64_t id,
                 const std::string& command,
                 const std::vector<ScriptValue>& arguments = {});

    bool hasCapability(const std::string& extension,
                       const std::string& capability) const;

    const ScriptInstance* getScript(std::uint64_t id) const;
    const std::vector<ScriptExtension>& extensions() const;
    bool validate() const;

private:
    std::map<std::uint64_t, ScriptInstance> scripts_;
    std::map<std::string, ScriptCommand> commands_;
    std::vector<ScriptExtension> extensions_;
};

} // namespace cinematic
