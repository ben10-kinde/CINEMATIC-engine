#include "cinematic/fluid_vfx.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cinematic::vfx {
namespace {
bool finite(float v) { return std::isfinite(v); }
float clamp01(float v) { return std::max(0.0f, std::min(1.0f, v)); }
}

std::size_t Fluid2D::index(std::size_t x, std::size_t y) const {
    return x + (width_ + 2) * y;
}

bool Fluid2D::initialize(const FluidConfig& c) {
    if (c.width < 4 || c.height < 4 || c.width > 256 || c.height > 256 ||
        c.width > 65536 / c.height || !finite(c.viscosity) ||
        !finite(c.diffusion) || c.viscosity < 0 || c.diffusion < 0 ||
        c.solverIterations < 1 || c.solverIterations > 64) return false;
    width_ = c.width; height_ = c.height; iterations_ = c.solverIterations;
    viscosity_ = c.viscosity; diffusion_ = c.diffusion;
    const std::size_t n = (width_ + 2) * (height_ + 2);
    u_.assign(n, 0); v_.assign(n, 0); u0_.assign(n, 0); v0_.assign(n, 0);
    density_.assign(n, 0); density0_.assign(n, 0);
    return true;
}

void Fluid2D::clear() {
    std::fill(u_.begin(), u_.end(), 0); std::fill(v_.begin(), v_.end(), 0);
    std::fill(u0_.begin(), u0_.end(), 0); std::fill(v0_.begin(), v0_.end(), 0);
    std::fill(density_.begin(), density_.end(), 0);
    std::fill(density0_.begin(), density0_.end(), 0);
}

bool Fluid2D::valid() const {
    const std::size_t n = (width_ + 2) * (height_ + 2);
    return width_ >= 4 && height_ >= 4 && u_.size() == n && v_.size() == n &&
        density_.size() == n;
}

bool Fluid2D::addDensity(std::size_t x, std::size_t y, float amount) {
    if (!valid() || x >= width_ || y >= height_ || !finite(amount)) return false;
    density_[index(x + 1, y + 1)] = std::max(0.0f,
        std::min(1.0e6f, density_[index(x + 1, y + 1)] + amount));
    return true;
}

bool Fluid2D::addVelocity(std::size_t x, std::size_t y, float vx, float vy) {
    if (!valid() || x >= width_ || y >= height_ || !finite(vx) || !finite(vy))
        return false;
    const auto i = index(x + 1, y + 1);
    u_[i] = std::max(-1.0e4f, std::min(1.0e4f, u_[i] + vx));
    v_[i] = std::max(-1.0e4f, std::min(1.0e4f, v_[i] + vy));
    return true;
}

void Fluid2D::setBoundary(int kind, std::vector<float>& f) {
    const int w = static_cast<int>(width_), h = static_cast<int>(height_);
    for (int x = 1; x <= w; ++x) {
        f[index(x, 0)] = kind == 2 ? -f[index(x, 1)] : f[index(x, 1)];
        f[index(x, h + 1)] = kind == 2 ? -f[index(x, h)] : f[index(x, h)];
    }
    for (int y = 1; y <= h; ++y) {
        f[index(0, y)] = kind == 1 ? -f[index(1, y)] : f[index(1, y)];
        f[index(w + 1, y)] = kind == 1 ? -f[index(w, y)] : f[index(w, y)];
    }
    f[index(0, 0)] = 0.5f * (f[index(1, 0)] + f[index(0, 1)]);
    f[index(0, h + 1)] = 0.5f * (f[index(1, h + 1)] + f[index(0, h)]);
    f[index(w + 1, 0)] = 0.5f * (f[index(w, 0)] + f[index(w + 1, 1)]);
    f[index(w + 1, h + 1)] = 0.5f * (f[index(w, h + 1)] + f[index(w + 1, h)]);
}

void Fluid2D::diffuse(int kind, std::vector<float>& out,
                      const std::vector<float>& in, float amount) {
    const float a = amount * static_cast<float>(width_ * height_);
    const float denom = 1.0f + 4.0f * a;
    out = in;
    for (unsigned k = 0; k < iterations_; ++k) {
        for (std::size_t y = 1; y <= height_; ++y)
            for (std::size_t x = 1; x <= width_; ++x) {
                const auto i = index(x, y);
                out[i] = (in[i] + a * (out[index(x - 1, y)] +
                    out[index(x + 1, y)] + out[index(x, y - 1)] +
                    out[index(x, y + 1)])) / denom;
            }
        setBoundary(kind, out);
    }
}

