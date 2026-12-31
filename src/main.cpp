#include "flight.hpp"
#include <iostream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace piper {
#ifndef PIPER_HEADLESS_ONLY
int fly(Start start, bool chase);
void snapshot(const Aircraft&, const Controls&, const std::string& path, bool chase);
#endif

// Batch control stream. Each line holds one set of inputs for a time interval.
int simulate(Start start, const std::string& image, bool chase) {
    Aircraft a;
    Controls u;
    a.reset(start, u);
    std::cout << "seconds,north_m,east_m,agl_ft,mph,vsi_fpm,bank_deg,pitch_deg,heading_deg,alpha_deg,state\n";
    auto print = [&] {
        std::cout << std::fixed << std::setprecision(2)
                  << a.time << ',' << a.pos.x << ',' << a.pos.y << ',' << a.altitude()*feet
                  << ',' << a.speed()*mph << ',' << -a.velocity.z*feet * 60 << ','
                  << a.axes.bank() / deg << ',' << a.axes.pitch() / deg << ','
                  << std::fmod(a.axes.heading() / deg + 360, 360) << ',' << a.alpha / deg << ','
                  << (!a.damage.empty() ? a.damage : a.ground ? "ground" :
                      a.stalled ? "stall" : "flight") << std::endl;
    };
    print();
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line.empty() || line.front() == '#') continue;
        std::istringstream row(line);
        double t;
        if (!(row >> t >> u.throttle >> u.pitch >> u.roll >> u.rudder >> u.trim >> u.brake)
                || t < dt / 2 || t > 3600 || u.throttle < 0 || u.throttle > 1 || u.brake < 0 || u.brake > 1
                || std::abs(u.pitch) > 1 || std::abs(u.roll) > 1 || std::abs(u.rudder) > 1 || std::abs(u.trim) > 1)
            throw std::runtime_error("Expected seconds throttle pitch roll rudder trim brake within range.");
        u.overrideRudder = u.rudder != 0;
        int steps = int(std::round(t / dt));
        for (int i = 0; i < steps && a.damage.empty(); ++i) a.step(u);
        print();
        if (!a.damage.empty()) break;
    }
#ifndef PIPER_HEADLESS_ONLY
    if (!image.empty()) snapshot(a, u, image, chase);
#else
    (void)image;
    (void)chase;
#endif
    return a.damage.empty() ? 0 : 2;
}
}

int main(int argc, char** argv) try {
    using namespace piper;
    Start start = Start::runway;
    std::string image;
    bool chase = false;
#ifdef PIPER_HEADLESS_ONLY
    bool batch = true;
#else
    bool batch = false;
#endif
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--headless") batch = true;
        else if (arg == "--final") start = Start::final;
        else if (arg == "--apron") start = Start::apron;
#ifndef PIPER_HEADLESS_ONLY
        else if (arg == "--snapshot" && i + 1 < argc) { batch = true; image = argv[++i]; }
        else if (arg == "--chase") chase = true;
#endif
        else {
            std::cout << "piper [--final | --apron] [--headless]"
#ifndef PIPER_HEADLESS_ONLY
                      << " [--snapshot file.png] [--chase]"
#endif
                      << "\nBatch input per line: seconds throttle pitch roll rudder trim brake\n";
            return arg == "--help" ? 0 : 1;
        }
    }
    if (batch) return simulate(start, image, chase);
#ifndef PIPER_HEADLESS_ONLY
    return fly(start, chase);
#endif
} catch (const std::exception& e) {
    std::cerr << "Piper: " << e.what() << '\n';
    return 1;
}
