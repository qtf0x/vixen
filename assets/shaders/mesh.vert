#version 460

#extension GL_GOOGLE_include_directive : require

#include "scene_descriptors.glsl"
#include "material_descriptors.glsl"
#include "push_constants.glsl"

layout (location = 0) out vec3 outWorldPos;
layout (location = 1) out vec3 outNormal;
layout (location = 2) out vec3 outColor;
layout (location = 3) out vec2 outUV;

void main() {
    // load vertex data from device address
    Vertex vtx = registers.vertex_buffer.vertices[gl_VertexIndex];

    // transform normal to world space, multiply color by material constant factors
    outNormal = (registers.model * vec4(vtx.normal, 0.f)).xyz;
    outColor = vtx.color.xyz * materialData.colorFactors.xyz;
    outUV = vec2(vtx.uv_x, vtx.uv_y);

    // transform position to world space
    outWorldPos = (registers.model * vec4(vtx.position, 1.f)).xyz;

    // transform to NDC
    gl_Position = sceneData.viewProj * registers.model * vec4(vtx.position, 1.f);
}
