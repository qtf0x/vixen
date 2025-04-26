#version 460

#extension GL_GOOGLE_include_directive : require

#include "scene_descriptors.glsl"
#include "material_descriptors.glsl"
#include "push_constants.glsl"

layout (location = 0) smooth out vec3 outWorldPos;
layout (location = 1) smooth out vec3 outNormal;
layout (location = 2) smooth out vec3 outColor;
layout (location = 3) smooth out vec2 outUV;
layout (location = 4) smooth out vec3 outTangent;
layout (location = 5) flat out float outTangentHandedness;

void main() {
    // load vertex data from device address
    Vertex vtx = registers.vertex_buffer.vertices[gl_VertexIndex];

    // transform to world space
    outWorldPos = (registers.model * vec4(vtx.position, 1.f)).xyz;
    const mat4 normalMtx = transpose(inverse(registers.model));
    outNormal = normalize(vec3(normalMtx * vec4(vtx.normal, 0.f)));
    outTangent = normalize(vec3(registers.model * vec4(vtx.tangent.xyz, 0.0)));
    outTangentHandedness = vtx.tangent.w;

    // scale color by material constant factors
    outColor = vtx.color.xyz * materialData.colorFactors.xyz;

    outUV = vec2(vtx.uv_x, vtx.uv_y);

    // transform to NDC
    gl_Position = sceneData.viewProj * registers.model * vec4(vtx.position, 1.f);
}
