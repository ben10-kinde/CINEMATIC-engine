#include "cinematic/world_fx.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>

using namespace cinematic;

static void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

int main() {
    ParticleEmitterConfig pc;
    pc.emissionRate = 20;
    pc.particleLifetime = 2;
    pc.maximumParticles = 100;
    pc.gravity = {0, -10, 0};

    ParticleEmitter emitter(pc);
    emitter.update(0.5f);

    check(emitter.aliveCount() == 5, "particle emission rate");

    const float initialY = emitter.particles().front().position.y;
    emitter.update(0.1f);
    check(emitter.particles().front().position.y < initialY,
          "particle gravity movement");

    emitter.setEnabled(false);
    const auto before = emitter.aliveCount();
    emitter.update(0.1f);
    check(emitter.aliveCount() <= before + 1,
          "disabled emitter does not continuously spawn");

    emitter.clear();
    check(emitter.aliveCount() == 0, "particle clear");

    emitter.burst(12);
    check(emitter.aliveCount() == 12, "particle burst");

    ParticleEmitterConfig updated = pc;
    updated.emissionRate = 8.0f;
    updated.particleLifetime = 1.25f;
    updated.particleSize = 0.2f;
    updated.maximumParticles = 24;
    updated.initialVelocity = {1.0f, 2.0f, 0.0f};
    emitter.setConfig(updated);
    check(std::fabs(emitter.config().emissionRate - 8.0f) < 1e-5f,
          "runtime particle configuration update");
    check(emitter.config().maximumParticles == 24,
          "particle maximum update");

    TerrainConfig tc;
    tc.width = 64;
    tc.depth = 48;
    tc.seed = 42;
    tc.amplitude = 8;

    ProceduralTerrain terrain(tc);
    check(terrain.generate(), "terrain generation");
    check(terrain.vertexCount() == 64 * 48, "terrain vertex count");

    const float sample = terrain.heightAt(10, 10);
    check(std::isfinite(sample), "terrain sample finite");

    ProceduralTerrain sameTerrain(tc);
    check(sameTerrain.generate(), "repeat terrain generation");
    check(std::abs(sample - sameTerrain.heightAt(10, 10)) < 0.00001f,
          "deterministic terrain generation");

    check(terrain.biomeAt(10, 10) <= Biome::Snow,
          "terrain biome classification");

    TerrainConfig maximumResolution = tc;
    maximumResolution.width = 128;
    maximumResolution.depth = 128;
    ProceduralTerrain maximumTerrain(maximumResolution);
    check(maximumTerrain.generate(), "maximum supported terrain resolution");
    check(maximumTerrain.vertexCount() == 128 * 128,
          "maximum terrain vertex count");

    TerrainConfig invalid = tc;
    invalid.width = 1;
    terrain.setConfig(invalid);
    check(!terrain.generate(), "invalid terrain dimensions rejected");

    AtmosphereSettings atmosphere;
    check(atmosphere.valid(), "default atmosphere valid");

    atmosphere.cloudCoverage = 1.5f;
    check(!atmosphere.valid(), "invalid cloud coverage rejected");

    std::cout << "Particle count: " << emitter.aliveCount() << '\n';
    std::cout << "Terrain vertices: " << sameTerrain.vertexCount() << '\n';
    std::cout << "Sample terrain height: " << sample << '\n';
    std::cout << "VFX and environment foundation regression passed\n";

    return 0;
}
