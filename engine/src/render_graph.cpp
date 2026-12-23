#include "cinematic/render_graph.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <queue>
#include <utility>

namespace cinematic {

bool RenderGraph::addResource(const std::string& name,
                              std::size_t estimatedBytes) {
    if (name.empty() || compiled_) return false;

    for (const auto& resource : resources_)
        if (resource.name == name) return false;

    resources_.push_back({name, estimatedBytes});
    return true;
}

bool RenderGraph::addPass(
    const std::string& name,
    const std::vector<ResourceUse>& resources,
    std::function<bool()> executeCallback) {

    if (name.empty() || compiled_) return false;

    for (const auto& pass : passes_)
        if (pass.name == name) return false;

    std::set<std::string> used;

    for (const auto& use : resources) {
        if (use.resource.empty() || !used.insert(use.resource).second)
            return false;

        const bool exists = std::any_of(
            resources_.begin(), resources_.end(),
            [&](const GraphResource& r) {
                return r.name == use.resource;
            });

        if (!exists) return false;
    }

    passes_.push_back({
        name, resources, std::move(executeCallback)
    });

    return true;
}

bool RenderGraph::addDependency(const std::string& before,
                                const std::string& after) {
    if (compiled_ || before.empty() || after.empty() ||
        before == after) return false;

    dependencies_.push_back({before, after});
    return true;
}

bool RenderGraph::compile() {
    compiled_ = false;
    order_.clear();
    lifetimes_.clear();
    validation_ = {};

    auto error = [&](const std::string& message) {
        validation_.valid = false;
        validation_.errors.push_back(message);
    };

    if (passes_.empty()) {
        error("Render graph contains no passes");
        return false;
    }

    std::map<std::string, std::size_t> passIndex;
    std::map<std::string, std::size_t> resourceSizes;

    for (std::size_t i = 0; i < passes_.size(); ++i)
        passIndex[passes_[i].name] = i;

    for (const auto& resource : resources_)
        resourceSizes[resource.name] = resource.estimatedBytes;

    std::vector<std::set<std::size_t>> edges(passes_.size());
    std::vector<std::size_t> indegree(passes_.size(), 0);

    auto connect = [&](std::size_t from, std::size_t to) {
        if (from == to) {
            error("Pass depends on itself");
            return;
        }

        if (edges[from].insert(to).second)
            ++indegree[to];
    };

    for (const auto& dependency : dependencies_) {
        auto a = passIndex.find(dependency.before);
        auto b = passIndex.find(dependency.after);

        if (a == passIndex.end() || b == passIndex.end()) {
            error("Explicit dependency references unknown pass");
            continue;
        }

        connect(a->second, b->second);
    }

    struct HazardState {
        bool hasWriter = false;
        std::size_t writer = 0;
        std::set<std::size_t> readers;
    };

    std::map<std::string, HazardState> hazards;

    for (std::size_t p = 0; p < passes_.size(); ++p) {
        for (const auto& use : passes_[p].resources) {
            auto& state = hazards[use.resource];

            if (use.access == GraphAccess::Read) {
                if (state.hasWriter)
                    connect(state.writer, p);

                state.readers.insert(p);
            } else {
                if (state.hasWriter)
                    connect(state.writer, p);

                for (auto reader : state.readers)
                    connect(reader, p);

                state.readers.clear();
                state.writer = p;
                state.hasWriter = true;
            }
        }
    }

    if (!validation_.valid) return false;

    std::priority_queue<
        std::size_t,
        std::vector<std::size_t>,
        std::greater<std::size_t>
    > ready;

    for (std::size_t i = 0; i < indegree.size(); ++i)
        if (indegree[i] == 0) ready.push(i);

    std::vector<std::size_t> sorted;

    while (!ready.empty()) {
        const auto current = ready.top();
        ready.pop();

        sorted.push_back(current);

        for (auto next : edges[current]) {
            if (--indegree[next] == 0)
                ready.push(next);
        }
    }

    if (sorted.size() != passes_.size()) {
        error("Circular render-pass dependency detected");
        return false;
    }

    std::map<std::string, ResourceLifetime> life;

    for (std::size_t position = 0; position < sorted.size(); ++position) {
        const auto& pass = passes_[sorted[position]];

        for (const auto& use : pass.resources) {
            auto found = life.find(use.resource);

            if (found == life.end()) {
                life[use.resource] = {
                    use.resource,
                    position,
                    position,
                    resourceSizes[use.resource]
                };
            } else {
                found->second.lastPass = position;
            }
        }
    }

    for (auto index : sorted)
        order_.push_back(passes_[index].name);

    for (const auto& entry : life)
        lifetimes_.push_back(entry.second);

    compiled_ = true;
    return true;
}

bool RenderGraph::execute() {
    if (!compiled_) return false;

    for (const auto& name : order_) {
        auto it = std::find_if(
            passes_.begin(), passes_.end(),
            [&](const RenderPass& p) {
                return p.name == name;
            });

        if (it == passes_.end()) return false;

        if (it->execute && !it->execute())
            return false;
    }

    return true;
}

void RenderGraph::clear() {
    resources_.clear();
    passes_.clear();
    dependencies_.clear();
    order_.clear();
    lifetimes_.clear();
    validation_ = {};
    compiled_ = false;
}

const std::vector<std::string>&
RenderGraph::executionOrder() const {
    return order_;
}

const std::vector<ResourceLifetime>&
RenderGraph::lifetimes() const {
    return lifetimes_;
}

const RenderGraphValidation&
RenderGraph::validation() const {
    return validation_;
}

std::size_t RenderGraph::passCount() const {
    return passes_.size();
}

std::size_t RenderGraph::resourceCount() const {
    return resources_.size();
}

bool RenderGraph::compiled() const {
    return compiled_;
}

} // namespace cinematic
