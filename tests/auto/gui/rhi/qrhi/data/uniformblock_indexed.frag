#version 440

layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 fragColor;

// The dynamically indexed array keeps all of its elements active uniforms
// with OpenGL, where uniform blocks are emulated with individual uniforms.
// std140 leaves 12 bytes of padding between index and tint.
layout(std140, binding = 0) uniform buf
{
    vec4 colors[4];
    mat4 transform;
    int index;
    vec4 tint;
};

void main()
{
    fragColor = transform * colors[index] * tint;
}
