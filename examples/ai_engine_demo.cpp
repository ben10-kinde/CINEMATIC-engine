#include "cinematic/ai_engine.hpp"

#include <cassert>
#include <iostream>

using namespace cinematic::ai;

int main() {
    AIEngine engine;
    Plan plan;
    std::string error;
    assert(engine.createPlan({"please create a cube", ProviderKind::Local}, plan, error));
    assert(plan.valid() && plan.actions.size() == 1);
    assert(plan.actions.front().kind == ActionKind::CreateCube);
    assert(plan.actions.front().script == "create_cube");

    assert(engine.createPlan({"duplicate selected object", ProviderKind::Local}, plan, error));
    assert(plan.actions.front().kind == ActionKind::DuplicateSelected);

    assert(!engine.createPlan({"invent a complete animated city", ProviderKind::Local}, plan, error));
    assert(!error.empty());

    assert(!engine.createPlan({"generate a scene", ProviderKind::Cloud}, plan, error));
    assert(error.find("not configured") != std::string::npos);

    AIEngine cloud;
    cloud.setCloudTransport([](const std::string&, std::string& response, std::string&) {
        response = "untrusted provider text";
        return true;
    });
    assert(!cloud.createPlan({"generate a scene", ProviderKind::Cloud}, plan, error));
    assert(error.find("no trusted plan decoder") != std::string::npos);

    std::cout << "AI engine: offline planning, allow-list validation and safe cloud boundary passed.\n";
    return 0;
}
