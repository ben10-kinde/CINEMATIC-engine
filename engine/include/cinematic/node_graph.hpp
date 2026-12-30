#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

namespace cinematic {

enum class NodePinType {
    Float,
    Integer,
    Boolean,
    Vector2,
    Vector3,
    Color,
    Geometry,
    Material,
    Texture,
    Shader
};

struct NodePin {
    std::string name;
    NodePinType type = NodePinType::Float;
};

struct NodeDefinition {
    std::string name;
    std::string category;
    std::vector<NodePin> inputs;
    std::vector<NodePin> outputs;
};

struct GraphNode {
    std::uint64_t id = 0;
    NodeDefinition definition;
};

struct NodeConnection {
    std::uint64_t sourceNode = 0;
    std::string sourcePin;
    std::uint64_t destinationNode = 0;
    std::string destinationPin;
};

class NodeGraph {
public:
    std::uint64_t addNode(const NodeDefinition& definition);

    bool removeNode(std::uint64_t id);
    bool connect(
        std::uint64_t sourceNode,
        const std::string& sourcePin,
        std::uint64_t destinationNode,
        const std::string& destinationPin
    );

    bool disconnect(
        std::uint64_t sourceNode,
        const std::string& sourcePin,
        std::uint64_t destinationNode,
        const std::string& destinationPin
    );

    bool disconnectInput(
        std::uint64_t destinationNode,
        const std::string& destinationPin
    );

    GraphNode* findNode(std::uint64_t id);
    const GraphNode* findNode(std::uint64_t id) const;

    bool hasConnection(
        std::uint64_t sourceNode,
        const std::string& sourcePin,
        std::uint64_t destinationNode,
        const std::string& destinationPin
    ) const;

    bool hasCycle() const;
    bool topologicalOrder(std::vector<std::uint64_t>& result) const;
    bool validate() const;

    const std::vector<GraphNode>& nodes() const;
    const std::vector<NodeConnection>& connections() const;

    std::size_t nodeCount() const;
    std::size_t connectionCount() const;

    void clear();

    // Versioned, bounded binary graph format. Deserialization is transactional.
    bool serialize(std::vector<std::uint8_t>& output) const;
    bool deserialize(const std::vector<std::uint8_t>& input);

private:
    bool wouldCreateCycle(
        std::uint64_t sourceNode,
        std::uint64_t destinationNode
    ) const;

    static bool validDefinition(const NodeDefinition& definition);

    std::vector<GraphNode> nodes_;
    std::vector<NodeConnection> connections_;

    std::uint64_t nextNodeId_ = 1;
};

}
