#version 460

#extension GL_GOOGLE_include_directive : require

#include "push_constants.glsl"
#include "scene_descriptors.glsl"

//layout (std430, push_constant) uniform PCS{
//    VertexBuffer vtxs;
//} pcs;

layout (location = 0) out vec3 texCoord;

void main() {
    vec4 wsPos = vec4(registers.vertex_buffer.vertices[gl_VertexIndex].position, 1.0);

    texCoord = wsPos.xyz; // frag shader will sample using raw worldspace pos

    // remove translation component from view matrix
    mat4 rotView = mat4(mat3(sceneData.view));
    vec4 clipPos = sceneData.proj * rotView * wsPos;

    gl_Position = vec4(clipPos.xy, 0.0, clipPos.w); // set depth to max
}
