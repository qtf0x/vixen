#version 460

#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_buffer_reference : require

#include "descriptors.glsl"

layout (location = 0) out vec3 outNormal;
layout (location = 1) out vec3 outColor;
layout (location = 2) out vec2 outUV;

struct Vertex {
    vec3 position;
    float uv_x;
    vec3 normal;
    float uv_y;
    vec4 color;
};

// "pointer" type to struct containing our vertex buffer for pulling...
layout (std430, buffer_reference, buffer_reference_align = 8) readonly buffer VertexBuffer {
    Vertex vertices[];
};

// ...so host only needs to push address of buffer!
layout (std430, push_constant) uniform Registers {
    mat4 model;
    VertexBuffer vertex_buffer;
} registers;

void main() {
    // load vertex data from device address
    Vertex vtx = registers.vertex_buffer.vertices[gl_VertexIndex];

    // transform normal to world space, multiply color by material constant factors
    outNormal = (registers.model * vec4(vtx.normal, 0.f)).xyz;
    outColor = vtx.color.xyz * materialData.colorFactors.xyz;
    outUV = vec2(vtx.uv_x, vtx.uv_y);

    // transform to NDC
    gl_Position = sceneData.viewProj * registers.model * vec4(vtx.position, 1.f);
}
