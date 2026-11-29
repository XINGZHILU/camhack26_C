#include "ui/draw.hpp"

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <sstream>
#include <stdexcept>

namespace ls::ui {

static const char* VERT = R"(#version 330 core
in vec2 a_pos;
in vec2 a_uv;
in vec4 a_colour;
out vec2 uv;
out vec4 col;
void main() { gl_Position = vec4(a_pos, 0.0, 1.0); uv = a_uv; col = a_colour; }
)";
static const char* FRAG = R"(#version 330 core
uniform sampler2D tex;
in vec2 uv;
in vec4 col;
out vec4 out_color;
void main() { out_color = vec4(col.rgb, col.a * (uv.x < 0.0 ? 1.0 : texture(tex, uv).r)); }
)";

std::string strf(const char* fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    return buf;
}

static constexpr int ATLAS_W = 1024;  // atlas width; each font gets a band of it

void Draw::init() {
    prog_ = render::Program(VERT, FRAG);
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(V), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(V), (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(V), (void*)(4 * sizeof(float)));
    glBindVertexArray(0);

    // Every font is baked into its own horizontal band of one atlas, so all UI is still one draw call.
    // Bake sizes are close to the on-screen sizes each font is used at, which keeps small text crisp.
    struct Spec { const char* file; float px; int band; };
    const Spec specs[size_t(Font::Count)] = {{"fonts/ChakraPetch-Bold.ttf", 48, 512},
                                             {"fonts/ChakraPetch-BoldItalic.ttf", 88, 1024},
                                             {"fonts/ChakraPetch-Medium.ttf", 32, 512},
                                             {"fonts/Inter.ttf", 36, 512}};
    int atlas_h = 0;
    for (const Spec& s : specs) atlas_h += s.band;
    std::vector<unsigned char> bitmap(size_t(ATLAS_W) * atlas_h);
    int band_y = 0;
    for (size_t f = 0; f < size_t(Font::Count); ++f) {
        const Spec& s = specs[f];
        std::string ttf = render::read_asset(s.file);
        auto* data = reinterpret_cast<const unsigned char*>(ttf.data());
        stbtt_bakedchar baked[96];
        if (stbtt_BakeFontBitmap(data, 0, s.px, bitmap.data() + size_t(band_y) * ATLAS_W, ATLAS_W, s.band, 32, 96, baked) <= 0)
            throw std::runtime_error(std::string("font atlas too small for ") + s.file);
        stbtt_fontinfo info;
        stbtt_InitFont(&info, data, stbtt_GetFontOffsetForIndex(data, 0));
        int asc, desc, gap;
        stbtt_GetFontVMetrics(&info, &asc, &desc, &gap);
        float k = stbtt_ScaleForPixelHeight(&info, s.px);
        FontData& fd = fonts_[f];
        fd.px = s.px;
        fd.ascent = float(asc) * k;
        fd.descent = float(desc) * k;
        fd.em = k * s.px / stbtt_ScaleForMappingEmToPixels(&info, s.px);  // units-per-em in baked pixels
        for (int i = 0; i < 96; ++i) {
            const auto& b = baked[i];
            fd.glyphs[i] = {b.xoff, b.yoff, b.xoff + float(b.x1 - b.x0), b.yoff + float(b.y1 - b.y0),
                            b.x0 / float(ATLAS_W), (band_y + b.y0) / float(atlas_h), b.x1 / float(ATLAS_W),
                            (band_y + b.y1) / float(atlas_h), b.xadvance};
        }
        band_y += s.band;
    }
    glGenTextures(1, &tex_);
    glBindTexture(GL_TEXTURE_2D, tex_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, ATLAS_W, atlas_h, 0, GL_RED, GL_UNSIGNED_BYTE, bitmap.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
}

void Draw::begin(int w, int h) {
    width = w;
    height = h;
    aspect = double(w) / double(std::max(h, 1));
    verts_.clear();
}

void Draw::put(double x, double y, double u, double v, Col c) {
    verts_.push_back({float(x / (aspect / 2)), float(y * 2.0), float(u), float(v), c.r, c.g, c.b, c.a});
}

void Draw::tri(P2d a, P2d b, P2d c, Col col) {
    put(a.first, a.second, -1, -1, col);
    put(b.first, b.second, -1, -1, col);
    put(c.first, c.second, -1, -1, col);
}

void Draw::rect(double x0, double y0, double x1, double y1, Col col) {
    tri({x0, y0}, {x1, y0}, {x1, y1}, col);
    tri({x0, y0}, {x1, y1}, {x0, y1}, col);
}

void Draw::rotated_quad(double x, double y, double w, double h, double ox, double oy, double deg, Col col) {
    double a = deg * M_PI / 180.0, ca = std::cos(a), sa = std::sin(a);
    auto at = [&](double lx, double ly) {  // corner relative to the origin point, turned clockwise
        lx = (lx - ox) * w;
        ly = (ly - oy) * h;
        return P2d{x + lx * ca + ly * sa, y - lx * sa + ly * ca};
    };
    P2d p0 = at(-0.5, -0.5), p1 = at(0.5, -0.5), p2 = at(0.5, 0.5), p3 = at(-0.5, 0.5);
    tri(p0, p1, p2, col);
    tri(p0, p2, p3, col);
}

void Draw::circle(double cx, double cy, double r, Col col, int seg) {
    for (int i = 0; i < seg; ++i) {
        double a0 = 2 * M_PI * i / seg, a1 = 2 * M_PI * (i + 1) / seg;
        tri({cx, cy}, {cx + r * std::cos(a0), cy + r * std::sin(a0)}, {cx + r * std::cos(a1), cy + r * std::sin(a1)}, col);
    }
}

void Draw::line(const std::vector<P2d>& pts, double thickness_px, const std::vector<Col>& cols) {
    double hw = 0.5 * thickness_px / double(height);
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
        auto [x0, y0] = pts[i];
        auto [x1, y1] = pts[i + 1];
        double dx = x1 - x0, dy = y1 - y0, l = std::hypot(dx, dy);
        if (l < 1e-9) continue;
        double nx = -dy / l * hw, ny = dx / l * hw;
        Col c0 = cols[std::min(i, cols.size() - 1)], c1 = cols[std::min(i + 1, cols.size() - 1)];
        put(x0 - nx, y0 - ny, -1, -1, c0);
        put(x1 - nx, y1 - ny, -1, -1, c1);
        put(x1 + nx, y1 + ny, -1, -1, c1);
        put(x0 - nx, y0 - ny, -1, -1, c0);
        put(x1 + nx, y1 + ny, -1, -1, c1);
        put(x0 + nx, y0 + ny, -1, -1, c0);
    }
}

