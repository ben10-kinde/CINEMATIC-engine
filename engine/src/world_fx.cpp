#include "cinematic/world_fx.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cinematic {

ParticleEmitter::ParticleEmitter(ParticleEmitterConfig config) {
    setConfig(config);
}

void ParticleEmitter::setConfig(const ParticleEmitterConfig& config) {
    config_ = config;
    config_.emissionRate = std::max(0.0f, config_.emissionRate);
    config_.particleLifetime = std::max(0.001f, config_.particleLifetime);
    config_.particleSize = std::max(0.0f, config_.particleSize);
    config_.maximumParticles = std::max<std::size_t>(1, config_.maximumParticles);
    randomState_ = config_.seed ? config_.seed : 1;

    if (particles_.size() > config_.maximumParticles) {
        particles_.resize(config_.maximumParticles);
    }
}

const ParticleEmitterConfig& ParticleEmitter::config() const {
    return config_;
}

void ParticleEmitter::setEnabled(bool enabled) {
    enabled_ = enabled;
}

bool ParticleEmitter::enabled() const {
    return enabled_;
}

float ParticleEmitter::randomSigned() {
    randomState_ ^= randomState_ << 13;
    randomState_ ^= randomState_ >> 17;
    randomState_ ^= randomState_ << 5;

    return static_cast<float>(randomState_ & 0x00FFFFFFu) /
           static_cast<float>(0x00FFFFFFu) * 2.0f - 1.0f;
}

void ParticleEmitter::spawn() {
    if (particles_.size() >= config_.maximumParticles) return;

    Particle p;
    p.position = config_.position;
    p.velocity = {
        config_.initialVelocity.x + randomSigned() * 0.75f,
        config_.initialVelocity.y + randomSigned() * 0.45f,
        config_.initialVelocity.z + randomSigned() * 0.75f
    };
    p.age = 0;
    p.lifetime = config_.particleLifetime;
    p.size = config_.particleSize *
        (0.8f + 0.2f * (randomSigned() + 1.0f));
    p.alive = true;

    particles_.push_back(p);
}

void ParticleEmitter::burst(std::size_t count) {
    for (std::size_t i = 0; i < count; ++i) spawn();
}

void ParticleEmitter::removeExpired() {
    particles_.erase(
        std::remove_if(particles_.begin(), particles_.end(),
            [](const Particle& p) { return !p.alive; }),
        particles_.end());
}

void ParticleEmitter::update(float deltaTime) {
    if (!std::isfinite(deltaTime) || deltaTime <= 0) return;

    deltaTime = std::min(deltaTime, 0.25f);

    for (auto& p : particles_) {
        if (!p.alive) continue;

        p.velocity.x += config_.gravity.x * deltaTime;
        p.velocity.y += config_.gravity.y * deltaTime;
        p.velocity.z += config_.gravity.z * deltaTime;

        p.position.x += p.velocity.x * deltaTime;
        p.position.y += p.velocity.y * deltaTime;
        p.position.z += p.velocity.z * deltaTime;

        p.age += deltaTime;
        if (p.age >= p.lifetime) p.alive = false;
    }

    removeExpired();

    if (!enabled_ || config_.emissionRate <= 0) return;

    emissionAccumulator_ += deltaTime * config_.emissionRate;

    const auto requested = static_cast<std::size_t>(emissionAccumulator_);
    emissionAccumulator_ -= static_cast<float>(requested);

    for (std::size_t i = 0; i < requested; ++i) spawn();
}

const std::vector<Particle>& ParticleEmitter::particles() const {
    return particles_;
}

std::size_t ParticleEmitter::aliveCount() const {
    return particles_.size();
}

void ParticleEmitter::clear() {
    particles_.clear();
    emissionAccumulator_ = 0;
}

ProceduralTerrain::ProceduralTerrain(TerrainConfig config)
    : config_(config) {}

void ProceduralTerrain::setConfig(const TerrainConfig& config) {
    config_ = config;
}

const TerrainConfig& ProceduralTerrain::config() const {
    return config_;
}

float ProceduralTerrain::sampleNoise(int x, int z) const {
    std::uint32_t n = config_.seed;
    n ^= static_cast<std::uint32_t>(x) * 374761393u;
    n ^= static_cast<std::uint32_t>(z) * 668265263u;
    n = (n ^ (n >> 13)) * 1274126177u;
    n ^= n >> 16;

    return static_cast<float>(n & 0x00FFFFFFu) /
           static_cast<float>(0x00FFFFFFu) * 2.0f - 1.0f;
}

bool ProceduralTerrain::generate() {
    if (config_.width < 2 || config_.depth < 2 ||
        config_.width > 2048 || config_.depth > 2048 ||
        !std::isfinite(config_.spacing) || config_.spacing <= 0 ||
        !std::isfinite(config_.amplitude) ||
        !std::isfinite(config_.frequency)) {
        heights_.clear();
        return false;
    }

    if (config_.width >
        std::numeric_limits<std::size_t>::max() / config_.depth) {
        heights_.clear();
        return false;
    }

    heights_.resize(config_.width * config_.depth);

    for (std::size_t z = 0; z < config_.depth; ++z) {
        for (std::size_t x = 0; x < config_.width; ++x) {
            const float fx = static_cast<float>(x) * config_.frequency;
            const float fz = static_cast<float>(z) * config_.frequency;

            const int ix = static_cast<int>(std::floor(fx));
            const int iz = static_cast<int>(std::floor(fz));

            const float tx = fx - static_cast<float>(ix);
            const float tz = fz - static_cast<float>(iz);

            const float a = sampleNoise(ix, iz);
            const float b = sampleNoise(ix + 1, iz);
            const float c = sampleNoise(ix, iz + 1);
            const float d = sampleNoise(ix + 1, iz + 1);

            const float sx = tx * tx * (3 - 2 * tx);
            const float sz = tz * tz * (3 - 2 * tz);

            const float top = a + (b - a) * sx;
            const float bottom = c + (d - c) * sx;

            heights_[z * config_.width + x] =
                (top + (bottom - top) * sz) * config_.amplitude;
        }
    }

    return true;
}

const std::vector<float>& ProceduralTerrain::heights() const {
    return heights_;
}

float ProceduralTerrain::heightAt(std::size_t x, std::size_t z) const {
    if (x >= config_.width || z >= config_.depth ||
        heights_.size() != config_.width * config_.depth) {
        return 0;
    }

    return heights_[z * config_.width + x];
}

Biome ProceduralTerrain::biomeAt(std::size_t x, std::size_t z) const {
    const float h = heightAt(x, z);

    if (h < -2.0f) return Biome::Water;
    if (h < -0.5f) return Biome::Beach;
    if (h < 1.5f) return Biome::Grassland;
    if (h < 3.5f) return Biome::Forest;
    if (h < 5.0f) return Biome::Mountain;
    return Biome::Snow;
}

std::size_t ProceduralTerrain::vertexCount() const {
    return heights_.size();
}

bool AtmosphereSettings::valid() const {
    return std::isfinite(fogDensity) &&
           std::isfinite(fogHeight) &&
           std::isfinite(exposure) &&
           std::isfinite(ambientIntensity) &&
           std::isfinite(skyBrightness) &&
           std::isfinite(cloudCoverage) &&
           fogDensity >= 0 &&
           exposure >= 0 &&
           ambientIntensity >= 0 &&
           skyBrightness >= 0 &&
           cloudCoverage >= 0 &&
           cloudCoverage <= 1;
}

} // namespace cinematic
