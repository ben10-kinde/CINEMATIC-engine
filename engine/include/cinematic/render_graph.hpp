#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace cinematic {

enum class GraphAccess {
    Read,
    Write,
    ReadWrite
};

struct GraphResource {
    std::string name;
    std::size_t estimatedBytes = 0;
};

struct ResourceUse {
    std::string resource;
    GraphAccess access = GraphAccess::Read;
};

struct RenderPass {
    std::string name;
    std::vector<ResourceUse> resources;
    std::function<bool()> execute;
};

struct ResourceLifetime {
    std::string resource;
    std::size_t firstPass = 0;
    std::size_t lastPass = 0;
    std::size_t estimatedBytes = 0;
};

struct RenderGraphValidation {
    bool valid = true;
    std::vector<std::string> errors;
};

class RenderGraph {
public:
    bool addResource(const std::string& name,
                     std::size_t estimatedBytes = 0);

    bool addPass(const std::string& name,
                 const std::vector<ResourceUse>& resources,
                 std::function<bool()> execute = {});

    bool addDependency(const std::string& before,
                       const std::string& after);

    bool compile();

    bool execute();

    void clear();

    const std::vector<std::string>& executionOrder() const;
    const std::vector<ResourceLifetime>& lifetimes() const;
    const RenderGraphValidation& validation() const;

    std::size_t passCount() const;
    std::size_t resourceCount() const;
    bool compiled() const;

private:
    struct Dependency {
        std::string before;
        std::string after;
    };

    std::vector<GraphResource> resources_;
    std::vector<RenderPass> passes_;
    std::vector<Dependency> dependencies_;
    std::vector<std::string> order_;
    std::vector<ResourceLifetime> lifetimes_;
    RenderGraphValidation validation_;
    bool compiled_ = false;
};

} // namespace cinematic
