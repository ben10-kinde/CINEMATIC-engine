#include "cinematic/render_graph.hpp"

#include <iostream>
#include <string>
#include <vector>

using namespace cinematic;

static bool check(bool condition, const std::string& message) {
    if (!condition)
        std::cerr << "FAIL: " << message << '\n';
    else
        std::cout << "PASS: " << message << '\n';

    return condition;
}

int main() {
    bool ok = true;
    std::vector<std::string> executed;

    RenderGraph graph;

    ok &= check(graph.addResource("geometry", 1024),
                "geometry resource registration");
    ok &= check(graph.addResource("shadow_map", 2048),
                "shadow resource registration");
    ok &= check(graph.addResource("lighting", 4096),
                "lighting resource registration");
    ok &= check(graph.addResource("final_color", 4096),
                "output resource registration");

    ok &= check(graph.addPass(
        "Geometry",
        {{"geometry", GraphAccess::Write}},
        [&]() {
            executed.push_back("Geometry");
            return true;
        }), "geometry pass registration");

    ok &= check(graph.addPass(
        "Shadows",
        {{"geometry", GraphAccess::Read},
         {"shadow_map", GraphAccess::Write}},
        [&]() {
            executed.push_back("Shadows");
            return true;
        }), "shadow pass registration");

    ok &= check(graph.addPass(
        "Lighting",
        {{"geometry", GraphAccess::Read},
         {"shadow_map", GraphAccess::Read},
         {"lighting", GraphAccess::Write}},
        [&]() {
            executed.push_back("Lighting");
            return true;
        }), "lighting pass registration");

    ok &= check(graph.addPass(
        "PostProcess",
        {{"lighting", GraphAccess::Read},
         {"final_color", GraphAccess::Write}},
        [&]() {
            executed.push_back("PostProcess");
            return true;
        }), "post-process pass registration");

    ok &= check(graph.compile(), "render graph compilation");
    ok &= check(graph.compiled(), "compiled state");

    const auto& order = graph.executionOrder();

    ok &= check(order.size() == 4, "all passes scheduled");
    ok &= check(
        order.size() == 4 &&
        order[0] == "Geometry" &&
        order[1] == "Shadows" &&
        order[2] == "Lighting" &&
        order[3] == "PostProcess",
        "resource dependency ordering");

    ok &= check(graph.execute(), "render graph execution");
    ok &= check(executed.size() == 4, "execution callbacks invoked");

    ok &= check(graph.lifetimes().size() == 4,
                "resource lifetime tracking");

    RenderGraph duplicate;
    duplicate.addResource("color");
    ok &= check(!duplicate.addResource("color"),
                "duplicate resource rejected");

    RenderGraph invalid;
    invalid.addResource("color");
    ok &= check(!invalid.addPass(
        "Invalid",
        {{"missing", GraphAccess::Read}}),
        "unknown resource rejected");

    RenderGraph cycle;
    cycle.addResource("a");
    cycle.addResource("b");

    cycle.addPass("A", {{"a", GraphAccess::Write}});
    cycle.addPass("B", {{"b", GraphAccess::Write}});

    cycle.addDependency("A", "B");
    cycle.addDependency("B", "A");

    ok &= check(!cycle.compile(),
                "circular dependency detection");

    RenderGraph failed;
    failed.addResource("output");

    failed.addPass(
        "FailingPass",
        {{"output", GraphAccess::Write}},
        []() { return false; });

    ok &= check(failed.compile(),
                "failing graph compiles");
    ok &= check(!failed.execute(),
                "execution failure propagation");

    graph.clear();

    ok &= check(graph.passCount() == 0 &&
                graph.resourceCount() == 0 &&
                !graph.compiled(),
                "graph reset");

    if (!ok) {
        std::cerr << "\nRENDER GRAPH REGRESSION FAILED\n";
        return 1;
    }

    std::cout << "\nRENDER GRAPH REGRESSION PASSED\n";
    return 0;
}
