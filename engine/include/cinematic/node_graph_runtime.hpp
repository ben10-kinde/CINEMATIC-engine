#pragma once

#include "cinematic/node_graph.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace cinematic {

struct GraphVector2 { float x{}, y{}; };
struct GraphVector3 { float x{}, y{}, z{}; };
struct GraphColor { float r{}, g{}, b{}, a{1.0f}; };

using NodeValue = std::variant<float, std::int64_t, bool,
                               GraphVector2, GraphVector3, GraphColor,
                               std::uint64_t>;

using NodeInputValues = std::map<std::string, NodeValue>;
using NodeOutputValues = std::map<std::string, NodeValue>;
using NodeEvaluationFunction = std::function<bool(
    const GraphNode&, const NodeInputValues&, NodeOutputValues&, std::string*)>;

struct NodeEvaluationResult {
    bool success{false};
    std::string error;
    std::unordered_map<std::uint64_t, NodeOutputValues> outputs;
};

// Evaluates an acyclic NodeGraph in topological order. Operations are explicitly
// registered by node-definition name; unknown nodes and type mismatches fail
// deterministically without publishing a partial result.
class NodeGraphRuntime {
public:
    bool registerOperation(const std::string& nodeName,
                           NodeEvaluationFunction operation);
    bool unregisterOperation(const std::string& nodeName);
    void clearOperations();

    void registerBuiltins();
    NodeEvaluationResult evaluate(const NodeGraph& graph) const;

private:
    static bool valueMatches(NodePinType type, const NodeValue& value);
    std::unordered_map<std::string, NodeEvaluationFunction> operations_;
};

} // namespace cinematic
