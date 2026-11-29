#include "render/gl.hpp"

#include <SDL.h>

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>

#ifdef _WIN32
#define LS_GL_DEFINE(UP, name) PFNGL##UP##PROC ls_gl##name = nullptr;
LS_GL_FUNCTIONS(LS_GL_DEFINE)
#undef LS_GL_DEFINE
#endif

namespace ls::render {

bool load_gl() {
#ifdef _WIN32
    bool ok = true;
#define LS_GL_LOAD(UP, name) ok = (ls_gl##name = reinterpret_cast<PFNGL##UP##PROC>(SDL_GL_GetProcAddress("gl" #name))) != nullptr && ok;
    LS_GL_FUNCTIONS(LS_GL_LOAD)
#undef LS_GL_LOAD
    return ok;
#else
    return true;
#endif
}

Mat4 identity() { return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}; }

Mat4 mul(const Mat4& a, const Mat4& b) {
    Mat4 r{};
    for (int c = 0; c < 4; ++c)
        for (int rr = 0; rr < 4; ++rr) {
            float s = 0;
            for (int k = 0; k < 4; ++k) s += a[k * 4 + rr] * b[c * 4 + k];
            r[c * 4 + rr] = s;
        }
    return r;
}

Mat4 perspective(double hfov_deg, double aspect, double n, double f, double shift_x) {
    double t = std::tan(hfov_deg * M_PI / 360.0);
    Mat4 m{};
    m[0] = float(1.0 / t);
    m[5] = float(aspect / t);
    m[10] = float(-(f + n) / (f - n));
    m[8] = float(-2.0 * shift_x);  // x_ndc += 2 shift_x (clip x gains 2 shift_x * w, w = -z)
    m[11] = -1.0f;
    m[14] = float(-2.0 * f * n / (f - n));
    return m;
}

// Columns: images of the local x, y, z axes, then the translation.
static Mat4 from_axes(Vec3 x, Vec3 y, Vec3 z, Vec3 t) {
    return {float(x.x), float(x.y), float(x.z), 0, float(y.x), float(y.y), float(y.z), 0,
            float(z.x), float(z.y), float(z.z), 0, float(t.x), float(t.y), float(t.z), 1};
}

Mat4 model_matrix(Vec3 pos, double yaw, double pitch, double roll, Vec3 s) {
    double ch = std::cos(yaw), sh = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
    double cr = std::cos(roll), sr = std::sin(roll);
    // yaw: x -> (cos h, 0, -sin h), z -> (sin h, 0, cos h) (heading 0 faces +z, as in the simulation)
    Vec3 X{ch, 0, -sh}, Y{0, 1, 0}, Z{sh, 0, ch};
    // pitch (nose up) about the local x axis
    Vec3 Y1 = vadd(vscale(Y, cp), vscale(Z, -sp)), Z1 = vadd(vscale(Z, cp), vscale(Y, sp));
    // roll about the local z axis
    Vec3 X2 = vadd(vscale(X, cr), vscale(Y1, sr)), Y2 = vadd(vscale(Y1, cr), vscale(X, -sr));
    return from_axes(vscale(X2, s.x), vscale(Y2, s.y), vscale(Z1, s.z), pos);
}

Mat4 view_matrix(Vec3 eye, double yaw, double pitch) {
    double ch = std::cos(yaw), sh = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
    Vec3 f{sh * cp, -sp, ch * cp}, r{ch, 0, -sh}, u{sh * sp, cp, ch * sp};
    Vec3 b = vscale(f, -1.0);  // camera looks along -z
    Mat4 m{float(r.x), float(u.x), float(b.x), 0, float(r.y), float(u.y), float(b.y), 0,
           float(r.z), float(u.z), float(b.z), 0, 0, 0, 0, 1};
    m[12] = float(-vdot(r, eye));
    m[13] = float(-vdot(u, eye));
    m[14] = float(-vdot(b, eye));
    return m;
}