static std::vector<std::string> split_lines(const std::string& s) {
    std::vector<std::string> out;
    std::stringstream ss(s);
    std::string line;
    while (std::getline(ss, line)) out.push_back(line);
    if (!s.empty() && s.back() == '\n') out.push_back("");
    return out;
}

// UI units per baked pixel for text() at `scale`.  Sized by the em, so letters are as big as they were in
// the HUD's original font (Bitstream Vera, whose line height TEXT_SIZE was 1.164 em) whatever the font.
double Draw::text_k(const FontData& fd, double scale) { return TEXT_SIZE * scale / (1.164 * fd.em); }

double Draw::line_width(const FontData& fd, const std::string& line) {
    double w = 0.0;
    for (unsigned char ch : line) w += fd.glyphs[(ch < 32 || ch >= 128 ? '?' : ch) - 32].adv;
    return w;
}

P2d Draw::text_size(const std::string& s, double scale, Font f) const {
    if (s.empty()) return {0.0, 0.0};
    const FontData& fd = fonts_[size_t(f)];
    double k = text_k(fd, scale), w = 0.0;
    auto lines = split_lines(s);
    for (auto& l : lines) w = std::max(w, line_width(fd, l));
    return {w * k, double(lines.size()) * fd.px * k};
}

void Draw::text(const std::string& s, double x, double y, double scale, double ox, double oy, Col col, Font f) {
    if (s.empty()) return;
    const FontData& fd = fonts_[size_t(f)];
    double k = text_k(fd, scale);
    auto [w, h] = text_size(s, scale, f);
    double top = y - (oy - 0.5) * h;  // top of the block
    double left0 = x - (ox + 0.5) * w;
    auto lines = split_lines(s);
    for (size_t li = 0; li < lines.size(); ++li) {
        const std::string& line = lines[li];
        double lw = line_width(fd, line) * k;
        double pen = left0 + (ox + 0.5) * (w - lw);  // lines aligned like the block
        double base = top - (double(li) * fd.px + fd.ascent + 0.1 * fd.px) * k;
        for (unsigned char ch : line) {
            if (ch < 32 || ch >= 128) ch = '?';
            const Glyph& g = fd.glyphs[ch - 32];
            if (ch != ' ') {
                double x0 = pen + g.x0 * k, x1 = pen + g.x1 * k, y0 = base - g.y0 * k, y1 = base - g.y1 * k;
                put(x0, y0, g.s0, g.t0, col);
                put(x1, y0, g.s1, g.t0, col);
                put(x1, y1, g.s1, g.t1, col);
                put(x0, y0, g.s0, g.t0, col);
                put(x1, y1, g.s1, g.t1, col);
                put(x0, y1, g.s0, g.t1, col);
            }
            pen += g.adv * k;
        }
    }
}

void Draw::poly(const std::vector<P2d>& pts, Col col) {
    for (size_t i = 1; i + 1 < pts.size(); ++i) tri(pts[0], pts[i], pts[i + 1], col);
}

double Draw::measure(const std::string& s, Font f, double size, double tracking) const {
    const FontData& fd = fonts_[size_t(f)];
    double k = size / fd.em, w = 0.0;
    for (unsigned char ch : s) {
        if (ch < 32 || ch >= 128) ch = '?';
        w += fd.glyphs[ch - 32].adv * k + tracking * size;
    }
    return s.empty() ? 0.0 : w - tracking * size;  // no letter-spacing after the last glyph
}

void Draw::label(const std::string& s, double x, double y, Font f, double size, Col col, double ox, double tracking) {
    if (s.empty()) return;
    const FontData& fd = fonts_[size_t(f)];
    double k = size / fd.em;
    double pen = x - (ox + 0.5) * measure(s, f, size, tracking);
    double base = y - 0.5 * (fd.ascent + fd.descent) * k;  // centre the ascent..descent box on y
    for (unsigned char ch : s) {
        if (ch < 32 || ch >= 128) ch = '?';
        const Glyph& g = fd.glyphs[ch - 32];
        if (ch != ' ') {
            double x0 = pen + g.x0 * k, x1 = pen + g.x1 * k, y0 = base - g.y0 * k, y1 = base - g.y1 * k;
            put(x0, y0, g.s0, g.t0, col);
            put(x1, y0, g.s1, g.t0, col);
            put(x1, y1, g.s1, g.t1, col);
            put(x0, y0, g.s0, g.t0, col);
            put(x1, y1, g.s1, g.t1, col);
            put(x0, y1, g.s0, g.t1, col);
        }
        pen += g.adv * k + tracking * size;
    }
}

void Draw::flush() {
    if (verts_.empty()) return;
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    prog_.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex_);
    prog_.set_int("tex", 0);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(verts_.size() * sizeof(V)), verts_.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, GLsizei(verts_.size()));
    verts_.clear();
}

}  // namespace ls::ui
