// Immediate-mode 2D drawing in Ursina-style UI coordinates: y runs from -0.5 (bottom) to 0.5
// (top), x from -aspect/2 to aspect/2.  Solid shapes and text (stb_truetype),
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

// The game's fonts: Chakra Petch bold / bold italic / medium and Inter (body text).
enum class Font { Bold, BoldItalic, Medium, Body, Count };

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
    // Multi-line text; origin like Ursina's Text.origin: (-0.5, 0.5) = top left at (x, y).  `scale` 1 is the
    // letter size of a TEXT_SIZE line in the original HUD font.
    void text(const std::string& s, double x, double y, double scale, double ox, double oy, Col col,
              Font f = Font::Medium);
    P2d text_size(const std::string& s, double scale, Font f = Font::Medium) const;  // width, height in UI units

    void poly(const std::vector<P2d>& pts, Col col);  // convex polygon
    // One line of proportional text.  `size` is the font size (em) in UI units, `tracking` the extra
    // space after each glyph in em (CSS letter-spacing).  (x, y): the point `ox` along the line
    // (-0.5 left, 0 centre, 0.5 right) at the line's vertical centre.
    void label(const std::string& s, double x, double y, Font f, double size, Col col, double ox = -0.5,
               double tracking = 0.0);
    double measure(const std::string& s, Font f, double size, double tracking = 0.0) const;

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
    struct FontData {
        std::array<Glyph, 96> glyphs{};
        float px = 48.0f, ascent = 38.0f, descent = -10.0f, em = 40.0f;  // in baked pixels
    };
    std::array<FontData, size_t(Font::Count)> fonts_{};
    static double line_width(const FontData& fd, const std::string& line);  // in baked pixels
    static double text_k(const FontData& fd, double scale);
    void put(double x, double y, double u, double v, Col c);
};

}  // namespace ls::ui
