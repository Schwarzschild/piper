#include "paint.hpp"
#include <cstdio>
#include <stdexcept>

namespace piper {
namespace {
constexpr int white = 0xfff8df, amber = 0xffc142, mint = 0x80e3bb, ink = 0x102128, gray = 0x9bafb4;
std::string number(double x, int digits = 0) {
    char buf[48];
    std::snprintf(buf, sizeof buf, "%0*d", digits, int(std::round(x)));
    return buf;
}
void dial(Paint g, double x, double y, const char* label, const char* units,
          double value, int lo, int hi, int labels, int minor, int color) {
    cairo_save(g.c);
    cairo_translate(g.c, x, y);
    g.circle(0, 3, 81, 0x080d0e, .9);
    for (auto [r, top, bottom] : {
    std::array<int, 3> {79, 0x9e9c88, 0x282c29},
{77, 0x3f4341, 0x121617}, {71, 0x070e11, 0x404749},
{68, 0x253238, 0x10191d}
        }) {
        g.gradient(-r, r, top, bottom);
        cairo_arc(g.c, 0, 0, r, 0, 2 * pi);
        cairo_fill(g.c);
    }
    auto angle = [&](double n) { return (120 + 300 * (n - lo) / (hi - lo)) * deg; };
    auto tick = [&](double t, double start, double end, double w, int k) {
        g.line(start * cos(t), start * sin(t), end * cos(t), end * sin(t), w, k);
    };
    for (int i = 0; i <= labels * minor; ++i) {
        double n = lo + (hi - lo) * i / double(labels * minor);
        double t = angle(n);
        bool major = i % minor == 0;
        tick(t, major ? 53 : 59, 64, major ? 2.4 : 1.1, major ? white : gray);
        if (major) g.text(43 * cos(t), 43 * sin(t) + 4, 11, number(n), white);
    }
    g.text(0, -17, 9, label, gray);
    g.text(0, 22, 9, units, gray);
    g.round(-27, 42, 54, 19, 4, 0x030a0d);
    g.text(0, 56, 13, number(value), color);
    double t = angle(clamp(value, double(lo), double(hi)));
    cairo_save(g.c);
    cairo_rotate(g.c, t);
    g.poly({{-13, -2.7}, {50, -1.5}, {61, 0}, {50, 1.5}, {-13, 2.7}}, white);
    g.poly({{44, -2}, {61, 0}, {44, 2}}, color);
    cairo_restore(g.c);
    g.circle(0, 0, 7, 0x090e10);
    g.circle(0, 0, 4, 0x73786f);
    g.circle(-1, -1, 2, 0xd2ccb8);
    cairo_restore(g.c);
}
void frame(Paint g) {
    // Windshield rails, top spar and the yellow engine cowling.
    for (int s : {0, 1}) {
        cairo_save(g.c);
        if (s) { cairo_translate(g.c, width, 0); cairo_scale(g.c, -1, 1); }
        g.line(-35, 65, 147, 577, 40, 0x1b231f);
        g.line(-35, 65, 147, 577, 32, 0xa86717);
        g.line(-35, 65, 147, 577, 23, 0xfab723);
        g.line(-26, 65, 156, 577, 4, 0xffdf7c);
        g.line(155, 555, -35, 278, 12, 0x292923);
        g.line(155, 555, -35, 278, 6, 0x846c40);
        cairo_restore(g.c);
    }
    g.rect(0, 0, 1280, 7, 0x252a25);
    g.rect(0, 7, 1280, 3, 0xe5ae2d);
    g.gradient(479, 572, 0xffd04b, 0xb37719);
    cairo_move_to(g.c, 329, 570);
    cairo_curve_to(g.c, 407, 448, 873, 448, 951, 570);
    cairo_fill(g.c);
    g.line(640, 479, 640, 532, 2, 0xcc8e21);
    g.line(640, 479, 640, 532, 1, white);
    g.gradient(525, 720, 0x485053, 0x172025);
    cairo_move_to(g.c, 0, 585);
    cairo_curve_to(g.c, 350, 492, 930, 492, 1280, 585);
    cairo_line_to(g.c, 1280, 720);
    cairo_line_to(g.c, 0, 720);
    cairo_close_path(g.c);
    cairo_fill_preserve(g.c);
    g.color(0x151e20);
    cairo_set_line_width(g.c, 13);
    cairo_stroke_preserve(g.c);
    g.color(0x777868);
    cairo_set_line_width(g.c, 2);
    cairo_stroke(g.c);
    for (double x : {18, 237, 434, 846, 1043, 1262}) for (double y : {594, 701}) {
            g.circle(x, y, 5, 0x111818);
            g.circle(x, y, 3.5, 0x757973);
            g.line(x - 2, y + 2, x + 2, y - 2, 1, 0x171c1b);
        }
}
void compass(Paint g, const Aircraft& a) {
    double h = a.axes.heading() / deg;
    g.round(595, 543, 90, 65, 8, 0x0f1619);
    g.text(640, 563, 11, "HEADING", gray);
    g.text(640, 596, 29, number(std::fmod(std::round(h) + 360, 360), 3), white);
    g.round(592, 625, 96, 21, 10, 0x10171a);
    g.circle(640 + unit(a.beta / .25) * 36, 635, 7, white);
    for (double x : {630, 650}) g.rect(x, 626, 1.5, 18, gray);
    g.text(640, 660, 10, "SLIP", gray);
    g.text(640, 692, 17, "J–3   CUB", amber);
}
void controls(Paint g, const Aircraft& a, const Controls& u) {
    auto bar = [&](double x, double y, std::string name, double n, bool center) {
        g.text(x, y, 11, name, white, 0);
        g.text(x + 170, y, 12, number(n * 100) + "%", mint, 1);
        g.round(x, y + 6, 170, 7, 3, 0x0b1315);
        double w = (center ? 85 : 170) * n;
        g.rect(x + (center ? 85 : 0) + std::min(w, 0.), y + 6, std::abs(w), 7, amber);
        if (center) g.rect(x + 84, y + 4, 2, 11, white);
    };
    bar(44, 600, "THROTTLE", u.throttle, false);
    bar(44, 640, "PITCH TRIM", u.trim, true);
    bar(44, 680, "WHEEL BRAKES", u.brake, false);
    bar(1066, 600, "RUDDER", u.overrideRudder || !u.assist ? u.rudder : a.rudder, true);
    g.round(1066, 629, 70, 68, 7, 0x172429);
    g.rect(1100, 633, 1, 59, 0x627377);
    g.rect(1071, 662, 60, 1, 0x627377);
    g.circle(1100 + 27 * u.roll, 662 + 27 * u.pitch, 5, amber);
    g.text(1150, 646, 11, "STICK", gray, 0);
    g.text(1150, 669, 11, u.engine ? "ENGINE ON" : "ENGINE OFF", u.engine ? mint : amber, 0);
    g.text(1150, 691, 11, u.heat ? "HEAT ON" : "HEAT OFF", u.heat ? amber : white, 0);
}
void help(Paint g, const Panel& p) {
    g.rect(0, 0, width, height, ink, .52);
    g.round(182, 65, 916, 590, 20, 0x10242b, .99);
    g.text(226, 120, 29, "Flight controls", white, 0);
    g.text(1052, 117, 14, "H   /   CLOSE", amber, 1);
    g.text(226, 153, 15, p.device + "     •     Simulation paused", mint, 0);
    int row = 0;
    auto entry = [&](const char* f, const char* input) {
        double y = 199 + row * 35;
        if (!(row % 2)) g.rect(212, y - 21, 855, 34, 0x21363d);
        g.text(226, y, 15, f, white, 0);
        g.text(501, y, 15, input, 0xd2dfdd, 0, false);
        ++row;
    };
    entry("Elevator  /  ailerons", "Stick or W / S for nose down / up, J / L to bank");
    entry("Throttle", "Upper − / + controls or Z / X to decrease / increase");
    entry("Pitch trim", "Lower left / right or ↑ / ↓ for nose down / up");
    entry("Rudder", "← / → to steer or override    •    A toggles coordination");
    entry("Wheel brakes", "Trigger or B    •    Hold to apply both brakes");
    entry("Engine", "E start / stop    •    C carburetor heat");
    entry("View", "V cockpit / clear / chase    •    Hold [ or ] to look sideways");
    entry("Display", "I indicators    •    M sound    •    F11 full screen");
    entry("Joystick", "K center stick    •    Y reverse throttle");
    entry("Practice", "R runway    •    T taxi apron    •    F final approach");
    entry("Session", "Space pause / resume    •    Esc quit");
    g.text(226, 609, 14, "Center the stick before pressing K. Check throttle direction before flying.", amber,
           0);
}
} // namespace

void cockpit(cairo_t* c, const Aircraft& a, const Controls& u, const Panel& p) {
    Paint g{c};
    bool panel = p.view == View::cockpit && std::abs(p.look) < .01;
    if (panel) {
        frame(g);
        dial(g, 339, 628, "AIRSPEED", "MPH", a.speed()*mph, 0, 120, 6, 4, mint);
        dial(g, 513, 620, "ALTITUDE", "FT AGL", a.altitude()*feet, 0, 3000, 6, 5, amber);
        dial(g, 767, 620, "VERTICAL", "FT/MIN", -a.velocity.z * feet * 60, -1500, 1500, 6, 5, mint);
        dial(g, 941, 628, "ENGINE", "RPM", a.rpm, 0, 3000, 6, 5, amber);
        compass(g, a);
        if (p.info) controls(g, a, u);
    }
    if (p.info) {
        g.round(24, 24, 226, 60, 10, ink, .90);
        g.text(42, 49, 17, "PIPER   /   J–3 CUB", white, 0);
        g.text(42, 70, 12, u.overrideRudder ? "RUDDER    OVERRIDE" : u.assist ? "RUDDER    AUTO" :
               "RUDDER    MANUAL", mint, 0);
        g.round(1016, 24, 240, 60, 10, ink, .90);
        g.text(1032, 49, 14, p.device, white, 0);
        g.text(1032, 70, 12, "H   CONTROLS", amber, 0);
        g.text(1238, 70, 12, p.reversed ? "THR   REV" : "THR   STD", gray, 1);
        double dx = runwayLength / 2 - a.pos.x;
        double bearing = std::atan2(-a.pos.y, dx) - a.axes.heading();
        g.round(497, 24, 286, 40, 12, ink, .85);
        cairo_save(c);
        cairo_translate(c, 522, 44);
        cairo_rotate(c, bearing);
        g.poly({{0, -11}, {8, 9}, {0, 5}, {-8, 9}}, amber);
        cairo_restore(c);
        g.text(546, 49, 14, "FIELD   36 / 18", white, 0);
        g.text(761, 49, 14, number(std::hypot(dx, a.pos.y)) + " m", white, 1);
        if (!panel) {
            g.round(193, 647, 894, 49, 11, ink, .90);
            g.text(640, 677, 16, number(a.speed()*mph) + " MPH      " + number(a.altitude()*feet) + " FT      " +
                   number(-a.velocity.z * feet * 60) + " FPM      HDG " + number(std::fmod(std::round(
                               a.axes.heading() / deg) + 360, 360), 3) +
                   "      THR " + number(u.throttle * 100) + "%      TRIM " + number(u.trim * 100) + "%", white);
        }
    }
    auto banner = [&](std::string title, std::string hint, int accent) {
        g.round(335, 105, 610, 81, 13, ink, .93);
        g.text(640, 138, 22, title, accent);
        g.text(640, 167, 15, hint, white);
    };
    if (!a.damage.empty()) banner(a.damage, "R   Runway      T   Taxi apron      F   Final approach", amber);
    else if (p.paused) {
        std::string title = a.time > 0 ? "Paused" : p.start == Start::apron ? "Taxi apron" :
                            p.start == Start::final ? "Final approach   /   36" : "Ready on runway 36";
        banner(title, "SPACE   Fly      R   Runway      T   Taxi apron      F   Final", white);
    } else if (a.stalled) banner("STALL", "High angle of attack", amber);
    else if (a.landed) banner(a.onStrip ? "Touchdown   /   Grass strip" : "Touchdown   /   Off strip",
                                  "Descent rate   " + number(a.touchdown) + " ft/min", a.onStrip ? mint : amber);

    std::string tip = p.notice;
    if (panel && tip.empty() && p.my > 535 && p.my < height && p.mx >= 0 && p.mx < width) {
        if (p.mx < 240) tip = p.my < 616 ? "Throttle   /   Upper − and + or Z and X" :
                                  p.my < 660 ? "Pitch trim   /   Lower left and right or ↑ and ↓" : "Both brakes   /   Trigger or B";
        else if (p.mx < 430) tip = "Airspeed   /   Miles per hour";
        else if (p.mx < 592) tip = "Height above field   /   Feet";
        else if (p.mx < 688) tip = "Heading and sideslip   /   ← and → for rudder";
        else if (p.mx < 850) tip = "Vertical speed   /   Feet per minute";
        else if (p.mx < 1040) tip = "Engine speed   /   E for ignition and C for carb heat";
        else if (p.my < 625) tip = "Rudder   /   ← and →    •    A toggles coordination";
        else if (p.mx < 1145) tip = "Stick   /   W and S for pitch, J and L for roll";
        else tip = p.my < 680 ? "Engine   /   E to start or stop" : "Carburetor heat   /   C to toggle";
    }
    if (!tip.empty()) {
        g.round(325, 427, 630, 44, 10, ink, .94);
        g.text(640, 455, 16, tip, white);
    }
    if (p.help) help(g, p);
}

void snapshot(const Aircraft& a, const Controls& u, const std::string& path, bool chase) {
    auto surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    auto c = cairo_create(surface);
    Scene scene;
    Panel p;
    if (chase) p.view = View::chase;
    p.paused = false;
    scene.draw(c, a, p);
    cockpit(c, a, u, p);
    auto status = cairo_surface_write_to_png(surface, path.c_str());
    cairo_destroy(c);
    cairo_surface_destroy(surface);
    if (status != CAIRO_STATUS_SUCCESS) throw std::runtime_error(cairo_status_to_string(status));
}
}
