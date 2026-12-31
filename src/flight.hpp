#pragma once
#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>

namespace piper {
constexpr double pi = std::numbers::pi, deg = pi / 180, dt = 1.0 / 240;
constexpr double feet = 3.28084, mph = 2.23694;
constexpr double runwayLength = 960, halfWidth = 22;
constexpr int hangarCount = 3;
constexpr double hangarSpacing = 65, hangarEast = 125;
using std::clamp;
inline double unit(double x) { return clamp(x, -1., 1.); }
inline double approach(double x, double goal, double step) {
    return x + clamp(goal - x, -step, step);
}
struct Vec {
    double x = 0, y = 0, z = 0;
    Vec operator+(Vec b) const { return {x + b.x, y + b.y, z + b.z}; }
    Vec operator-(Vec b) const { return {x - b.x, y - b.y, z - b.z}; }
    Vec operator*(double k) const { return {x * k, y * k, z * k}; }
    double dot(Vec b) const { return x * b.x + y * b.y + z * b.z; }
    Vec cross(Vec b) const { return {y*b.z - z * b.y, z*b.x - x * b.z, x*b.y - y * b.x}; }
    double length() const { return std::sqrt(dot(*this)); }
    Vec normalized() const { return *this * (1. / std::max(length(), 1e-10)); }
};

// Right handed north/east/down world, forward/right/down aircraft axes.
struct Frame {
    Vec f{1, 0, 0}, r{0, 1, 0}, d{0, 0, 1};
    Vec world(Vec v) const { return f * v.x + r * v.y + d * v.z; }
    Vec body(Vec v) const { return {f.dot(v), r.dot(v), d.dot(v)}; }
    double pitch() const { return -std::asin(unit(f.z)); }
    double bank() const { return std::atan2(r.z, d.z); }
    double heading() const { return std::atan2(f.y, f.x); }
    void rotate(Vec rotation);
};
struct Controls {
    double roll = 0, pitch = 0, rudder = 0, throttle = 0, trim = 0, brake = 0;
    bool engine = true, heat = false, assist = true, overrideRudder = false;
};
enum class Start { runway, apron, final };
struct Aircraft {
    Frame axes;
    Vec pos, velocity, omega;  // SI units, angular rates in body axes
    double time = 0, power = 0, rpm = 650, alpha = 0, beta = 0, rudder = 0;
    double airborneTime = 0, touchdown = 0;
    bool ground = true, stalled = false, landed = false, onStrip = false;
    std::string damage;
    void reset(Start start, Controls& u);
    void step(const Controls& u);
    double altitude() const { return std::max(0., -pos.z - 1.047); }
    double speed() const { return velocity.length(); }
};
}
