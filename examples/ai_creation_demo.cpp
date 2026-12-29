#include "cinematic/ai_creation.hpp"

#include <cstdlib>
#include <iostream>

using namespace cinematic::ai;

static void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

int main() {
    SceneRequest request;
    request.description = "Create a forest environment";
    request.objectCount = 20;

    LayoutSettings layout;
    layout.columns = 5;
    layout.spacing = 3;

    SceneGenerator generator;
    SceneSuggestion scene = generator.generate(request, layout);

    check(scene.valid(), "scene generation");
    check(scene.objects.size() == 20, "generated object count");
    check(scene.objects[0].name == "tree_1", "generated object naming");

    SceneRequest cityRequest;
    cityRequest.description = "city skyline";
    cityRequest.objectCount = 8;
    cityRequest.spacing = 4.0f;
    const auto city = generator.generate(cityRequest);
    check(city.valid() && city.objects.size() == 8,
          "city scene layout generation");
    check(city.objects.front().assetId == "building",
          "city prompt category selection");

    SceneRequest spaceRequest;
    spaceRequest.description = "space scene";
    spaceRequest.objectCount = 4;
    const auto space = generator.generate(spaceRequest);
    check(space.valid() && space.objects.front().assetId == "planet",
          "space prompt category selection");

    SceneRequest invalidRequest;
    invalidRequest.description = "invalid";
    invalidRequest.objectCount = 0;
    check(!generator.generate(invalidRequest).valid(),
          "invalid generated scene request rejected");

    CommandInterpreter interpreter;

    auto move = interpreter.parse("move camera");
    check(move.type == CommandType::MoveObject, "move command");
    check(move.target == "camera", "move target");

    auto create = interpreter.parse("create cube");
    check(create.type == CommandType::CreateObject, "create command");

    auto save = interpreter.parse("save project");
    check(save.type == CommandType::SaveProject, "save command");
    check(save.valid(), "save command validation");

    check(!interpreter.parse("unknown operation").valid(),
          "unknown command rejection");

    AssetTagger tagger;
    auto suggestions = tagger.suggestTags(
        "Forest Tree",
        "A collection of trees and natural scenery"
    );

    check(!suggestions.empty(), "automatic tag suggestions");

    tagger.addTag("asset_001", "nature");
    tagger.addTag("asset_001", "tree");
    tagger.addTag("asset_002", "nature");

    check(tagger.tags("asset_001").size() == 2, "asset tags");
    check(tagger.search("nature").size() == 2, "asset tag search");

    TaskQueue queue;
    const auto first = queue.enqueue("Generate environment");
    const auto second = queue.enqueue("Analyze assets");

    check(first != 0 && second != 0, "task creation");
    check(queue.start(first), "task start");
    check(queue.complete(first), "task completion");
    check(queue.find(first)->state == TaskState::Completed,
          "completed state");

    check(queue.cancel(second), "task cancellation");
    check(queue.find(second)->state == TaskState::Cancelled,
          "cancelled state");

    check(!queue.start(first), "completed task cannot restart");

    std::cout << "Generated scene objects: "
              << scene.objects.size() << '\n';
    std::cout << "Tagged assets: "
              << tagger.search("nature").size() << '\n';
    std::cout << "AI tasks: " << queue.size() << '\n';
    std::cout << "AI creation foundation regression passed\n";

    return 0;
}
