#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace cinematic::ai {

enum class ProviderKind { Local, Cloud };
enum class ActionKind {
    Help, CreateCube, CreateSphere, CreatePlane, DuplicateSelected,
    DeleteSelected, SelectNext, StartParticles, StopParticles, BurstParticles,
    OpenRigEditor, OpenMaterialEditor, OpenSceneGenerator, Unknown
};

struct Prompt {
    std::string text;
    ProviderKind preferredProvider{ProviderKind::Local};
};

struct Action {
    ActionKind kind{ActionKind::Unknown};
    std::string label;
    std::string script;
    bool requiresConfirmation{true};
};

struct Plan {
    ProviderKind provider{ProviderKind::Local};
    std::string explanation;
    std::vector<Action> actions;
    bool valid() const;
};

class Provider {
public:
    virtual ~Provider() = default;
    virtual ProviderKind kind() const = 0;
    virtual bool plan(const Prompt& prompt, Plan& output,
                      std::string& error) const = 0;
};

// Deterministic offline provider. It intentionally emits only allow-listed
// editor operations; it is not represented as a generative language model.
class LocalProvider final : public Provider {
public:
    ProviderKind kind() const override { return ProviderKind::Local; }
    bool plan(const Prompt& prompt, Plan& output,
              std::string& error) const override;
};

// Cloud integration is transport-injected so the host application owns TLS,
// credentials, privacy, cancellation and network policy. No API key is stored
// in the engine and no network request is made by this class itself.
using CloudTransport = std::function<bool(
    const std::string& prompt, std::string& response, std::string& error)>;

class CloudProvider final : public Provider {
public:
    explicit CloudProvider(CloudTransport transport);
    ProviderKind kind() const override { return ProviderKind::Cloud; }
    bool available() const { return static_cast<bool>(transport_); }
    bool plan(const Prompt& prompt, Plan& output,
              std::string& error) const override;
private:
    CloudTransport transport_;
};

class AIEngine {
public:
    AIEngine();
    void setCloudTransport(CloudTransport transport);
    bool createPlan(const Prompt& prompt, Plan& output,
                    std::string& error) const;
    static bool validate(const Plan& plan, std::string& error);
private:
    LocalProvider local_;
    CloudProvider cloud_;
};

} // namespace cinematic::ai
