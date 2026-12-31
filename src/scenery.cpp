#include "paint.hpp"
#include <random>
#include <memory>
#include <utility>

namespace piper {
namespace {
constexpr int size = 4096;
constexpr double focal = 785;
struct Camera {
    Vec eye;
    Frame view;
    Vec local(Vec p) const { return view.body(p - eye); }
    Point project(Vec v) const { return {640 + focal*v.y / v.x, 360 + focal*v.z / v.x}; }
    // Clip faces that cross the near plane before projection.
    void face(Paint g, int color, std::initializer_list<Vec> points, double opacity = 1) const {
        Vec last = local(*(points.end() - 1));
        cairo_new_path(g.c);
        auto vertex = [&](Vec v) { Point p = project(v); cairo_line_to(g.c, p.x, p.y); };
        for (auto p : points) {
            Vec v = local(p);
            if ((last.x > .12) != (v.x > .12))
                vertex(last + (v - last) * ((.12 - last.x) / (v.x - last.x)));
            if (v.x > .12) vertex(v);
            last = v;
        }
        g.color(color, opacity);
        cairo_fill(g.c);
    }
};

uint32_t hash(unsigned x) {
    x ^= x >> 16;
    x *= 0x7feb352d;
    x ^= x >> 15;
    x *= 0x846ca68b;
    return x ^ (x >> 16);
}
uint32_t blend(uint32_t a, uint32_t b, unsigned mix) {
    constexpr uint32_t rb = 0xff00ff, green = 0xff00;
    return 0xff000000u | (((a & rb) * (256 - mix) + (b & rb) * mix) >> 8 & rb)
           | (((a & green) * (256 - mix) + (b & green) * mix) >> 8 & green);
}

void sky(Paint g, const Camera& cam) {
    double pitch = cam.view.pitch(), roll = cam.view.bank();
    cairo_save(g.c);
    cairo_translate(g.c, 640, 360);
    cairo_rotate(g.c, -roll);
    double horizon = clamp(focal * std::tan(pitch), -860., 860.);
    cairo_translate(g.c, 0, horizon);
    g.gradient(-650, 0, 0x397bb6, 0xdcebee);
    cairo_paint(g.c);
    // Distant ridges are a continuous panorama around the level horizon.
    double heading = cam.view.heading();
    for (int layer = 0; layer < 4; ++layer) {
        cairo_move_to(g.c, -900, 10);
        for (int i = -900; i <= 900; i += 3) {
            double a = heading + std::atan(i / focal);
            double h = 1 + .27 * sin(7 * a + layer * 4) + .18 * sin(13 * a - layer) + .13 * cos(27 * a + layer)
                       + .063 * sin(67 * a + layer * 2) + .025 * cos(203 * a) + .01 * sin(535 * a);
            double y = -h * (74 - 22 * layer) * std::hypot(double(i), focal) / focal;
            cairo_line_to(g.c, i, y);
        }
        cairo_line_to(g.c, 900, 12);
        constexpr int colors[] = {0xb0c9da, 0x94b4c5, 0x789da7, 0x638781};
        g.color(colors[layer]);
        cairo_fill(g.c);
    }
    cairo_restore(g.c);
}

// Sample the plane under each camera ray. The local strip and its grass
// detail are in meters, independent of the coarser surrounding farm map.
void terrain(cairo_surface_t* surface, const Camera& cam, const uint32_t* map) {
    cairo_surface_flush(surface);
    auto dst = reinterpret_cast<uint32_t*>(cairo_image_surface_get_data(surface));
    int stride = cairo_image_surface_get_stride(surface) / 4;
    Vec base = cam.view.f * focal - cam.view.r * 640 - cam.view.d * 360;
    for (int row = 0; row < height; ++row) {
        Vec ray = base + cam.view.d * row;
        if (ray.z <= 0 && ray.z + cam.view.r.z * width <= 0) continue;
        for (int i = 0; i < width; ++i, ray = ray + cam.view.r) {
            if (ray.z < .0001) continue;
            double t = -cam.eye.z / ray.z;
            double dist = t * focal;
            if (dist > 10000) { dst[row * stride + i] = 0xff638781; continue; }
            double x = cam.eye.x + ray.x * t, y = cam.eye.y + ray.y * t;
            int ix = int(8192 + x * .5) & (size - 1), iy = int(8274 + y * .5) & (size - 1);
            uint32_t land = map[ix * size + iy];
            if (x > -90 && x < 1050 && y > -83 && y < 157) {
                double lateral = std::abs(y);
                bool strip = x >= 0 && x <= runwayLength && lateral < halfWidth;
                bool track = (std::abs(x - 65) < 6 && y > 0 && y < 95)
                             || (x > 45 && x < 254 && y > 74 && y < 111);
                if (strip) {
                    land = int(x / 14) % 2 ? 0x9ba554 : 0x95a150;
                    if (std::abs(lateral - 1.0) < .28) land = 0xabb067;
                    double end = std::min(x, runwayLength - x);
                    if ((lateral > 19 && lateral < 21 && std::fmod(x, 40.) < 8) ||
                            (end < 6 && lateral > 4 && int(lateral / 2) % 2)) land = 0xf5ebca;
                } else if (track) land = 0xb5ad79;
                else land = 0x788e44;
                if (dist < 480) {
                    int tone = int(hash(unsigned((int(x * 1.8) + 14000) * 12347 + int(y * 2))) % 13) - 6;
                    if (dist < 110) tone += int(hash(unsigned((int(x * 19) + 20000) * 7823 + int(y * 13))) % 23) - 11;
                    land += tone * 0x10101;
                }
            }
            unsigned fog = unsigned(254 * dist / (dist + 2100));
            uint32_t result = blend(land, 0x91ada9, fog);
            if (dist > 4000) result = blend(result, 0x638781, unsigned((dist - 4000) * 256 / 6000));
            dst[row * stride + i] = result;
        }
    }
    cairo_surface_mark_dirty(surface);
}

void hangar(Paint g, const Camera& camera, Vec center, int wall) {
    auto v = [&](double x, double y, double h) { return center + Vec{x, y, -h}; };
    auto face = [&](int c, std::initializer_list<Vec> vs) { camera.face(g, c, vs); };
    double s = camera.eye.x < center.x ? -16 : 16;
    double y = camera.eye.y < center.y ? -11 : 11;
    camera.face(g, 0x262c21, {v(-16, -11, 0), v(16, -11, 0), v(21, -7, 0),
                              v(21, 16, 0), v(-12, 16, 0), v(-16, 11, 0)
                             }, .35);
    face(wall, {v(s, -11, 0), v(s, 11, 0), v(s, 11, 7), v(s, 0, 10), v(s, -11, 7)});
    face(wall, {v(-16, y, 0), v(16, y, 0), v(16, y, 7), v(-16, y, 7)});
    for (int x = -15; x <= 15; x += 3)
        face(0xede4c6, {v(x, y, 0), v(x + .21, y, 0), v(x + .21, y, 7), v(x, y, 7)});
    for (int x : {-13, 3}) {
        face(0xeedfc9, {v(x, y, 0), v(x + 10, y, 0), v(x + 10, y, 6), v(x, y, 6)});
        face(0x40494a, {v(x + .3, y, 0), v(x + 9.7, y, 0), v(x + 9.7, y, 5.6), v(x + .3, y, 5.6)});
    }
    double first = y > 0 ? -12 : 12;
    for (double side : {first, -first})
        if (camera.eye.z < -10 || side * y > 0)
            face(side < 0 ? 0xb2bab5 : 0x788684, {v(-17, side, 6.7), v(17, side, 6.7), v(17, 0, 10), v(-17, 0, 10)});
}

void cub(Paint g, const Camera& camera, const Aircraft& a) {
    auto v = [&](double x, double y, double z) { return a.pos + a.axes.world({x, y, z}); };
    auto face = [&](int c, std::initializer_list<Vec> ps) {camera.face(g, c, ps);};
    for (int s : {-1, 1}) {
        face(0x464439, {v(0, 0, 0), v(.12, s * .94, .97), v(.25, s * .94, .97), v(.3, 0, 0)});
        auto w = camera.project(camera.local(v(.23, .94 * s, .91)));
        g.circle(w.x, w.y, 12, 0x222421);
        g.circle(w.x, w.y, 7, 0x41443f);
        g.circle(w.x, w.y, 4, 0xd9a633);
    }
    face(0xbd7615, {v(.7, -.43, -.8), v(.7, .43, -.8), v(.7, .4, .45), v(.7, -.4, .45)});
    for (int s : {-1, 1}) {
        face(0xe89615, {v(.7, .43 * s, -.8), v(-1, .43 * s, -.8), v(-4.4, 0, .1), v(.7, .4 * s, .45)});
        face(0x394851, {v(.4, .44 * s, -.73), v(-.94, .44 * s, -.73), v(-1, .44 * s, -.1), v(.4, .44 * s, -.1)});
        face(0x342f28, {v(-1, .43 * s, -.02), v(-2.7, .21 * s, -.04), v(-2.4, .24 * s, -.12),
                        v(-4.38, 0, -.015), v(-2.2, .28 * s, .05), v(-2.39, .26 * s, .10), v(-1, .43 * s, .1)
                       });
        for (double end : {-.72, .45})
            face(0x58472c, {v(.1, .4 * s, .37), v(end, 3.9 * s, -.82), v(end, 3.9 * s, -.88), v(.1, .4 * s, .29)});
    }
    face(0xf8b423, {v(-1, -.43, -.8), v(-1, .43, -.8), v(-4.4, 0, .1)});
    face(0x35414a, {v(-1, -.37, -.78), v(-1, .37, -.78), v(-1.85, .28, -.57), v(-1.85, -.28, -.57)});
    face(0xffc325, {v(.74, -5.2, -.85), v(.96, 0, -.85), v(.74, 5.2, -.85),
                    v(-.7, 5.35, -.85), v(-.96, 4.9, -.85), v(-.96, -4.9, -.85), v(-.7, -5.35, -.85)
                   });
    face(0xfede66, {v(.45, -5.2, -.85), v(.74, -5.2, -.85), v(.74, 5.2, -.85), v(.45, 5.2, -.85)});
    for (double s : {-1., 1.}) {
        face(0xe8a11f, {v(-.96, s * 2.4, -.85), v(-.96, s * 4.9, -.85),
                        v(-.64, s * 5.2, -.85), v(-.64, s * 2.4, -.85)
                       });
        for (double y : {4.25, 4.6})
            face(0x363634, {v(.77, s * y, -.85), v(-.96, s * y, -.85), v(-.96, s * (y + .14), -.85),
                            v(.76, s * (y + .14), -.85)
                           });
    }
    face(0xffbc1d, {v(-3.4, 0, 0), v(-4, 1.6, 0), v(-4.55, 1.55, 0), v(-4.55, -1.55, 0), v(-4, -1.6, 0)});
    face(0xc38319, {v(-4.23, 1.6, 0), v(-4.27, 1.6, 0), v(-4.27, -1.6, 0), v(-4.23, -1.6, 0)});
    face(0xd98912, {v(-3.25, 0, 0), v(-4.05, 0, -1.07), v(-4.52, 0, -1), v(-4.59, 0, .16)});
    face(0x2e3029, {v(-3.9, 0, -.85), v(-4.53, 0, -.79), v(-4.53, 0, -.64), v(-3.8, 0, -.71)});
    auto tail = camera.project(camera.local(v(-4.36, 0, .19)));
    g.circle(tail.x, tail.y, 5, 0x242826);
}
} // namespace

Scene::Scene() : map(size * size) {
    std::mt19937 rng(36);
    auto tile = cairo_image_surface_create_for_data(reinterpret_cast<unsigned char*>(map.data()),
                CAIRO_FORMAT_RGB24, size, size, size * 4);
    Paint g{cairo_create(tile)};
    constexpr int crops[] = {0x819651, 0xa0ac64, 0x849450, 0xcaba70, 0x758b48, 0x5e8146,
                             0xb3ac6d, 0x548054, 0x91a755, 0x9d9957, 0xa4b055
                            };
    g.rect(0, 0, size, size, 0x526f49);
    for (int x = 0; x < size; x += 128) for (int y = 0; y < size;) {
            int h = 64 + int(rng() % 4) * 32, color = crops[rng() % 11];
            g.rect(x + 1, y + 1, 126, h - 2, color);
            for (int k = 3; k < 127; k += 4) g.rect(x + k, y + 1, 1, h - 2, 0x3e512b, .12);
            if (x % 512 == 0) g.rect(x, y, 2, h, 0xc2bb97);
            y += h;
        }
    for (int n = 0; n < 220; ++n) {
        int x = int(rng() % size), y = int(rng() % size);
        for (int j = 0; j < 35; ++j)
            g.circle(x + int(rng() % 110), y + int(rng() % 70), 8 + rng() % 22, 0x406940);
    }
    // A winding river east of the field serves as a navigation landmark.
    for (int i : {0, 1}) {
        for (int y = 0; y <= size; y += 4)
            cairo_line_to(g.c, 520 + 96 * sin(2 * pi * y / 1024) + 27 * sin(2 * pi * y / 256), y);
        g.color(i ? 0x548c9b : 0xc5bd90);
        cairo_set_line_width(g.c, i ? 20 : 24);
        cairo_stroke(g.c);
    }
    cairo_destroy(g.c);
    cairo_surface_destroy(tile);
    for (int k = 0; k < 8; ++k) {
        foliage[k] = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 96, 128);
        g.c = cairo_create(foliage[k]);
        g.rect(45, 55, 6, 73, 0x56462e);
        constexpr int shades[] = {0x293f2e, 0x365538, 0x476a39, 0x5a783b, 0x719044, 0x8b9c52};
        for (int j = 0; j < 130; ++j) {
            int x = int(rng() % 69) - 34, y = int(rng() % 79) - 39;
            if (x * x + y * y * .74 > 1140) continue;
            int shade = clamp(2 - (x + y) / 22 + int(rng() % 3) - 1, 0, 5);
            g.circle(48 + x, 53 + y, 6 + rng() % 8, shades[shade] + (k % 3) * 0x060400);
        }
        cairo_destroy(g.c);
    }
    for (int i = 0; i < 2400; ++i) {
        double x = int(rng() % 4600) - 1800, y = int(rng() % 3000) - 1500;
        if (i < 360) {x = int(rng() % 1420) - 230; y = (i % 2 ? -1 : 1) * (90 + int(rng() % 43));}
        if (std::abs(y) < 85 || (x < 340 && x > -70 && y > 0 && y < 175)) continue;
        trees.push_back({{x, y, 0}, 6. + rng() % 13, int(rng() % 8)});
    }
}
Scene::~Scene() { for (auto t : foliage) cairo_surface_destroy(t); }

