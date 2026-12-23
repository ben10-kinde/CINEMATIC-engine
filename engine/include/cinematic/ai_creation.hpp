#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace cinematic::ai {

struct Vec3 {
    float x = 0, y = 0, z = 0;
};

struct SceneObject {
    std::string name;
    std::string assetId;
    std::vector<std::string> tags;
    Vec3 position;
    Vec3 rotation;
    Vec3 scale{1, 1, 1};
};

struct SceneRequest {
    std::string description;
    std::size_t objectCount = 1;
    float spacing = 2;
    std::uint32_t seed = 1;
};

struct SceneSuggestion {
    std::vector<SceneObject> objects;
    std::string explanation;
    bool valid() const;
};

enum class CommandType {
    Unknown,
    CreateObject,
    DeleteObject,
    MoveObject,
    RotateObject,
    ScaleObject,
    SelectObject,
    SaveProject
};

struct EditorCommand {
    CommandType type = CommandType::Unknown;
    std::string target;
    Vec3 value;
    bool valid() const;
};

class CommandInterpreter {
public:
    EditorCommand parse(const std::string& text) const;
};

class AssetTagger {
public:
    std::vector<std::string> suggestTags(
        const std::string& name,
        const std::string& description
    ) const;

    void addTag(const std::string& assetId, const std::string& tag);
    std::vector<std::string> tags(const std::string& assetId) const;
    std::vector<std::string> search(const std::string& tag) const;

private:
    std::unordered_map<std::string, std::vector<std::string>> tags_;
};

struct LayoutSettings {
    Vec3 origin;
    float spacing = 2;
    std::size_t columns = 3;
    bool center = true;
};

class SceneGenerator {
public:
    SceneSuggestion generate(
        const SceneRequest& request,
        const LayoutSettings& layout = {}
    ) const;
};

enum class TaskState {
    Pending,
    Running,
    Completed,
    Failed,
    Cancelled
};

struct AITask {
    std::uint64_t id = 0;
    std::string description;
    TaskState state = TaskState::Pending;
};

class TaskQueue {
public:
    std::uint64_t enqueue(const std::string& description);
    bool start(std::uint64_t id);
    bool complete(std::uint64_t id);
    bool fail(std::uint64_t id);
    bool cancel(std::uint64_t id);

    const AITask* find(std::uint64_t id) const;
    std::size_t size() const;

private:
    std::uint64_t nextId_ = 1;
    std::vector<AITask> tasks_;
};

} // namespace cinematic::ai