void Fluid2D::advect(int kind, std::vector<float>& out,
                     const std::vector<float>& in,
                     const std::vector<float>& u, const std::vector<float>& v,
                     float dt) {
    const float sx = dt * static_cast<float>(width_);
    const float sy = dt * static_cast<float>(height_);
    for (std::size_t y = 1; y <= height_; ++y)
        for (std::size_t x = 1; x <= width_; ++x) {
            float px = static_cast<float>(x) - sx * u[index(x, y)];
            float py = static_cast<float>(y) - sy * v[index(x, y)];
            px = std::max(0.5f, std::min(static_cast<float>(width_) + 0.5f, px));
            py = std::max(0.5f, std::min(static_cast<float>(height_) + 0.5f, py));
            const int x0 = static_cast<int>(px), x1 = x0 + 1;
            const int y0 = static_cast<int>(py), y1 = y0 + 1;
            const float sx1 = px - x0, sx0 = 1.0f - sx1;
            const float sy1 = py - y0, sy0 = 1.0f - sy1;
            out[index(x, y)] =
                sx0 * (sy0 * in[index(x0, y0)] + sy1 * in[index(x0, y1)]) +
                sx1 * (sy0 * in[index(x1, y0)] + sy1 * in[index(x1, y1)]);
        }
    setBoundary(kind, out);
}

void Fluid2D::project(std::vector<float>& u, std::vector<float>& v,
                      std::vector<float>& p, std::vector<float>& div) {
    for (std::size_t y = 1; y <= height_; ++y)
        for (std::size_t x = 1; x <= width_; ++x) {
            const auto i = index(x, y);
            div[i] = -0.5f * (u[index(x + 1, y)] - u[index(x - 1, y)] +
                v[index(x, y + 1)] - v[index(x, y - 1)]) /
                static_cast<float>(std::max(width_, height_));
            p[i] = 0;
        }
    setBoundary(0, div); setBoundary(0, p);
    for (unsigned k = 0; k < iterations_; ++k) {
        for (std::size_t y = 1; y <= height_; ++y)
            for (std::size_t x = 1; x <= width_; ++x) {
                const auto i = index(x, y);
                p[i] = (div[i] + p[index(x - 1, y)] + p[index(x + 1, y)] +
                    p[index(x, y - 1)] + p[index(x, y + 1)]) * 0.25f;
            }
        setBoundary(0, p);
    }
    for (std::size_t y = 1; y <= height_; ++y)
        for (std::size_t x = 1; x <= width_; ++x) {
            const auto i = index(x, y);
            u[i] -= 0.5f * static_cast<float>(width_) *
                (p[index(x + 1, y)] - p[index(x - 1, y)]);
            v[i] -= 0.5f * static_cast<float>(height_) *
                (p[index(x, y + 1)] - p[index(x, y - 1)]);
        }
    setBoundary(1, u); setBoundary(2, v);
}

bool Fluid2D::step(float dt) {
    if (!valid() || !finite(dt) || dt <= 0 || dt > 0.1f) return false;
    diffuse(1, u0_, u_, viscosity_ * dt);
    diffuse(2, v0_, v_, viscosity_ * dt);
    std::vector<float> pressure(u_.size(), 0), divergence(u_.size(), 0);
    project(u0_, v0_, pressure, divergence);
    advect(1, u_, u0_, u0_, v0_, dt);
    advect(2, v_, v0_, u0_, v0_, dt);
    project(u_, v_, pressure, divergence);
    diffuse(0, density0_, density_, diffusion_ * dt);
    advect(0, density_, density0_, u_, v_, dt);
    for (float& d : density_) d = std::max(0.0f, std::min(1.0e6f, d));
    return true;
}

float Fluid2D::densityAt(std::size_t x, std::size_t y) const {
    return valid() && x < width_ && y < height_ ? density_[index(x + 1, y + 1)] : 0;
}

float Fluid2D::totalDensity() const {
    float total = 0;
    for (std::size_t y = 1; y <= height_; ++y)
        for (std::size_t x = 1; x <= width_; ++x) total += density_[index(x, y)];
    return total;
}

