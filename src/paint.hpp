#pragma once
#include "display.hpp"
#include <initializer_list>
#include <utility>

namespace piper {
struct Point { double x, y; };
struct Paint {
    cairo_t* c;
    void color(int rgb, double alpha = 1) const {
        cairo_set_source_rgba(c, ((rgb >> 16) & 255) / 255., ((rgb >> 8) & 255) / 255., (rgb & 255) / 255.,
                              alpha);
    }
    void rect(double x, double y, double w, double h, int rgb, double a = 1) const {
        color(rgb, a);
        cairo_rectangle(c, x, y, w, h);
        cairo_fill(c);
    }
    void round(double x, double y, double w, double h, double r, int rgb, double a = 1) const {
        color(rgb, a);
        cairo_new_sub_path(c);
        cairo_arc(c, x + w - r, y + r, r, -pi / 2, 0);
        cairo_arc(c, x + w - r, y + h - r, r, 0, pi / 2);
        cairo_arc(c, x + r, y + h - r, r, pi / 2, pi);
        cairo_arc(c, x + r, y + r, r, pi, 1.5 * pi);
        cairo_fill(c);
    }
    void circle(double x, double y, double radius, int rgb, double a = 1) const {
        color(rgb, a);
        cairo_arc(c, x, y, radius, 0, 2 * pi);
        cairo_fill(c);
    }
    void path(std::initializer_list<Point> points) const {
        cairo_new_path(c);
        for (auto p : points) cairo_line_to(c, p.x, p.y);
    }
    void poly(std::initializer_list<Point> points, int rgb, double a = 1) const {
        color(rgb, a);
        path(points);
        cairo_fill(c);
    }
    void line(double x, double y, double u, double v, double size, int rgb, double a = 1) const {
        color(rgb, a);
        cairo_set_line_width(c, size);
        cairo_move_to(c, x, y);
        cairo_line_to(c, u, v);
        cairo_stroke(c);
    }
    void gradient(double y0, double y1, int top, int bottom) const {
        auto pat = cairo_pattern_create_linear(0, y0, 0, y1);
        for (int i : {0, 1}) {
            int k = i ? bottom : top;
            cairo_pattern_add_color_stop_rgb(pat, i, (k >> 16) / 255., ((k >> 8) & 255) / 255., (k & 255) / 255.);
        }
        cairo_set_source(c, pat);
        cairo_pattern_destroy(pat);
    }
    void text(double x, double y, double size, const std::string& s, int rgb,
              double align = .5, bool bold = true) const {
        color(rgb);
        cairo_select_font_face(c, "sans-serif", CAIRO_FONT_SLANT_NORMAL,
                               bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(c, size);
        cairo_text_extents_t t;
        cairo_text_extents(c, s.c_str(), &t);
        cairo_move_to(c, x - align * t.x_advance, y);
        cairo_show_text(c, s.c_str());
    }
};
}
