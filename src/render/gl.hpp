// Thin OpenGL 3.3/4.1 core-profile layer: shader programs, meshes and the post-processing target.
#pragma once

#ifdef __APPLE__
#include <OpenGL/gl3.h>
#else
#define GL_GLEXT_PROTOTYPES
#include <SDL_opengl.h>
#include <SDL_opengl_glext.h>
#endif

#include <array>
#include <string>
#include <unordered_map>

#include "render/mesh.hpp"

namespace ls::render {

using Mat4 = std::array<float, 16>;  // column major
Mat4 identity();
Mat4 mul(const Mat4& a, const Mat4& b);
Mat4 perspective(double hfov_deg, double aspect, double near, double far);
// Model matrix: translate(pos) * yaw (heading about +y) * pitch (about local x) * roll (local z) * scale.
Mat4 model_matrix(Vec3 pos, double yaw, double pitch = 0.0, double roll = 0.0, Vec3 scale = {1, 1, 1});
// View for a camera at `eye` facing heading `yaw`, pitched down by `pitch` (radians).
Mat4 view_matrix(Vec3 eye, double yaw, double pitch);

std::string read_asset(const std::string& relative);  // from LIGHTSPEED_ASSETS or next to the executable

class Program {
public:
    Program() = default;
    Program(const std::string& vert_src, const std::string& frag_src);
    void use() const { glUseProgram(id); }
    GLint loc(const char* name);
    void set(const char* name, float v) { glUniform1f(loc(name), v); }
    void set(const char* name, Vec3 v) { glUniform3f(loc(name), float(v.x), float(v.y), float(v.z)); }
    void set(const char* name, float a, float b) { glUniform2f(loc(name), a, b); }
    void set(const char* name, float a, float b, float c, float d) { glUniform4f(loc(name), a, b, c, d); }
    void set(const char* name, const Mat4& m) { glUniformMatrix4fv(loc(name), 1, GL_FALSE, m.data()); }
    void set_int(const char* name, int v) { glUniform1i(loc(name), v); }
    GLuint id = 0;

private:
    std::unordered_map<std::string, GLint> locs_;
};

// A mesh on the GPU: positions (0), normals (1), colours (2).
class GpuMesh {
public:
    GpuMesh() = default;
    explicit GpuMesh(const MeshBuilder& mb, GLenum mode = GL_TRIANGLES);
    GpuMesh(const GpuMesh&) = delete;
    GpuMesh& operator=(const GpuMesh&) = delete;
    GpuMesh(GpuMesh&& o) noexcept { *this = std::move(o); }
    GpuMesh& operator=(GpuMesh&& o) noexcept;
    ~GpuMesh();
    void draw() const;
    bool empty() const { return count_ == 0; }

private:
    GLuint vao_ = 0, vbo_[3] = {0, 0, 0}, ebo_ = 0;
    GLsizei count_ = 0;
    GLenum mode_ = GL_TRIANGLES;
};

// Off-screen colour + depth target that the scene is drawn into before post-processing.
class RenderTarget {
public:
    void resize(int w, int h);
    void bind() const;
    GLuint texture() const { return tex_; }
    int w = 0, h = 0;

private:
    GLuint fbo_ = 0, tex_ = 0, depth_ = 0;
};

}  // namespace ls::render
