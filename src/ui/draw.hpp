// Immediate-mode 2D drawing in Ursina-style UI coordinates: y runs from -0.5 (bottom) to 0.5
// (top), x from -aspect/2 to aspect/2.  Solid shapes and monospace text (stb_truetype),
// batched into one draw call per flush.
#pragma once

#include <array>
#include <string>
#include <utility>
#include <vector>

#include "render/gl.hpp"

namespace ls::ui {

struct Col {
    float r = 1, g = 1, b = 1, a = 1;
};
inline Col rgb(double r, double g, double b, double a = 1.0) { return {float(r), float(g), float(b), float(a)}; }
inline const Col WHITE{1, 1, 1, 1}, BLACK66{0, 0, 0, 0.66f}, BLACK90{0, 0, 0, 0.9f}, LIGHT_GRAY{0.75f, 0.75f, 0.75f, 1};

using P2d = std::pair<double, double>;

// printf-style formatting into a std::string.
std::string strf(const char* fmt, ...);

// Font height of a text of scale 1, in UI units (Ursina's Text.size).
inline constexpr double TEXT_SIZE = 0.025;

class Draw {
public:
    void init();
    void begin(int width, int height);  // window size in pixels
    void flush();
    double aspect = 16.0 / 9.0;
    int width = 1280, height = 720;

    double left() const { return -aspect / 2; }
    double right() const { return aspect / 2; }
    void tri(P2d a, P2d b, P2d c, Col col);
    void rect(double x0, double y0, double x1, double y1, Col col);
    void quad(double cx, double cy, double w, double h, Col col) { rect(cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2, col); }
    // Quad of size (w, h) whose point `origin` (x, y in -0.5..0.5) sits at (x, y), rotated
    // clockwise by `deg` about that point.
    void rotated_quad(double x, double y, double w, double h, double ox, double oy, double deg, Col col);
    void circle(double cx, double cy, double r, Col col, int seg = 32);
    void line(const std::vector<P2d>& pts, double thickness_px, const std::vector<Col>& cols);
    void line(const std::vector<P2d>& pts, double thickness_px, Col col) { line(pts, thickness_px, std::vector<Col>{col}); }
    // Multi-line text; origin like Ursina's Text.origin: (-0.5, 0.5) = top left at (x, y).
    void text(const std::string& s, double x, double y, double scale, double ox, double oy, Col col);
    P2d text_size(const std::string& s, double scale) const;  // width, height in UI units

private:
    struct V {
        float x, y, u, v, r, g, b, a;
    };
    std::vector<V> verts_;
    render::Program prog_;
    GLuint vao_ = 0, vbo_ = 0, tex_ = 0;
    struct Glyph {
        float x0, y0, x1, y1, s0, t0, s1, t1, adv;
    };
    std::array<Glyph, 96> glyphs_{};
    float px_ = 48.0f, ascent_ = 38.0f;
    void put(double x, double y, double u, double v, Col c);
};

}  // namespace ls::ui
