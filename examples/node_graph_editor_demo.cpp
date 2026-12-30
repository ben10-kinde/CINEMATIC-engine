#include "cinematic/node_graph_editor.hpp"

#include <cmath>
#include <iostream>
#include <limits>

using namespace cinematic;

static bool check(bool value, const char* label) {
    std::cout << (value ? "PASS: " : "FAIL: ") << label << '\n';
    return value;
}

int main() {
    NodeGraph graph;
    NodeGraphEditor editor(graph);

    NodeDefinition source;
    source.name = "Float";
    source.outputs = {{"Value", NodePinType::Float}};
    NodeDefinition sink;
    sink.name = "Output";
    sink.inputs = {{"Value", NodePinType::Float}};

    bool ok = true;
    const auto a = editor.createNode(source, {40, 60});
    const auto b = editor.createNode(sink, {260, 60});
    ok &= check(a && b && editor.validate(), "create positioned nodes");
    ok &= check(editor.connect(a, "Value", b, "Value"),
                "author typed node connection");

    GraphPoint p{};
    ok &= check(editor.moveNode(b, {300, 90}) &&
                editor.nodePosition(b, p) && p.x == 300 && p.y == 90,
                "move and query node position");

    ok &= check(editor.select(a) && editor.select(b, true) &&
                editor.selection().size() == 2,
                "multi-select graph nodes");

    ok &= check(editor.setView({12, 24}, 2.0f),
                "set canvas pan and zoom");
    const auto canvas = editor.graphToCanvas({10, 20});
    const auto graphPoint = editor.canvasToGraph(canvas);
    ok &= check(std::fabs(graphPoint.x - 10) < 1e-5f &&
                std::fabs(graphPoint.y - 20) < 1e-5f,
                "canvas coordinate round trip");

    ok &= check(!editor.setView({0, 0}, 0.0f) &&
                !editor.moveNode(a, {std::numeric_limits<float>::infinity(), 0}),
                "reject invalid editor geometry");

    ok &= check(editor.deleteSelection() && graph.nodeCount() == 0 &&
                graph.connectionCount() == 0 && editor.validate(),
                "delete selection and dependent links");

    return ok ? 0 : 1;
}
