#include "cinematic/node_graph_runtime.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

using namespace cinematic;

int main() {
    NodeGraph graph;
    NodeDefinition constant;
    constant.name = "Float Constant";
    constant.outputs = {{"Value", NodePinType::Float}};
    NodeDefinition add;
    add.name = "Float Add";
    add.inputs = {{"A", NodePinType::Float}, {"B", NodePinType::Float}};
    add.outputs = {{"Value", NodePinType::Float}};
    NodeDefinition multiply;
    multiply.name = "Float Multiply";
    multiply.inputs = {{"A", NodePinType::Float}, {"B", NodePinType::Float}};
    multiply.outputs = {{"Value", NodePinType::Float}};

    const auto a = graph.addNode(constant);
    const auto b = graph.addNode(constant);
    const auto sum = graph.addNode(add);
    const auto product = graph.addNode(multiply);
    assert(a && b && sum && product);
    assert(graph.connect(a, "Value", sum, "A"));
    assert(graph.connect(b, "Value", sum, "B"));
    assert(graph.connect(sum, "Value", product, "A"));
    assert(graph.connect(a, "Value", product, "B"));

    NodeGraphRuntime runtime;
    runtime.registerBuiltins();
    const auto result = runtime.evaluate(graph);
    assert(result.success);
    assert(std::fabs(std::get<float>(result.outputs.at(product).at("Value"))) < 1e-6f);

    NodeGraph unsupported;
    NodeDefinition unknown;
    unknown.name = "Unregistered";
    unknown.outputs = {{"Value", NodePinType::Float}};
    assert(unsupported.addNode(unknown));
    const auto rejected = runtime.evaluate(unsupported);
    assert(!rejected.success && !rejected.error.empty());

    std::cout << "Node graph runtime: topological evaluation and deterministic errors passed.\n";
    return 0;
}
