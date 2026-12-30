#include "cinematic/ai_creation.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>

namespace cinematic::ai {

namespace {

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
    return value;
}

bool contains(const std::string& text, const std::string& word) {
    return text.find(word) != std::string::npos;
}

bool finite(Vec3 v) {
    return std::isfinite(v.x) &&
           std::isfinite(v.y) &&
           std::isfinite(v.z);
}

}

bool SceneSuggestion::valid() const {
    for (const auto& object : objects) {
        if (object.name.empty() || !finite(object.position) ||
            !finite(object.rotation) || !finite(object.scale))
            return false;

        if (object.scale.x <= 0 ||
            object.scale.y <= 0 ||
            object.scale.z <= 0)
            return false;
    }

    return !objects.empty();
}

bool EditorCommand::valid() const {
    return type != CommandType::Unknown &&
           (type == CommandType::SaveProject ||
            type == CommandType::CreateObject ||
            !target.empty());
}

EditorCommand CommandInterpreter::parse(
    const std::string& input
) const {
    const std::string text = lower(input);
    EditorCommand result;

    if (text.empty()) return result;

    if (contains(text, "create") || contains(text, "add")) {
        result.type = CommandType::CreateObject;
    } else if (contains(text, "delete") || contains(text, "remove")) {
        result.type = CommandType::DeleteObject;
    } else if (contains(text, "move") || contains(text, "translate")) {
        result.type = CommandType::MoveObject;
    } else if (contains(text, "rotate")) {
        result.type = CommandType::RotateObject;
    } else if (contains(text, "scale")) {
        result.type = CommandType::ScaleObject;
    } else if (contains(text, "select")) {
        result.type = CommandType::SelectObject;
    } else if (contains(text, "save")) {
        result.type = CommandType::SaveProject;
        return result;
    } else {
        return result;
    }

    const std::size_t separator = text.find_last_of(' ');
    if (separator != std::string::npos)
        result.target = text.substr(separator + 1);

    return result;
}

std::vector<std::string> AssetTagger::suggestTags(
    const std::string& name,
    const std::string& description
) const {
    const std::string text = lower(name + " " + description);
    std::vector<std::string> result;

    const std::pair<const char*, const char*> rules[] = {
        {"tree", "nature"},
        {"forest", "nature"},
        {"rock", "stone"},
        {"mountain", "terrain"},
        {"water", "liquid"},
        {"ocean", "liquid"},
        {"car", "vehicle"},
        {"character", "character"},
        {"building", "architecture"},
        {"house", "architecture"},
        {"light", "lighting"},
        {"camera", "camera"},
        {"fire", "effect"},
        {"smoke", "effect"}
    };

    for (const auto& rule : rules) {
        if (contains(text, rule.first) &&
            std::find(result.begin(), result.end(), rule.second)
                == result.end()) {
            result.emplace_back(rule.second);
        }
    }

    if (result.empty()) result.emplace_back("unclassified");

    return result;
}

void AssetTagger::addTag(
    const std::string& assetId,
    const std::string& tag
) {
    if (assetId.empty() || tag.empty()) return;

    auto& list = tags_[assetId];

    if (std::find(list.begin(), list.end(), tag) == list.end())
        list.push_back(tag);
}

std::vector<std::string> AssetTagger::tags(
    const std::string& assetId
) const {
    auto it = tags_.find(assetId);
    return it == tags_.end()
        ? std::vector<std::string>{}
        : it->second;
}

std::vector<std::string> AssetTagger::search(
    const std::string& tag
) const {
    std::vector<std::string> results;

    for (const auto& entry : tags_) {
        if (std::find(entry.second.begin(), entry.second.end(), tag)
            != entry.second.end()) {
            results.push_back(entry.first);
        }
    }

    std::sort(results.begin(), results.end());
    return results;
}

SceneSuggestion SceneGenerator::generate(
    const SceneRequest& request,
    const LayoutSettings& layout
) const {
    SceneSuggestion result;

    if (request.objectCount == 0 ||
        request.objectCount > 10000 ||
        layout.columns == 0 ||
        !std::isfinite(request.spacing) ||
        !std::isfinite(layout.spacing) ||
        request.spacing < 0 ||
        layout.spacing < 0 ||
        !finite(layout.origin)) {
        result.explanation = "Invalid scene generation parameters";
        return result;
    }

    const std::string description = lower(request.description);

    std::string category = "object";

    if (contains(description, "forest")) category = "tree";
    else if (contains(description, "city")) category = "building";
    else if (contains(description, "space")) category = "planet";
    else if (contains(description, "village")) category = "house";

    result.objects.reserve(request.objectCount);

    for (std::size_t i = 0; i < request.objectCount; ++i) {
        SceneObject object;
        object.name = category + "_" + std::to_string(i + 1);
        object.assetId = category;

        const std::size_t column = i % layout.columns;
        const std::size_t row = i / layout.columns;

        object.position = {
            layout.origin.x + static_cast<float>(column) * layout.spacing,
            layout.origin.y,
            layout.origin.z + static_cast<float>(row) * layout.spacing
        };

        object.tags.push_back(category);
        object.tags.push_back("procedural");

        result.objects.push_back(object);
    }

    result.explanation =
        "Generated " + std::to_string(result.objects.size()) +
        " objects using the " + category + " scene layout.";

    return result;
}

std::uint64_t TaskQueue::enqueue(const std::string& description) {
    if (description.empty()) return 0;

    const std::uint64_t id = nextId_++;
    tasks_.push_back({id, description, TaskState::Pending});
    return id;
}

const AITask* TaskQueue::find(std::uint64_t id) const {
    auto it = std::find_if(tasks_.begin(), tasks_.end(),
        [id](const AITask& task) { return task.id == id; });

    return it == tasks_.end() ? nullptr : &*it;
}

bool TaskQueue::start(std::uint64_t id) {
    for (auto& task : tasks_) {
        if (task.id == id && task.state == TaskState::Pending) {
            task.state = TaskState::Running;
            return true;
        }
    }
    return false;
}

bool TaskQueue::complete(std::uint64_t id) {
    for (auto& task : tasks_) {
        if (task.id == id && task.state == TaskState::Running) {
            task.state = TaskState::Completed;
            return true;
        }
    }
    return false;
}

bool TaskQueue::fail(std::uint64_t id) {
    for (auto& task : tasks_) {
        if (task.id == id && task.state == TaskState::Running) {
            task.state = TaskState::Failed;
            return true;
        }
    }
    return false;
}

bool TaskQueue::cancel(std::uint64_t id) {
    for (auto& task : tasks_) {
        if (task.id == id &&
            (task.state == TaskState::Pending ||
             task.state == TaskState::Running)) {
            task.state = TaskState::Cancelled;
            return true;
        }
    }
    return false;
}

std::size_t TaskQueue::size() const {
    return tasks_.size();
}

} // namespace cinematic::ai
