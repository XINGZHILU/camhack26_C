#include "ui/draw.hpp"

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <sstream>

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

static constexpr int ATLAS = 512;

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

    std::string ttf = render::read_asset("fonts/VeraMono.ttf");
    auto* data = reinterpret_cast<const unsigned char*>(ttf.data());
    std::vector<unsigned char> bitmap(ATLAS * ATLAS);
    stbtt_bakedchar baked[96];
    stbtt_BakeFontBitmap(data, 0, px_, bitmap.data(), ATLAS, ATLAS, 32, 96, baked);
    stbtt_fontinfo info;
    stbtt_InitFont(&info, data, stbtt_GetFontOffsetForIndex(data, 0));
    int asc, desc, gap;
    stbtt_GetFontVMetrics(&info, &asc, &desc, &gap);
    ascent_ = float(asc) * stbtt_ScaleForPixelHeight(&info, px_);
    for (int i = 0; i < 96; ++i) {
        const auto& b = baked[i];
        glyphs_[i] = {b.xoff, b.yoff, b.xoff + float(b.x1 - b.x0), b.yoff + float(b.y1 - b.y0),
                      b.x0 / float(ATLAS), b.y0 / float(ATLAS), b.x1 / float(ATLAS), b.y1 / float(ATLAS), b.xadvance};
    }
    glGenTextures(1, &tex_);
    glBindTexture(GL_TEXTURE_2D, tex_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, ATLAS, ATLAS, 0, GL_RED, GL_UNSIGNED_BYTE, bitmap.data());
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

P2d Draw::text_size(const std::string& s, double scale) const {
    if (s.empty()) return {0.0, 0.0};
    double k = TEXT_SIZE * scale / px_;
    size_t cols = 0;
    auto lines = split_lines(s);
    for (auto& l : lines) cols = std::max(cols, l.size());
    return {double(cols) * glyphs_[0].adv * k, double(lines.size()) * px_ * k};
}

void Draw::text(const std::string& s, double x, double y, double scale, double ox, double oy, Col col) {
    if (s.empty()) return;
    double k = TEXT_SIZE * scale / px_;
    auto [w, h] = text_size(s, scale);
    double top = y - (oy - 0.5) * h;  // top of the block
    double left0 = x - (ox + 0.5) * w;
    auto lines = split_lines(s);
    for (size_t li = 0; li < lines.size(); ++li) {
        const std::string& line = lines[li];
        double lw = double(line.size()) * glyphs_[0].adv * k;
        double pen = left0 + (ox + 0.5) * (w - lw);  // lines aligned like the block
        double base = top - (double(li) * px_ + ascent_ + 0.1 * px_) * k;
        for (unsigned char ch : line) {
            if (ch < 32 || ch >= 128) ch = '?';
            const Glyph& g = glyphs_[ch - 32];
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
