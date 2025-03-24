#version 460

// frag pos unprojected onto near and far clip planes
layout (location = 0) out vec3 outNearPoint;
layout (location = 1) out vec3 outFarPoint;

layout (std430, push_constant) uniform Registers {
    mat4 view;
    mat4 proj;
    float nearPlane;
    float farPlane;
} registers;

// these position are in clip space
    vec3 gridPlane[6] = vec3[](
    vec3(1, 1, 0), vec3(-1, -1, 0), vec3(-1, 1, 0),
    vec3(-1, -1, 0), vec3(1, 1, 0), vec3(1, -1, 0)
);

vec3 unproject_point(vec3 point, mat4 viewMtx, mat4 projMtx) {
    vec4 unprojectedPnt = inverse(viewMtx) * inverse(projMtx) * vec4(point, 1.0);
    // need to do viewport transform manually since they're passed in varyings
    return unprojectedPnt.xyz / unprojectedPnt.w;
}

void main() {
    vec3 point = gridPlane[gl_VertexIndex];

    // unproject onto near and far Z-planes
    outNearPoint = unproject_point(vec3(point.xy, 1.0), registers.view, registers.proj);
    outFarPoint = unproject_point(vec3(point.xy, 0.0), registers.view, registers.proj);

    // use the positions directly in clip space
    gl_Position = vec4(point, 1.f);
}
