#include "vertex_buffer.glsl"

// ...so host only needs to push address of buffer!
layout (std430, push_constant) uniform Registers {
    mat4 model;
    VertexBuffer vertex_buffer;
    bool albedo;
    bool roughness;
    bool metallic;
    bool occlusion;
    bool emissive;
    bool normal;
    bool attenuation;
    int tmo;
} registers;
