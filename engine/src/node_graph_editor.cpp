#include "cinematic/node_graph_editor.hpp"

#include <algorithm>
#include <cmath>

namespace cinematic {

bool NodeGraphEditor::finitePoint(GraphPoint p) {
    return std::isfinite(p.x) && std::isfinite(p.y);
}

std::uint64_t NodeGraphEditor::createNode(
    const NodeDefinition& definition, GraphPoint position) {
    if (!finitePoint(position)) return 0;
    const auto id = graph_.addNode(definition);
    if (!id) return 0;
    positions_[id] = position;
    return id;
}

bool NodeGraphEditor::deleteNode(std::uint64_t id) {
    if (!graph_.removeNode(id)) return false;
    positions_.erase(id);
    selection_.erase(
        std::remove(selection_.begin(), selection_.end(), id),
        selection_.end());
    return true;
}

bool NodeGraphEditor::moveNode(std::uint64_t id, GraphPoint position) {
    if (!graph_.findNode(id) || !finitePoint(position)) return false;
    positions_[id] = position;
    return true;
}

bool NodeGraphEditor::nodePosition(
    std::uint64_t id, GraphPoint& position) const {
    const auto it = positions_.find(id);
    if (it == positions_.end()) return false;
    position = it->second;
    return true;
}

bool NodeGraphEditor::select(std::uint64_t id, bool additive) {
    if (!graph_.findNode(id)) return false;
    if (!additive) selection_.clear();
    if (std::find(selection_.begin(), selection_.end(), id) == selection_.end())
        selection_.push_back(id);
    return true;
}

void NodeGraphEditor::clearSelection() {
    selection_.clear();
}

bool NodeGraphEditor::deleteSelection() {
    if (selection_.empty()) return false;
    const auto selected = selection_;
    bool removed = false;
    for (const auto id : selected) removed = deleteNode(id) || removed;
    return removed;
}

bool NodeGraphEditor::connect(
    std::uint64_t source, const std::string& output,
    std::uint64_t destination, const std::string& input) {
    return graph_.connect(source, output, destination, input);
}

bool NodeGraphEditor::disconnectInput(
    std::uint64_t destination, const std::string& input) {
    return graph_.disconnectInput(destination, input);
}

bool NodeGraphEditor::setView(GraphPoint pan, float zoom) {
    if (!finitePoint(pan) || !std::isfinite(zoom) ||
        zoom < 0.1f || zoom > 4.0f) return false;
    view_.pan = pan;
    view_.zoom = zoom;
    return true;
}

GraphPoint NodeGraphEditor::canvasToGraph(GraphPoint p) const {
    return {(p.x - view_.pan.x) / view_.zoom,
            (p.y - view_.pan.y) / view_.zoom};
}

GraphPoint NodeGraphEditor::graphToCanvas(GraphPoint p) const {
    return {p.x * view_.zoom + view_.pan.x,
            p.y * view_.zoom + view_.pan.y};
}

bool NodeGraphEditor::validate() const {
    if (!graph_.validate() || positions_.size() != graph_.nodeCount())
        return false;
    for (const auto& node : graph_.nodes()) {
        const auto it = positions_.find(node.id);
        if (it == positions_.end() || !finitePoint(it->second)) return false;
    }
    for (const auto id : selection_) {
        if (!graph_.findNode(id)) return false;
    }
    return finitePoint(view_.pan) && std::isfinite(view_.zoom) &&
           view_.zoom >= 0.1f && view_.zoom <= 4.0f;
}

} // namespace cinematic