std::size_t VolumetricField::index(std::size_t x, std::size_t y, std::size_t z) const {
    return x + width_ * (y + height_ * z);
}

bool VolumetricField::initialize(std::size_t w, std::size_t h, std::size_t d) {
    if (!w || !h || !d || w > 128 || h > 128 || d > 128 ||
        w > 2'000'000 / h || w * h > 2'000'000 / d) return false;
    width_ = w; height_ = h; depth_ = d;
    density_.assign(w * h * d, 0);
    return true;
}

bool VolumetricField::set(std::size_t x, std::size_t y, std::size_t z, float value) {
    if (x >= width_ || y >= height_ || z >= depth_ || !finite(value) || value < 0)
        return false;
    density_[index(x, y, z)] = value;
    return true;
}

float VolumetricField::sample(float x, float y, float z) const {
    if (density_.empty() || !finite(x) || !finite(y) || !finite(z) ||
        x < 0 || y < 0 || z < 0 || x > 1 || y > 1 || z > 1) return 0;
    const float fx = x * static_cast<float>(width_ - 1);
    const float fy = y * static_cast<float>(height_ - 1);
    const float fz = z * static_cast<float>(depth_ - 1);
    const auto x0 = static_cast<std::size_t>(fx), y0 = static_cast<std::size_t>(fy);
    const auto z0 = static_cast<std::size_t>(fz);
    const auto x1 = std::min(x0 + 1, width_ - 1), y1 = std::min(y0 + 1, height_ - 1);
    const auto z1 = std::min(z0 + 1, depth_ - 1);
    const float tx = fx - x0, ty = fy - y0, tz = fz - z0;
    auto lerp = [](float a, float b, float t) { return a + (b - a) * t; };
    const float c00 = lerp(density_[index(x0,y0,z0)], density_[index(x1,y0,z0)], tx);
    const float c10 = lerp(density_[index(x0,y1,z0)], density_[index(x1,y1,z0)], tx);
    const float c01 = lerp(density_[index(x0,y0,z1)], density_[index(x1,y0,z1)], tx);
    const float c11 = lerp(density_[index(x0,y1,z1)], density_[index(x1,y1,z1)], tx);
    return lerp(lerp(c00,c10,ty), lerp(c01,c11,ty), tz);
}

float VolumetricField::transmittance(Vec3f a, Vec3f b, unsigned count, float extinction) const {
    if (!count || count > 2048 || !finite(extinction) || extinction < 0) return 1;
    const float dx=b.x-a.x, dy=b.y-a.y, dz=b.z-a.z;
    const float length=std::sqrt(dx*dx+dy*dy+dz*dz);
    if (!finite(length) || length <= 1e-6f) return 1;
    float opticalDepth=0;
    for (unsigned i=0;i<count;++i) {
        const float t=(static_cast<float>(i)+0.5f)/count;
        const float density=sample(a.x+dx*t,a.y+dy*t,a.z+dz*t);
        opticalDepth += density * extinction * length / static_cast<float>(count);
    }
    return std::exp(-std::min(opticalDepth, 80.0f));
}

void WeatherController::setTarget(const WeatherState& s) {
    target_.cloud=clamp01(s.cloud); target_.rain=clamp01(s.rain);
    target_.fog=clamp01(s.fog);
    target_.wind={finite(s.wind.x)?s.wind.x:0, finite(s.wind.y)?s.wind.y:0,
                  finite(s.wind.z)?s.wind.z:0};
}
void WeatherController::setCurrent(const WeatherState& s) {
    setTarget(s);
    current_ = target_;
}
void WeatherController::update(float dt, float response) {
    if (!finite(dt) || !finite(response) || dt <= 0 || response < 0) return;
    const float blend=1.0f-std::exp(-response*dt);
    current_.cloud += (target_.cloud-current_.cloud)*blend;
    current_.rain += (target_.rain-current_.rain)*blend;
    current_.fog += (target_.fog-current_.fog)*blend;
    current_.wind.x += (target_.wind.x-current_.wind.x)*blend;
    current_.wind.y += (target_.wind.y-current_.wind.y)*blend;
    current_.wind.z += (target_.wind.z-current_.wind.z)*blend;
}

} // namespace cinematic::vfx
