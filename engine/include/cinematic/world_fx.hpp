#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cinematic {

struct Vec3 {
    float x = 0, y = 0, z = 0;
};

struct Particle {
    Vec3 position;
    Vec3 velocity;
    float age = 0;
    float lifetime = 1;
    float size = 1;
    bool alive = true;
};

struct ParticleEmitterConfig {
    Vec3 position;
    Vec3 initialVelocity;
    Vec3 gravity{0, -9.81f, 0};
    float emissionRate = 10;
    float particleLifetime = 2;
    float particleSize = 1;
    std::size_t maximumParticles = 1000;
    std::uint32_t seed = 1;
};

class ParticleEmitter {
public:
    explicit ParticleEmitter(ParticleEmitterConfig config = {});

    void setConfig(const ParticleEmitterConfig& config);
    const ParticleEmitterConfig& config() const;

    void setEnabled(bool enabled);
    bool enabled() const;

    void update(float deltaTime);
    void burst(std::size_t count);

    const std::vector<Particle>& particles() const;
    std::size_t aliveCount() const;
    void clear();

private:
    ParticleEmitterConfig config_;
    std::vector<Particle> particles_;
    float emissionAccumulator_ = 0;
    std::uint32_t randomState_ = 1;
    bool enabled_ = true;

    float randomSigned();
    void spawn();
    void removeExpired();
};

struct TerrainConfig {
    std::size_t width = 32;
    std::size_t depth = 32;
    float spacing = 1;
    float amplitude = 5;
    float frequency = 0.1f;
    std::uint32_t seed = 1;
};

enum class Biome {
    Water,
    Beach,
    Grassland,
    Forest,
    Mountain,
    Snow
};

class ProceduralTerrain {
public:
    explicit ProceduralTerrain(TerrainConfig config = {});

    bool generate();
    void setConfig(const TerrainConfig& config);

    const TerrainConfig& config() const;
    const std::vector<float>& heights() const;

    float heightAt(std::size_t x, std::size_t z) const;
    Biome biomeAt(std::size_t x, std::size_t z) const;
    std::size_t vertexCount() const;

private:
    TerrainConfig config_;
    std::vector<float> heights_;

    float sampleNoise(int x, int z) const;
};

struct AtmosphereSettings {
    float fogDensity = 0.01f;
    float fogHeight = 0;
    float exposure = 1;
    float ambientIntensity = 0.5f;
    float skyBrightness = 1;
    float cloudCoverage = 0.2f;

    bool valid() const;
};

} // namespace cinematic