void Scene::draw(cairo_t* c, const Aircraft& a, const Panel& panel) const {
    Paint g{c};
    Camera cam{a.pos + a.axes.world({-.32, 0, -.74}), a.axes};
    if (panel.view == View::chase) {
        double h = a.axes.heading(), pitch = a.axes.pitch() * .45;
        cam.view = {{cos(h), sin(h), 0}, {-sin(h), cos(h), 0}, {0, 0, 1}};
        cam.view.rotate({0, std::tan(pitch), 0});
        cam.eye = a.pos - cam.view.f * 15 - cam.view.d * 4 + cam.view.r * 3.4;
        cam.eye.z = std::min(-1.8, cam.eye.z);
        cam.view.f = (a.pos - cam.eye).normalized();
        cam.view.r = Vec{-cam.view.f.y, cam.view.f.x, 0}.normalized();
        cam.view.d = cam.view.f.cross(cam.view.r);
    } else {
        Frame orig = cam.view;
        cam.view.f = orig.f * cos(panel.look) + orig.r * sin(panel.look);
        cam.view.r = orig.r * cos(panel.look) - orig.f * sin(panel.look);
        cam.view.rotate({0, -.18, 0});
    }
    sky(g, cam);
    terrain(cairo_get_target(c), cam, map.data());
    // The shadow follows the projected wing and fuselage, giving a height
    // cue in the flare, especially from the trailing camera.
    if (a.altitude() < 120) {
        auto shadow = [&](double x, double y) {
            Vec p = a.pos + a.axes.world({x, y, -.8});
            return Vec{p.x - .55 * p.z, p.y - .53 * p.z, 0};
        };
        double opacity = .35 * (1. - a.altitude() / 120.);
        cam.face(g, 0x171f17, {shadow(.9, -5.35), shadow(.9, 5.35), shadow(-.8, 5.35),
                               shadow(-.8, .4), shadow(-3.5, .14), shadow(-3.9, 1.6), shadow(-4.5, 1.6),
                               shadow(-4.5, -1.6), shadow(-3.9, -1.6), shadow(-3.5, -.14), shadow(-.8, -.4),
                               shadow(-.8, -5.35)
                              }, opacity);
    }
    // Back-to-front ordering for trees, hangars and the field markers.
    std::vector<std::pair<double, int>> visible;
    visible.reserve(trees.size());
    for (size_t i = 0; i < trees.size(); ++i) {
        Vec p = cam.local(trees[i].pos);
        if (p.x > 2 && std::abs(p.y) < .86 * p.x + 18 && std::abs(p.z) < .48 * p.x + 20)
            visible.emplace_back(p.x, int(i));
    }
    for (int i = 1; i <= hangarCount; ++i)
        visible.emplace_back(cam.local({hangarSpacing * i, hangarEast, 0}).x, -i);
    std::sort(visible.rbegin(), visible.rend());
    // Cast short shadows on the level terrain before painting the foliage.
    for (auto [depth, i] : visible) {
        if (i < 0 || depth > 950) continue;
        const Tree& t = trees[i];
        auto foot = [&](double x, double y) { return t.pos + Vec{x * t.size, y * t.size, 0}; };
        cam.face(g, 0x1b2b21, {foot(0, 0), foot(.48, .14), foot(.8, .2), foot(.98, .54),
                               foot(.87, .8), foot(.36, .86), foot(.13, .52)
                              }, .32 * (1. - depth / 950));
    }
    for (auto [depth, i] : visible) {
        if (i < 0) {
            hangar(g, cam, {-hangarSpacing * i, hangarEast, 0}, i == -2 ? 0x556960 : 0xab4936);
            continue;
        }
        const Tree& tree = trees[i];
        Point b = cam.project(cam.local(tree.pos));
        double scale = focal * tree.size / (depth * 128);
        cairo_save(c);
        cairo_translate(c, b.x, b.y);
        cairo_rotate(c, -cam.view.bank());
        cairo_scale(c, scale, scale);
        cairo_set_source_surface(c, foliage[tree.kind], -48, -128);
        cairo_pattern_set_filter(cairo_get_source(c), CAIRO_FILTER_BILINEAR);
        cairo_rectangle(c, -48, -128, 96, 128);
        cairo_clip(c);
        cairo_paint_with_alpha(c, clamp(1. - depth / 3200, .16, 1.));
        cairo_restore(c);
    }
    for (int side : {-1, 1}) for (int i = 0; i <= runwayLength; i += 40) {
            Vec b{double(i), side*(halfWidth + .5), 0};
            Vec p = cam.local(b);
            if (p.x < 1 || std::abs(p.y) > p.x) continue;
            auto bottom = cam.project(p), top = cam.project(cam.local(b + Vec{0, 0, -.65}));
            g.line(bottom.x, bottom.y, top.x, top.y, 230 / p.x, 0xfbf3d9);
            g.circle(top.x, top.y, 115 / p.x, 0xd96b38);
        }
    Vec sock = cam.local({115, 46, 0});
    if (sock.x > 2 && std::abs(sock.y) < sock.x) {
        auto base = cam.project(sock), tip = cam.project(cam.local({115, 46, -7}));
        g.line(tip.x, tip.y, base.x, base.y, 105 / sock.x, 0xe9e3ce);
        cairo_save(c);
        cairo_translate(c, tip.x, tip.y);
        cairo_rotate(c, -cam.view.bank());
        cairo_scale(c, focal / sock.x, focal / sock.x);
        for (int i = 0; i < 5;
                ++i) g.rect(.12 + i * .105, i * .35, .65 - i * .073, .36, i % 2 ? 0xfff6de : 0xef542c);
        cairo_restore(c);
    }
    if (panel.view == View::chase) cub(g, cam, a);
}
}
