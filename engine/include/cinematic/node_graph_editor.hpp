#pragma once

#include "cinematic/node_graph.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace cinematic {

struct GraphPoint { float x{}; float y{}; };
struct GraphViewState { GraphPoint pan{}; float zoom{1.0f}; };

// Stateful graph authoring model shared by touch and desktop canvas front ends.
class NodeGraphEditor {
public:
    explicit NodeGraphEditor(NodeGraph& graph) : graph_(graph) {}

    std::uint64_t createNode(const NodeDefinition& definition, GraphPoint position);
    bool deleteNode(std::uint64_t id);
    bool moveNode(std::uint64_t id, GraphPoint position);
    bool nodePosition(std::uint64_t id, GraphPoint& position) const;
    bool select(std::uint64_t id, bool additive = false);
    void clearSelection();
    const std::vector<std::uint64_t>& selection() const { return selection_; }
    bool deleteSelection();
    bool connect(std::uint64_t source, const std::string& output,
                 std::uint64_t destination, const std::string& input);
    bool disconnectInput(std::uint64_t destination, const std::string& input);
    bool setView(GraphPoint pan, float zoom);
    const GraphViewState& view() const { return view_; }
    GraphPoint canvasToGraph(GraphPoint point) const;
    GraphPoint graphToCanvas(GraphPoint point) const;
    bool validate() const;

    // Stores editor-only state (positions, selection and view); graph topology
    // is serialized independently by NodeGraph. Loading is transactional.
    bool saveLayout(std::string& bytes,
                    std::size_t maximumBytes = 4u * 1024u * 1024u) const;
    bool loadLayout(const std::string& bytes,
                    std::size_t maximumBytes = 4u * 1024u * 1024u);

private:
    static bool finitePoint(GraphPoint point);
    NodeGraph& graph_;
    std::unordered_map<std::uint64_t, GraphPoint> positions_;
    std::vector<std::uint64_t> selection_;
    GraphViewState view_{};
};

} // namespace cinematic
