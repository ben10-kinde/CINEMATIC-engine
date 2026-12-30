#include "cinematic/node_graph.hpp"

#include <iostream>
#include <string>
#include <vector>

using namespace cinematic;

static bool check(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        return false;
    }

    std::cout << "PASS: " << message << '\n';
    return true;
}

int main() {
    bool ok = true;
    NodeGraph graph;

    NodeDefinition generator;
    generator.name = "GeometryGenerator";
    generator.category = "Geometry";
    generator.outputs = {
        {"Geometry", NodePinType::Geometry}
    };

    NodeDefinition transform;
    transform.name = "TransformGeometry";
    transform.category = "Geometry";
    transform.inputs = {
        {"Geometry", NodePinType::Geometry},
        {"Offset", NodePinType::Vector3}
    };
    transform.outputs = {
        {"Geometry", NodePinType::Geometry}
    };

    NodeDefinition output;
    output.name = "GeometryOutput";
    output.category = "Output";
    output.inputs = {
        {"Geometry", NodePinType::Geometry}
    };

    NodeDefinition vector;
    vector.name = "VectorValue";
    vector.category = "Input";
    vector.outputs = {
        {"Value", NodePinType::Vector3}
    };

    NodeDefinition wrongType;
    wrongType.name = "FloatValue";
    wrongType.category = "Input";
    wrongType.outputs = {
        {"Value", NodePinType::Float}
    };

    const auto a = graph.addNode(generator);
    const auto b = graph.addNode(transform);
    const auto c = graph.addNode(output);
    const auto d = graph.addNode(vector);
    const auto e = graph.addNode(wrongType);

    ok &= check(
        a && b && c && d && e && graph.nodeCount() == 5,
        "node creation and registration"
    );

    ok &= check(
        graph.connect(a, "Geometry", b, "Geometry"),
        "geometry connection"
    );

    ok &= check(
        graph.connect(d, "Value", b, "Offset"),
        "vector input connection"
    );

    ok &= check(
        graph.connect(b, "Geometry", c, "Geometry"),
        "output connection"
    );

    ok &= check(
        !graph.connect(e, "Value", b, "Offset"),
        "incompatible socket type rejection"
    );

    ok &= check(
        !graph.connect(a, "Geometry", c, "Missing"),
        "missing socket rejection"
    );

    ok &= check(
        !graph.connect(c, "Geometry", a, "Missing"),
        "invalid source socket rejection"
    );

    ok &= check(
        !graph.connect(c, "Geometry", a, "Geometry"),
        "cycle and invalid destination protection"
    );

    ok &= check(
        !graph.connect(a, "Geometry", b, "Geometry"),
        "duplicate input connection rejection"
    );

    std::vector<std::uint64_t> order;

    ok &= check(
        graph.topologicalOrder(order) &&
        order.size() == 5,
        "dependency ordering"
    );

    if (order.size() == 5) {
        auto position = [&](std::uint64_t id) {
            for (std::size_t i = 0; i < order.size(); ++i) {
                if (order[i] == id) return i;
            }
            return order.size();
        };

        ok &= check(
            position(a) < position(b) &&
            position(b) < position(c) &&
            position(d) < position(b),
            "topological dependency correctness"
        );
    }

    ok &= check(
        graph.validate() && !graph.hasCycle(),
        "graph structural validation"
    );

    ok &= check(
        graph.disconnect(a, "Geometry", b, "Geometry") &&
        graph.connectionCount() == 2,
        "connection removal"
    );

    ok &= check(
        graph.removeNode(d) &&
        graph.findNode(d) == nullptr &&
        graph.connectionCount() == 1,
        "node removal and dependent connection cleanup"
    );

    ok &= check(
        graph.validate(),
        "validation after graph modification"
    );

    NodeDefinition invalid;
    invalid.name = "InvalidNode";
    invalid.inputs = {
        {"Value", NodePinType::Float},
        {"Value", NodePinType::Integer}
    };

    ok &= check(
        graph.addNode(invalid) == 0,
        "duplicate socket definition rejection"
    );

    graph.clear();

    ok &= check(
        graph.nodeCount() == 0 &&
        graph.connectionCount() == 0,
        "graph reset"
    );

    if (!ok) {
        std::cerr << "Node graph regression FAILED\n";
        return 1;
    }

    std::cout << "\nNode graph regression PASSED\n";
    return 0;
}