std::string read_asset(const std::string& rel) {
    std::vector<std::string> roots;
    if (const char* env = std::getenv("LIGHTSPEED_ASSETS")) roots.push_back(env);
    if (char* base = SDL_GetBasePath()) {
        roots.push_back(std::string(base) + "assets");
        roots.push_back(std::string(base) + "../assets");
        roots.push_back(std::string(base) + "../Resources/assets");
        SDL_free(base);
    }
    roots.push_back("assets");
    for (auto& r : roots) {
        std::ifstream in(r + "/" + rel, std::ios::binary);
        if (in) {
            std::stringstream ss;
            ss << in.rdbuf();
            return ss.str();
        }
    }
    throw std::runtime_error("asset not found: " + rel + " (set LIGHTSPEED_ASSETS)");
}

static GLuint compile(GLenum type, const std::string& src) {
    GLuint s = glCreateShader(type);
    const char* p = src.c_str();
    glShaderSource(s, 1, &p, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096];
        glGetShaderInfoLog(s, sizeof log, nullptr, log);
        throw std::runtime_error(std::string("shader compile error: ") + log);
    }
    return s;
}

Program::Program(const std::string& vs, const std::string& fs) {
    GLuint v = compile(GL_VERTEX_SHADER, vs), f = compile(GL_FRAGMENT_SHADER, fs);
    id = glCreateProgram();
    glAttachShader(id, v);
    glAttachShader(id, f);
    glBindAttribLocation(id, 0, "a_pos");
    glBindAttribLocation(id, 1, "a_normal");
    glBindAttribLocation(id, 2, "a_colour");
    glBindAttribLocation(id, 1, "a_uv");
    glLinkProgram(id);
    GLint ok = 0;
    glGetProgramiv(id, GL_LINK_STATUS, &ok);
    glDeleteShader(v);
    glDeleteShader(f);
    if (!ok) {
        char log[4096];
        glGetProgramInfoLog(id, sizeof log, nullptr, log);
        throw std::runtime_error(std::string("shader link error: ") + log);
    }
}

GLint Program::loc(const char* name) {
    auto it = locs_.find(name);
    if (it != locs_.end()) return it->second;
    return locs_[name] = glGetUniformLocation(id, name);
}

GpuMesh::GpuMesh(const MeshBuilder& mb, GLenum mode) : count_(GLsizei(mb.t.size())), mode_(mode) {
    if (mb.v.empty()) {
        count_ = 0;
        return;
    }
    glGenVertexArrays(1, &vao_);
    glBindVertexArray(vao_);
    glGenBuffers(3, vbo_);
    const std::vector<float>* data[3] = {&mb.v, &mb.n, &mb.c};
    const int sizes[3] = {3, 3, 4};
    for (int i = 0; i < 3; ++i) {
        glBindBuffer(GL_ARRAY_BUFFER, vbo_[i]);
        glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(data[i]->size() * sizeof(float)), data[i]->data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, sizes[i], GL_FLOAT, GL_FALSE, 0, nullptr);
    }
    glGenBuffers(1, &ebo_);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(mb.t.size() * sizeof(uint32_t)), mb.t.data(), GL_STATIC_DRAW);
    glBindVertexArray(0);
}

GpuMesh& GpuMesh::operator=(GpuMesh&& o) noexcept {
    std::swap(vao_, o.vao_);
    std::swap(vbo_, o.vbo_);
    std::swap(ebo_, o.ebo_);
    std::swap(count_, o.count_);
    std::swap(mode_, o.mode_);
    return *this;
}

GpuMesh::~GpuMesh() {
    if (vao_) {
        glDeleteBuffers(3, vbo_);
        glDeleteBuffers(1, &ebo_);
        glDeleteVertexArrays(1, &vao_);
    }
}

void GpuMesh::draw() const {
    if (!count_) return;
    glBindVertexArray(vao_);
    glDrawElements(mode_, count_, GL_UNSIGNED_INT, nullptr);
}

void RenderTarget::resize(int nw, int nh) {
    if (nw == w && nh == h && fbo_) return;
    w = nw;
    h = nh;
    if (!fbo_) {
        glGenFramebuffers(1, &fbo_);
        glGenTextures(1, &tex_);
        glGenRenderbuffers(1, &depth_);
    }
    glBindTexture(GL_TEXTURE_2D, tex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindRenderbuffer(GL_RENDERBUFFER, depth_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex_, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth_);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void RenderTarget::bind() const {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glViewport(0, 0, w, h);
}

}  // namespace ls::render
