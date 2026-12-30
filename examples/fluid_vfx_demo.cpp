#include "cinematic/fluid_vfx.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

using namespace cinematic::vfx;

int main() {
    Fluid2D fluid;
    assert(fluid.initialize({24, 24, 0.0001f, 0.0001f, 16}));
    assert(fluid.addDensity(12, 12, 10.0f));
    assert(fluid.addVelocity(12, 12, 0.2f, 0.1f));
    assert(fluid.step(1.0f / 60.0f));
    assert(fluid.totalDensity() > 0.0f);
    assert(std::isfinite(fluid.densityAt(12, 12)));
    assert(!fluid.step(1.0f));

    VolumetricField volume;
    assert(volume.initialize(8, 8, 8));
    for (std::size_t z=0; z<8; ++z)
        for (std::size_t y=0; y<8; ++y)
            for (std::size_t x=0; x<8; ++x)
                assert(volume.set(x,y,z,1.0f));
    assert(volume.sample(0.5f,0.5f,0.5f) > 0.99f);
    const float transmission=volume.transmittance({0,0.5f,0.5f},{1,0.5f,0.5f},64,1.0f);
    assert(transmission > 0.0f && transmission < 1.0f);
    assert(!volume.initialize(256,256,256));

    WeatherController weather;
    weather.setTarget({1.0f,0.8f,0.6f,{4,0,1}});
    weather.update(0.5f,2.0f);
    assert(weather.current().cloud > 0 && weather.current().cloud < 1);
    weather.update(20.0f,2.0f);
    assert(std::fabs(weather.current().cloud-1.0f)<1e-4f);
    assert(std::fabs(weather.current().rain-0.8f)<1e-4f);
    std::cout << "Mobile VFX: bounded 2D fluid, volumetric density sampling and weather transitions passed\n";
}
