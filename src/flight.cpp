#include "flight.hpp"

namespace piper {
void Frame::rotate(Vec a) {
    Vec w = world(a);
    f = (f + w.cross(f)).normalized();
    d = f.cross(r + w.cross(r)).normalized();
    r = d.cross(f);
}

void Aircraft::reset(Start start, Controls& u) {
    *this = Aircraft{};
    bool assist = u.assist;
    u = Controls{};
    u.assist = assist;
    pos = {30, 0, -1.047};
    if (start == Start::final) {
        pos = {-780, 0, -53.047};
        axes.rotate({0, std::tan(4 * deg), 0});
        velocity = {23.2, 0, 1.32};
        alpha = axes.pitch() + std::atan2(velocity.z, velocity.x);
        u.trim = .43;
        power = u.throttle = .2;
        rpm = 1100;
        ground = false;
        airborneTime = 1;
    } else {
        if (start == Start::apron) {
            pos = {65, 94, -1.047};
            axes = {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}};
        }
        axes.rotate({0, .19, 0});
    }
}

void Aircraft::step(const Controls& u) {
    if (!damage.empty()) return;
    time += dt;
    constexpr double mass = 500, gravity = 9.81, area = 16.6, span = 10.7, chord = 1.57;
    constexpr Vec inertia{690, 890, 1360};
    Vec v = axes.body(velocity);
    const double speed2 = v.dot(v), speed = std::sqrt(speed2);
    const double rho = 1.225 * std::exp(-altitude() / 9400);
    const double qS = .5 * rho * speed2 * area;
    alpha = std::atan2(v.z, std::max(.1, v.x));
    beta = std::atan2(v.y, std::max(1., std::hypot(v.x, v.z)));
    power += ((u.engine ? u.throttle * (u.heat ? .91 : 1.) : 0.) - power) * dt * 4.;
    rpm += ((u.engine ? 650 + power * 1510 + std::min(190., speed * 6) : 0) - rpm) * dt * 3.;
    const double thrust = (1270 * power + (u.engine ? 50 : 0)) / std::sqrt(1 + speed2 / 800);
    rudder = u.rudder;
    if (u.assist && !u.overrideRudder)
        rudder = unit(.19 * u.roll + 1.55 * beta + .35 * omega.x);

    // Approximate lift curve, with a smooth loss of lift beyond the stall.
    double a = clamp(alpha, -.6, .6);
    double separated = clamp((std::abs(a + .025) - .28) / .24, 0., 1.);
    double cl = (.32 + 4.6 * a) * (1 - .79 * separated);
    double groundEffect = .53 + .47 * clamp(altitude() / 4., 0., 1.);
    double cd = .045 + .059 * cl * cl * groundEffect + .72 * separated + .5 * beta * beta;
    stalled = !ground && alpha > .255 && speed > 6;
    double lift = qS * cl * std::cos(beta);
    double drag = qS * cd;
    Vec force = Vec{thrust + lift*std::sin(alpha), -qS*(.55 * beta + .095 * rudder),
                    -lift*std::cos(alpha)} - v.normalized()*drag;

    // Rate derivatives are scaled by the time to travel half a span or chord.
    double tail = qS + 1250 * power;
    double k = .5 / std::max(speed, 9.);
    double p = omega.x * span * k, q = omega.y * chord * k, r = omega.z * span * k;
    Vec moment{
        qS*span*(.058 * u.roll * (1 - .65 * separated) - .51 * p - .067 * beta + .095 * r),
        tail*chord*(.037 - .68 * a + .205 * u.pitch + .112 * u.trim - 10 * q - .07 * separated),
        tail*span*(.098 * beta + .045 * rudder - .18 * r - .009 * u.roll)
    };

    // Each contact acts at its own lever arm, including the steerable tailwheel.
    Vec total = axes.world(force) + Vec{0, 0, mass * gravity};
    bool contact = false;
    auto wheel = [&](Vec hub, bool tailwheel) {
        Vec arm = axes.world(hub);
        double depth = pos.z + arm.z;
        if (depth <= 0) return;
        Vec localVel = velocity + axes.world(omega.cross(hub));
        double normal = std::max(0., tailwheel ? 21500 * depth + 1100 * localVel.z
                                 : 47000 * depth + 3400 * localVel.z);
        if (normal < 1) return;
        contact = true;
        Vec along = axes.f - axes.r * (tailwheel ? .52 * rudder : 0.);
        along.z = 0;
        along = along.normalized();
        Vec across{-along.y, along.x, 0};
        double rolling = .037 + (tailwheel ? 0 : .25 * u.brake);
        double lateral = -.64 * unit(localVel.dot(across) / (.45 + .11 * speed));
        Vec patch = (Vec{0, 0, -1} + across * lateral -
                     along * (rolling * unit(localVel.dot(along) / .25))) * normal;
        total = total + patch;
        moment = moment + hub.cross(axes.body(patch));
    };
    wheel({.23, -.94, 1.15}, false);
    wheel({.23, .94, 1.15}, false);
    wheel({-4.35, 0, .25}, true);

    if (contact && airborneTime > .6) {
        touchdown = std::max(0., velocity.z) * feet * 60;
        landed = true;
        onStrip = pos.x >= 0 && pos.x <= runwayLength && std::abs(pos.y) <= halfWidth;
        if (velocity.z > 4.5) damage = "Hard landing";
    }
    ground = contact;
    airborneTime = ground ? 0 : airborneTime + dt;
    if (airborneTime > 2) landed = false;
    if (pos.z + 5.35 * std::abs(axes.r.z) > .45 || pos.z > -.35)
        damage = "Airframe contact";
    if (pos.z + axes.world({1.7, 0, .88}).z > 0) damage = "Propeller strike";
    if (pos.z > -12 && std::abs(pos.y - hangarEast) < 18) {
        for (int i = 1; i <= hangarCount; ++i) {
            for (Vec point : {
                        Vec{}, Vec{0, 5.35, -.85}, Vec{0, -5.35, -.85},
                        Vec{1.7, 0, 0}, Vec{-4.5, 0, 0}, Vec{0, 0, 1.15}
                    }) {
                Vec p = pos + axes.world(point);
                double side = std::abs(p.y - hangarEast);
                if (std::abs(p.x - i * hangarSpacing) < 16 && side < 11 && -p.z < 10 - 3 * side / 11)
                    damage = "Hangar strike";
            }
        }
    }
    if (!damage.empty()) return;

    // Euler's rigid-body equation followed by semi-implicit integration.
    Vec h{inertia.x * omega.x, inertia.y * omega.y, inertia.z * omega.z};
    Vec torque = moment - omega.cross(h);
    omega = omega + Vec{torque.x / inertia.x, torque.y / inertia.y, torque.z / inertia.z}*dt;
    axes.rotate(omega * dt);
    velocity = velocity + total * (dt / mass);
    // Static rolling resistance keeps an idling Cub from creeping on level grass.
    if (ground && speed < .12 && thrust < mass * gravity * (.037 + .20 * u.brake)) {
        velocity.x = 0;
        velocity.y = 0;
    }
    pos = pos + velocity * dt;
}
}
