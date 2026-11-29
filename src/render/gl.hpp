// Thin OpenGL 3.3/4.1 core-profile layer: shader programs, meshes and the post-processing target.
#pragma once

#ifdef __APPLE__
#include <OpenGL/gl3.h>
#elif defined(_WIN32)
// opengl32.dll only exports GL 1.1; everything newer is loaded at runtime by load_gl().
#include <SDL_opengl.h>
#include <SDL_opengl_glext.h>
#define LS_GL_FUNCTIONS(X) \
    X(ACTIVETEXTURE, ActiveTexture) X(ATTACHSHADER, AttachShader) X(BINDATTRIBLOCATION, BindAttribLocation) \
    X(BINDBUFFER, BindBuffer) X(BINDFRAMEBUFFER, BindFramebuffer) X(BINDRENDERBUFFER, BindRenderbuffer) \
    X(BINDVERTEXARRAY, BindVertexArray) X(BUFFERDATA, BufferData) X(COMPILESHADER, CompileShader) \
    X(CREATEPROGRAM, CreateProgram) X(CREATESHADER, CreateShader) X(DELETEBUFFERS, DeleteBuffers) \
    X(DELETESHADER, DeleteShader) X(DELETEVERTEXARRAYS, DeleteVertexArrays) \
    X(ENABLEVERTEXATTRIBARRAY, EnableVertexAttribArray) X(FRAMEBUFFERRENDERBUFFER, FramebufferRenderbuffer) \
    X(FRAMEBUFFERTEXTURE2D, FramebufferTexture2D) X(GENBUFFERS, GenBuffers) X(GENFRAMEBUFFERS, GenFramebuffers) \
    X(GENRENDERBUFFERS, GenRenderbuffers) X(GENVERTEXARRAYS, GenVertexArrays) \
    X(GETPROGRAMINFOLOG, GetProgramInfoLog) X(GETPROGRAMIV, GetProgramiv) X(GETSHADERINFOLOG, GetShaderInfoLog) \
    X(GETSHADERIV, GetShaderiv) X(GETUNIFORMLOCATION, GetUniformLocation) X(LINKPROGRAM, LinkProgram) \
    X(RENDERBUFFERSTORAGE, RenderbufferStorage) X(SHADERSOURCE, ShaderSource) X(UNIFORM1F, Uniform1f) \
    X(UNIFORM1I, Uniform1i) X(UNIFORM2F, Uniform2f) X(UNIFORM3F, Uniform3f) X(UNIFORM4F, Uniform4f) \
    X(UNIFORMMATRIX4FV, UniformMatrix4fv) X(USEPROGRAM, UseProgram) X(VERTEXATTRIBPOINTER, VertexAttribPointer)
#define LS_GL_DECLARE(UP, name) extern PFNGL##UP##PROC ls_gl##name;
LS_GL_FUNCTIONS(LS_GL_DECLARE)
#undef LS_GL_DECLARE
#define glActiveTexture ls_glActiveTexture
#define glAttachShader ls_glAttachShader
#define glBindAttribLocation ls_glBindAttribLocation
#define glBindBuffer ls_glBindBuffer
#define glBindFramebuffer ls_glBindFramebuffer
#define glBindRenderbuffer ls_glBindRenderbuffer
#define glBindVertexArray ls_glBindVertexArray
#define glBufferData ls_glBufferData
#define glCompileShader ls_glCompileShader
#define glCreateProgram ls_glCreateProgram
#define glCreateShader ls_glCreateShader
#define glDeleteBuffers ls_glDeleteBuffers
#define glDeleteShader ls_glDeleteShader
#define glDeleteVertexArrays ls_glDeleteVertexArrays
#define glEnableVertexAttribArray ls_glEnableVertexAttribArray
#define glFramebufferRenderbuffer ls_glFramebufferRenderbuffer
#define glFramebufferTexture2D ls_glFramebufferTexture2D
#define glGenBuffers ls_glGenBuffers
#define glGenFramebuffers ls_glGenFramebuffers
#define glGenRenderbuffers ls_glGenRenderbuffers
#define glGenVertexArrays ls_glGenVertexArrays
#define glGetProgramInfoLog ls_glGetProgramInfoLog
#define glGetProgramiv ls_glGetProgramiv
#define glGetShaderInfoLog ls_glGetShaderInfoLog
#define glGetShaderiv ls_glGetShaderiv
#define glGetUniformLocation ls_glGetUniformLocation
#define glLinkProgram ls_glLinkProgram
#define glRenderbufferStorage ls_glRenderbufferStorage
#define glShaderSource ls_glShaderSource
#define glUniform1f ls_glUniform1f
#define glUniform1i ls_glUniform1i
#define glUniform2f ls_glUniform2f
#define glUniform3f ls_glUniform3f
#define glUniform4f ls_glUniform4f
#define glUniformMatrix4fv ls_glUniformMatrix4fv
#define glUseProgram ls_glUseProgram
#define glVertexAttribPointer ls_glVertexAttribPointer
#ifdef near
#undef near
#endif
#ifdef far
#undef far
#endif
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

// Loads the GL entry points that need it (Windows); call after the context is current. False if any is missing.
bool load_gl();

using Mat4 = std::array<float, 16>;  // column major
Mat4 identity();
Mat4 mul(const Mat4& a, const Mat4& b);
// shift_x moves the picture sideways by that much of the screen width (lens shift; 0.5 = half a screen).
Mat4 perspective(double hfov_deg, double aspect, double near, double far, double shift_x = 0.0);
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
