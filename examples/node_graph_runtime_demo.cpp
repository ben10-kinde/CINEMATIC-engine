#include "cinematic/node_graph_runtime.hpp"
#include "cinematic/node_graph_editor.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>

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

    std::vector<std::uint8_t> encoded;
    assert(graph.serialize(encoded));
    NodeGraph topologyRestored;
    assert(topologyRestored.deserialize(encoded));
    assert(topologyRestored.nodeCount() == graph.nodeCount());
    assert(topologyRestored.connectionCount() == graph.connectionCount());
    assert(topologyRestored.validate());

    const auto result = runtime.evaluate(graph);
    assert(result.success);
    assert(std::fabs(std::get<float>(result.outputs.at(sum).at("Value")) - 5.0f) < 1e-6f);
    assert(std::fabs(std::get<float>(result.outputs.at(product).at("Value")) - 10.0f) < 1e-6f);

    const auto restoredResult = runtime.evaluate(topologyRestored);
    assert(restoredResult.success);
    assert(std::fabs(std::get<float>(
        restoredResult.outputs.at(product).at("Value")) - 10.0f) < 1e-6f);
    auto corruptTopology = encoded;
    corruptTopology[4] = 0xff;
    const auto oldCount = topologyRestored.nodeCount();
    assert(!topologyRestored.deserialize(corruptTopology));
    assert(topologyRestored.nodeCount() == oldCount);

    NodeGraph unsupported;
    NodeDefinition unknown;
    unknown.name = "Unregistered";
    unknown.outputs = {{"Value", NodePinType::Float}};
    assert(unsupported.addNode(unknown));
    const auto rejected = runtime.evaluate(unsupported);
    assert(!rejected.success && !rejected.error.empty());

    NodeGraph editorGraph;
    NodeGraphEditor editor(editorGraph);
    const auto left = editor.createNode(two, {24.0f, 48.0f});
    const auto right = editor.createNode(add, {280.0f, 48.0f});
    assert(left && right && editor.connect(left, "Value", right, "A"));
    assert(editor.select(right));
    assert(editor.setView({16.0f, -8.0f}, 1.5f));
    std::string layout;
    assert(editor.saveLayout(layout));
    NodeGraph restoredGraph;
    NodeGraphEditor restored(restoredGraph);
    const auto restoredLeft = restored.createNode(two, {});
    const auto restoredRight = restored.createNode(add, {});
    assert(restoredLeft == left && restoredRight == right);
    assert(restored.connect(restoredLeft, "Value", restoredRight, "A"));
    assert(restored.loadLayout(layout) && restored.validate());
    GraphPoint restoredPosition;
    assert(restored.nodePosition(right, restoredPosition));
    assert(std::fabs(restoredPosition.x - 280.0f) < 1e-6f);
    assert(restored.selection().size() == 1 && restored.selection()[0] == right);
    const auto oldZoom = restored.view().zoom;
    std::string corrupt = layout;
    corrupt[0] = 'X';
    assert(!restored.loadLayout(corrupt));
    assert(std::fabs(restored.view().zoom - oldZoom) < 1e-6f);

    std::cout << "Node graph runtime: typed topological evaluation (2 + 3) * 2 = 10 and deterministic errors passed.\\n";
    return 0;
}
