#pragma once
#include "flight.hpp"
#include <cairo.h>
#include <array>
#include <cstdint>
#include <vector>

namespace piper {
constexpr int width = 1280, height = 720;
enum class View { cockpit, clear, chase };
struct Panel {
    View view = View::cockpit;
    Start start = Start::runway;
    bool paused = true, help = false, info = true, reversed = false, sound = false;
    double look = 0, mx = -1, my = -1;
    std::string device = "Keyboard", notice;
};

class Scene {
    std::vector<uint32_t> map;
    struct Tree { Vec pos; double size; int kind; };
    std::vector<Tree> trees;
    std::array<cairo_surface_t*, 8> foliage{};
public:
    Scene();
    ~Scene();
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;
    void draw(cairo_t*, const Aircraft&, const Panel&) const;
};
void cockpit(cairo_t*, const Aircraft&, const Controls&, const Panel&);
}
