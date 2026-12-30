#pragma once

#include <cstddef>
#include <vector>

namespace cinematic::vfx {

struct FluidConfig {
    std::size_t width{32}, height{32};
    float viscosity{0.0001f}, diffusion{0.0001f};
    unsigned solverIterations{12};
};

class Fluid2D {
public:
    bool initialize(const FluidConfig& config);
    void clear();
    bool addDensity(std::size_t x, std::size_t y, float amount);
    bool addVelocity(std::size_t x, std::size_t y, float vx, float vy);
    bool step(float deltaSeconds);
    float densityAt(std::size_t x, std::size_t y) const;
    float totalDensity() const;
    std::size_t width() const { return width_; }
    std::size_t height() const { return height_; }
    bool valid() const;
private:
    std::size_t index(std::size_t x, std::size_t y) const;
    void setBoundary(int kind, std::vector<float>& field);
    void diffuse(int kind, std::vector<float>& out, const std::vector<float>& in,
                 float amount);
    void advect(int kind, std::vector<float>& out, const std::vector<float>& in,
                const std::vector<float>& u, const std::vector<float>& v, float dt);
    void project(std::vector<float>& u, std::vector<float>& v,
                 std::vector<float>& pressure, std::vector<float>& divergence);
    std::size_t width_{0}, height_{0};
    unsigned iterations_{12};
    float viscosity_{0}, diffusion_{0};
    std::vector<float> u_, v_, u0_, v0_, density_, density0_;
};

struct Vec3f { float x{0}, y{0}, z{0}; };

class VolumetricField {
public:
    bool initialize(std::size_t width, std::size_t height, std::size_t depth);
    bool set(std::size_t x, std::size_t y, std::size_t z, float density);
    float sample(float x, float y, float z) const;
    float transmittance(Vec3f start, Vec3f end, unsigned samples,
                        float extinction) const;
    std::size_t voxelCount() const { return density_.size(); }
private:
    std::size_t index(std::size_t x, std::size_t y, std::size_t z) const;
    std::size_t width_{0}, height_{0}, depth_{0};
    std::vector<float> density_;
};

struct WeatherState {
    float cloud{0}, rain{0}, fog{0};
    Vec3f wind{};
};

class WeatherController {
public:
    void setTarget(const WeatherState& target);
    void setCurrent(const WeatherState& state);
    void update(float deltaSeconds, float response);
    const WeatherState& current() const { return current_; }
    const WeatherState& target() const { return target_; }
private:
    WeatherState current_{}, target_{};
};

} // namespace cinematic::vfx
