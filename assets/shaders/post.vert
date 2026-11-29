#version 330 core

in vec4 a_pos;
in vec2 a_uv;
out vec2 uv;
void main() {
    gl_Position = vec4(a_pos.xy, 0.0, 1.0);
    uv = a_uv;
}
