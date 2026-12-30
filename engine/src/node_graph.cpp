#include "cinematic/node_graph.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <utility>
#include <cstdint>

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


namespace {
constexpr std::uint8_t kGraphMagic[4] = {'C', 'N', 'G', 'R'};
constexpr std::uint32_t kGraphVersion = 1;
constexpr std::uint32_t kMaxGraphNodes = 100000;
constexpr std::uint32_t kMaxGraphConnections = 500000;
constexpr std::uint32_t kMaxGraphString = 4096;
constexpr std::uint32_t kMaxGraphPins = 256;

void putU32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    for (unsigned i = 0; i < 4; ++i) out.push_back(
        static_cast<std::uint8_t>((v >> (i * 8)) & 0xff));
}
void putU64(std::vector<std::uint8_t>& out, std::uint64_t v) {
    for (unsigned i = 0; i < 8; ++i) out.push_back(
        static_cast<std::uint8_t>((v >> (i * 8)) & 0xff));
}
void putString(std::vector<std::uint8_t>& out, const std::string& s) {
    putU32(out, static_cast<std::uint32_t>(s.size()));
    out.insert(out.end(), s.begin(), s.end());
}
bool getU32(const std::vector<std::uint8_t>& in, std::size_t& p,
            std::uint32_t& v) {
    if (p > in.size() || in.size() - p < 4) return false;
    v = 0;
    for (unsigned i = 0; i < 4; ++i)
        v |= static_cast<std::uint32_t>(in[p++]) << (i * 8);
    return true;
}
bool getU64(const std::vector<std::uint8_t>& in, std::size_t& p,
            std::uint64_t& v) {
    if (p > in.size() || in.size() - p < 8) return false;
    v = 0;
    for (unsigned i = 0; i < 8; ++i)
        v |= static_cast<std::uint64_t>(in[p++]) << (i * 8);
    return true;
}
bool getString(const std::vector<std::uint8_t>& in, std::size_t& p,
               std::string& s) {
    std::uint32_t n = 0;
    if (!getU32(in, p, n) || n > kMaxGraphString ||
        p > in.size() || in.size() - p < n) return false;
    s.assign(reinterpret_cast<const char*>(in.data() + p), n);
    p += n;
    return true;
}
bool validPinType(std::uint32_t type) {
    return type <= static_cast<std::uint32_t>(NodePinType::Shader);
}
}

bool NodeGraph::serialize(std::vector<std::uint8_t>& output) const {
    if (!validate() || nodes_.size() > kMaxGraphNodes ||
        connections_.size() > kMaxGraphConnections) return false;
    std::vector<std::uint8_t> staged;
    staged.insert(staged.end(), std::begin(kGraphMagic), std::end(kGraphMagic));
    putU32(staged, kGraphVersion);
    putU32(staged, static_cast<std::uint32_t>(nodes_.size()));
    putU32(staged, static_cast<std::uint32_t>(connections_.size()));
    for (const auto& node : nodes_) {
        if (node.definition.inputs.size() > kMaxGraphPins ||
            node.definition.outputs.size() > kMaxGraphPins) return false;
        putU64(staged, node.id);
        putString(staged, node.definition.name);
        putString(staged, node.definition.category);
        putU32(staged, static_cast<std::uint32_t>(node.definition.inputs.size()));
        for (const auto& pin : node.definition.inputs) {
            putString(staged, pin.name);
            putU32(staged, static_cast<std::uint32_t>(pin.type));
        }
        putU32(staged, static_cast<std::uint32_t>(node.definition.outputs.size()));
        for (const auto& pin : node.definition.outputs) {
            putString(staged, pin.name);
            putU32(staged, static_cast<std::uint32_t>(pin.type));
        }
    }
    for (const auto& edge : connections_) {
        putU64(staged, edge.sourceNode);
        putString(staged, edge.sourcePin);
        putU64(staged, edge.destinationNode);
        putString(staged, edge.destinationPin);
    }
    output.swap(staged);
    return true;
}

bool NodeGraph::deserialize(const std::vector<std::uint8_t>& input) {
    if (input.size() < 16 || input.size() > 64u * 1024u * 1024u ||
        !std::equal(std::begin(kGraphMagic), std::end(kGraphMagic), input.begin()))
        return false;
    std::size_t p = 4;
    std::uint32_t version = 0, nodeCount = 0, edgeCount = 0;
    if (!getU32(input, p, version) || version != kGraphVersion ||
        !getU32(input, p, nodeCount) || nodeCount > kMaxGraphNodes ||
        !getU32(input, p, edgeCount) || edgeCount > kMaxGraphConnections)
        return false;

    NodeGraph staged;
    std::uint64_t maximumId = 0;
    for (std::uint32_t i = 0; i < nodeCount; ++i) {
        GraphNode node;
        std::uint32_t count = 0;
        if (!getU64(input, p, node.id) || node.id == 0 ||
            !getString(input, p, node.definition.name) ||
            !getString(input, p, node.definition.category) ||
            !getU32(input, p, count) || count > kMaxGraphPins) return false;
        for (std::uint32_t j = 0; j < count; ++j) {
            NodePin pin;
            std::uint32_t type = 0;
            if (!getString(input, p, pin.name) || !getU32(input, p, type) ||
                !validPinType(type)) return false;
            pin.type = static_cast<NodePinType>(type);
            node.definition.inputs.push_back(std::move(pin));
        }
        if (!getU32(input, p, count) || count > kMaxGraphPins) return false;
        for (std::uint32_t j = 0; j < count; ++j) {
            NodePin pin;
            std::uint32_t type = 0;
            if (!getString(input, p, pin.name) || !getU32(input, p, type) ||
                !validPinType(type)) return false;
            pin.type = static_cast<NodePinType>(type);
            node.definition.outputs.push_back(std::move(pin));
        }
        if (!validDefinition(node.definition) || staged.findNode(node.id))
            return false;
        maximumId = std::max(maximumId, node.id);
        staged.nodes_.push_back(std::move(node));
    }
    for (std::uint32_t i = 0; i < edgeCount; ++i) {
        NodeConnection edge;
        if (!getU64(input, p, edge.sourceNode) ||
            !getString(input, p, edge.sourcePin) ||
            !getU64(input, p, edge.destinationNode) ||
            !getString(input, p, edge.destinationPin)) return false;
        staged.connections_.push_back(std::move(edge));
    }
    if (p != input.size() || !staged.validate() ||
        maximumId == UINT64_MAX) return false;
    staged.nextNodeId_ = maximumId + 1;
    nodes_.swap(staged.nodes_);
    connections_.swap(staged.connections_);
    nextNodeId_ = staged.nextNodeId_;
    return true;
}

}
