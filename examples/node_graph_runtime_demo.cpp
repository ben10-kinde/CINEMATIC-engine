#include "cinematic/node_graph_runtime.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

using namespace cinematic;

int main() {
    NodeGraph graph;
    NodeDefinition two;
    two.name = "Constant Two";
    two.outputs = {{"Value", NodePinType::Float}};
    NodeDefinition three = two;
    three.name = "Constant Three";
    NodeDefinition add;
    add.name = "Float Add";
    add.inputs = {{"A", NodePinType::Float}, {"B", NodePinType::Float}};
    add.outputs = {{"Value", NodePinType::Float}};
    NodeDefinition multiply;
    multiply.name = "Float Multiply";
    multiply.inputs = {{"A", NodePinType::Float}, {"B", NodePinType::Float}};
    multiply.outputs = {{"Value", NodePinType::Float}};

    const auto a = graph.addNode(two);
    const auto b = graph.addNode(three);
    const auto sum = graph.addNode(add);
    const auto product = graph.addNode(multiply);
    assert(a && b && sum && product);
    assert(graph.connect(a, "Value", sum, "A"));
    assert(graph.connect(b, "Value", sum, "B"));
    assert(graph.connect(sum, "Value", product, "A"));
    assert(graph.connect(a, "Value", product, "B"));

    NodeGraphRuntime runtime;
    runtime.registerBuiltins();
    assert(runtime.registerOperation("Constant Two",
        [](const GraphNode&, const NodeInputValues&, NodeOutputValues& out,
           std::string*) { out.emplace("Value", 2.0f); return true; }));
    assert(runtime.registerOperation("Constant Three",
        [](const GraphNode&, const NodeInputValues&, NodeOutputValues& out,
           std::string*) { out.emplace("Value", 3.0f); return true; }));

    const auto result = runtime.evaluate(graph);
    assert(result.success);
    assert(std::fabs(std::get<float>(result.outputs.at(sum).at("Value")) - 5.0f) < 1e-6f);
    assert(std::fabs(std::get<float>(result.outputs.at(product).at("Value")) - 10.0f) < 1e-6f);

    NodeGraph unsupported;
    NodeDefinition unknown;
    unknown.name = "Unregistered";
    unknown.outputs = {{"Value", NodePinType::Float}};
    assert(unsupported.addNode(unknown));
    const auto rejected = runtime.evaluate(unsupported);
    assert(!rejected.success && !rejected.error.empty());

    std::cout << "Node graph runtime: typed topological evaluation (2 + 3) * 2 = 10 and deterministic errors passed.\\n";
    return 0;
}
