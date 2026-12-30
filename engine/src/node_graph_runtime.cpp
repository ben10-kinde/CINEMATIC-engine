#include "cinematic/node_graph_runtime.hpp"

#include <cmath>
#include <utility>

namespace cinematic {
namespace {
bool finite(float v) { return std::isfinite(v); }
bool validVector(GraphVector2 v) { return finite(v.x) && finite(v.y); }
bool validVector(GraphVector3 v) {
    return finite(v.x) && finite(v.y) && finite(v.z);
}
bool validColor(GraphColor v) {
    return finite(v.r) && finite(v.g) && finite(v.b) && finite(v.a);
}
}

bool NodeGraphRuntime::valueMatches(NodePinType type, const NodeValue& value) {
    switch (type) {
    case NodePinType::Float:
        return std::holds_alternative<float>(value) &&
               finite(std::get<float>(value));
    case NodePinType::Integer:
        return std::holds_alternative<std::int64_t>(value);
    case NodePinType::Boolean:
        return std::holds_alternative<bool>(value);
    case NodePinType::Vector2:
        return std::holds_alternative<GraphVector2>(value) &&
               validVector(std::get<GraphVector2>(value));
    case NodePinType::Vector3:
        return std::holds_alternative<GraphVector3>(value) &&
               validVector(std::get<GraphVector3>(value));
    case NodePinType::Color:
        return std::holds_alternative<GraphColor>(value) &&
               validColor(std::get<GraphColor>(value));
    case NodePinType::Geometry:
    case NodePinType::Material:
    case NodePinType::Texture:
    case NodePinType::Shader:
        return std::holds_alternative<std::uint64_t>(value);
    }
    return false;
}

bool NodeGraphRuntime::registerOperation(
    const std::string& name, NodeEvaluationFunction operation) {
    if (name.empty() || !operation || operations_.count(name)) return false;
    operations_.emplace(name, std::move(operation));
    return true;
}

bool NodeGraphRuntime::unregisterOperation(const std::string& name) {
    return operations_.erase(name) != 0;
}

void NodeGraphRuntime::clearOperations() {
    operations_.clear();
}

void NodeGraphRuntime::registerBuiltins() {
    clearOperations();
    registerOperation("Float Constant",
        [](const GraphNode&, const NodeInputValues&, NodeOutputValues& out,
           std::string* error) {
            if (out.count("Value")) {
                if (error) *error = "Output map must be empty";
                return false;
            }
            out.emplace("Value", 0.0f);
            return true;
        });
    registerOperation("Float Add",
        [](const GraphNode&, const NodeInputValues& in, NodeOutputValues& out,
           std::string* error) {
            const auto a = in.find("A"), b = in.find("B");
            if (a == in.end() || b == in.end() ||
                !std::holds_alternative<float>(a->second) ||
                !std::holds_alternative<float>(b->second)) {
                if (error) *error = "Float Add requires float inputs A and B";
                return false;
            }
            const float value = std::get<float>(a->second) +
                                std::get<float>(b->second);
            if (!finite(value)) {
                if (error) *error = "Float Add produced a non-finite value";
                return false;
            }
            out.emplace("Value", value);
            return true;
        });
    registerOperation("Float Multiply",
        [](const GraphNode&, const NodeInputValues& in, NodeOutputValues& out,
           std::string* error) {
            const auto a = in.find("A"), b = in.find("B");
            if (a == in.end() || b == in.end() ||
                !std::holds_alternative<float>(a->second) ||
                !std::holds_alternative<float>(b->second)) {
                if (error) *error = "Float Multiply requires float inputs A and B";
                return false;
            }
            const float value = std::get<float>(a->second) *
                                std::get<float>(b->second);
            if (!finite(value)) {
                if (error) *error = "Float Multiply produced a non-finite value";
                return false;
            }
            out.emplace("Value", value);
            return true;
        });
}

NodeEvaluationResult NodeGraphRuntime::evaluate(const NodeGraph& graph) const {
    NodeEvaluationResult result;
    if (!graph.validate()) {
        result.error = "Node graph validation failed";
        return result;
    }
    std::vector<std::uint64_t> order;
    if (!graph.topologicalOrder(order)) {
        result.error = "Node graph contains a cycle";
        return result;
    }

    std::unordered_map<std::uint64_t, NodeOutputValues> staged;
    for (const auto id : order) {
        const auto* node = graph.findNode(id);
        if (!node) {
            result.error = "Node disappeared during evaluation";
            return result;
        }
        const auto operation = operations_.find(node->definition.name);
        if (operation == operations_.end()) {
            result.error = "No operation registered for node: " +
                           node->definition.name;
            return result;
        }

        NodeInputValues inputs;
        for (const auto& connection : graph.connections()) {
            if (connection.destinationNode != id) continue;
            const auto source = staged.find(connection.sourceNode);
            if (source == staged.end()) {
                result.error = "Connected source was not evaluated";
                return result;
            }
            const auto value = source->second.find(connection.sourcePin);
            if (value == source->second.end()) {
                result.error = "Source operation did not produce pin: " +
                               connection.sourcePin;
                return result;
            }
            inputs.emplace(connection.destinationPin, value->second);
        }

        NodeOutputValues outputs;
        std::string operationError;
        if (!operation->second(*node, inputs, outputs, &operationError)) {
            result.error = operationError.empty()
                ? "Node operation failed: " + node->definition.name
                : operationError;
            return result;
        }
        for (const auto& pin : node->definition.outputs) {
            const auto value = outputs.find(pin.name);
            if (value == outputs.end() || !valueMatches(pin.type, value->second)) {
                result.error = "Missing or invalid output pin: " + pin.name;
                return result;
            }
        }
        if (outputs.size() != node->definition.outputs.size()) {
            result.error = "Operation returned undeclared output pins";
            return result;
        }
        staged.emplace(id, std::move(outputs));
    }

    result.outputs = std::move(staged);
    result.success = true;
    return result;
}

} // namespace cinematic
