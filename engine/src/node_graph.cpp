#include "cinematic/node_graph.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <utility>

namespace cinematic {

bool NodeGraph::validDefinition(const NodeDefinition& definition) {
    if (definition.name.empty()) {
        return false;
    }

    std::set<std::string> inputNames;
    std::set<std::string> outputNames;

    for (const auto& pin : definition.inputs) {
        if (pin.name.empty() || !inputNames.insert(pin.name).second) {
            return false;
        }
    }

    for (const auto& pin : definition.outputs) {
        if (pin.name.empty() || !outputNames.insert(pin.name).second) {
            return false;
        }
    }

    return true;
}

std::uint64_t NodeGraph::addNode(
    const NodeDefinition& definition
) {
    if (!validDefinition(definition)) {
        return 0;
    }

    GraphNode node;
    node.id = nextNodeId_++;
    node.definition = definition;

    nodes_.push_back(node);
    return node.id;
}

GraphNode* NodeGraph::findNode(std::uint64_t id) {
    for (auto& node : nodes_) {
        if (node.id == id) {
            return &node;
        }
    }

    return nullptr;
}

const GraphNode* NodeGraph::findNode(std::uint64_t id) const {
    for (const auto& node : nodes_) {
        if (node.id == id) {
            return &node;
        }
    }

    return nullptr;
}

bool NodeGraph::removeNode(std::uint64_t id) {
    if (!findNode(id)) {
        return false;
    }

    nodes_.erase(
        std::remove_if(
            nodes_.begin(),
            nodes_.end(),
            [id](const GraphNode& node) {
                return node.id == id;
            }
        ),
        nodes_.end()
    );

    connections_.erase(
        std::remove_if(
            connections_.begin(),
            connections_.end(),
            [id](const NodeConnection& connection) {
                return connection.sourceNode == id ||
                    connection.destinationNode == id;
            }
        ),
        connections_.end()
    );

    return true;
}

bool NodeGraph::wouldCreateCycle(
    std::uint64_t sourceNode,
    std::uint64_t destinationNode
) const {
    if (sourceNode == destinationNode) {
        return true;
    }

    std::vector<std::uint64_t> pending{destinationNode};
    std::set<std::uint64_t> visited;

    while (!pending.empty()) {
        const auto current = pending.back();
        pending.pop_back();

        if (current == sourceNode) {
            return true;
        }

        if (!visited.insert(current).second) {
            continue;
        }

        for (const auto& connection : connections_) {
            if (connection.sourceNode == current) {
                pending.push_back(connection.destinationNode);
            }
        }
    }

    return false;
}

bool NodeGraph::connect(
    std::uint64_t sourceNode,
    const std::string& sourcePin,
    std::uint64_t destinationNode,
    const std::string& destinationPin
) {
    const auto* source = findNode(sourceNode);
    const auto* destination = findNode(destinationNode);

    if (!source || !destination ||
        sourcePin.empty() || destinationPin.empty()) {
        return false;
    }

    const NodePin* output = nullptr;
    const NodePin* input = nullptr;

    for (const auto& pin : source->definition.outputs) {
        if (pin.name == sourcePin) {
            output = &pin;
            break;
        }
    }

    for (const auto& pin : destination->definition.inputs) {
        if (pin.name == destinationPin) {
            input = &pin;
            break;
        }
    }

    if (!output || !input || output->type != input->type) {
        return false;
    }

    for (const auto& existing : connections_) {
        if (existing.destinationNode == destinationNode &&
            existing.destinationPin == destinationPin) {
            return false;
        }
    }

    if (wouldCreateCycle(sourceNode, destinationNode)) {
        return false;
    }

    connections_.push_back({
        sourceNode,
        sourcePin,
        destinationNode,
        destinationPin
    });

    return true;
}

bool NodeGraph::disconnect(
    std::uint64_t sourceNode,
    const std::string& sourcePin,
    std::uint64_t destinationNode,
    const std::string& destinationPin
) {
    const auto oldSize = connections_.size();

    connections_.erase(
        std::remove_if(
            connections_.begin(),
            connections_.end(),
            [&](const NodeConnection& connection) {
                return connection.sourceNode == sourceNode &&
                    connection.sourcePin == sourcePin &&
                    connection.destinationNode == destinationNode &&
                    connection.destinationPin == destinationPin;
            }
        ),
        connections_.end()
    );

    return connections_.size() != oldSize;
}

bool NodeGraph::disconnectInput(
    std::uint64_t destinationNode,
    const std::string& destinationPin
) {
    const auto oldSize = connections_.size();

    connections_.erase(
        std::remove_if(
            connections_.begin(),
            connections_.end(),
            [&](const NodeConnection& connection) {
                return connection.destinationNode == destinationNode &&
                    connection.destinationPin == destinationPin;
            }
        ),
        connections_.end()
    );

    return connections_.size() != oldSize;
}

bool NodeGraph::hasConnection(
    std::uint64_t sourceNode,
    const std::string& sourcePin,
    std::uint64_t destinationNode,
    const std::string& destinationPin
) const {
    for (const auto& connection : connections_) {
        if (connection.sourceNode == sourceNode &&
            connection.sourcePin == sourcePin &&
            connection.destinationNode == destinationNode &&
            connection.destinationPin == destinationPin) {
            return true;
        }
    }

    return false;
}

bool NodeGraph::topologicalOrder(
    std::vector<std::uint64_t>& result
) const {
    result.clear();

    std::map<std::uint64_t, std::size_t> indegree;

    for (const auto& node : nodes_) {
        indegree[node.id] = 0;
    }

    for (const auto& connection : connections_) {
        if (!indegree.count(connection.sourceNode) ||
            !indegree.count(connection.destinationNode)) {
            return false;
        }

        ++indegree[connection.destinationNode];
    }

    std::vector<std::uint64_t> pending;

    for (const auto& node : nodes_) {
        if (indegree[node.id] == 0) {
            pending.push_back(node.id);
        }
    }

    while (!pending.empty()) {
        const auto current = pending.front();
        pending.erase(pending.begin());

        result.push_back(current);

        for (const auto& connection : connections_) {
            if (connection.sourceNode != current) {
                continue;
            }

            auto& degree = indegree[connection.destinationNode];

            if (--degree == 0) {
                pending.push_back(connection.destinationNode);
            }
        }
    }

    if (result.size() != nodes_.size()) {
        result.clear();
        return false;
    }

    return true;
}

bool NodeGraph::hasCycle() const {
    std::vector<std::uint64_t> order;
    return !topologicalOrder(order);
}

bool NodeGraph::validate() const {
    std::set<std::uint64_t> ids;

    for (const auto& node : nodes_) {
        if (node.id == 0 ||
            !ids.insert(node.id).second ||
            !validDefinition(node.definition)) {
            return false;
        }
    }

    std::set<std::pair<std::uint64_t, std::string>> occupiedInputs;

    for (const auto& connection : connections_) {
        const auto* source = findNode(connection.sourceNode);
        const auto* destination = findNode(connection.destinationNode);

        if (!source || !destination) {
            return false;
        }

        const NodePin* output = nullptr;
        const NodePin* input = nullptr;

        for (const auto& pin : source->definition.outputs) {
            if (pin.name == connection.sourcePin) {
                output = &pin;
                break;
            }
        }

        for (const auto& pin : destination->definition.inputs) {
            if (pin.name == connection.destinationPin) {
                input = &pin;
                break;
            }
        }

        if (!output || !input || output->type != input->type) {
            return false;
        }

        if (!occupiedInputs.insert({
            connection.destinationNode,
            connection.destinationPin
        }).second) {
            return false;
        }
    }

    return !hasCycle();
}

const std::vector<GraphNode>& NodeGraph::nodes() const {
    return nodes_;
}

const std::vector<NodeConnection>& NodeGraph::connections() const {
    return connections_;
}

std::size_t NodeGraph::nodeCount() const {
    return nodes_.size();
}

std::size_t NodeGraph::connectionCount() const {
    return connections_.size();
}

void NodeGraph::clear() {
    nodes_.clear();
    connections_.clear();
    nextNodeId_ = 1;
}

}
