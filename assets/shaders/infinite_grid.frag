#version 460

layout (location = 0) in vec3 inNearPoint;
layout (location = 1) in vec3 inFarPoint;

layout (location = 0) out vec4 outColor;

layout (std430, push_constant) uniform Registers {
    mat4 view;
    mat4 proj;
    float nearPlane;
    float farPlane;
} registers;

vec4 grid(vec3 fragPos, float scale) {
    vec2 coord = fragPos.xz * scale; // use scale to control distance between lines
    vec2 derivative = fwidth(coord);
    vec2 grid = abs(fract(coord - 0.5) - 0.5) / derivative;
    float line = min(grid.x, grid.y);

    float minZ = min(derivative.y, 1.0);
    float minX = min(derivative.x, 1.0);

    vec4 color = vec4(0.2, 0.2, 0.2, 1.0 - min(line, 1.0));

    // z-axis
    if (fragPos.x > -5.0 * minX && fragPos.x < 5.0 * minX) {
        color.z = 1.0;
    }
    // x-axis
    if (fragPos.z > -5.0 * minZ && fragPos.z < 5.0 * minZ) {
        color.x = 1.0;
    }

    return color;
}

float compute_frag_depth(vec3 fragPos) {
    vec4 clipSpacePos = registers.proj * registers.view * vec4(fragPos, 1.0);
    return clipSpacePos.z / clipSpacePos.w;
}

float compute_linear_depth(vec3 fragPos) {
    vec4 clipSpacePos = registers.proj * registers.view * vec4(fragPos, 1.0);

    float ndcDepth = clipSpacePos.z / clipSpacePos.w;

    // get linear value between near and far clip planes
    float near = registers.nearPlane;
    float far = registers.farPlane;
//    float linearDepth = (2.0 * near * far) / (far + near - clipSpaceDepth * (far - near));

    float linearDepth = ndcDepth * (near - far);

    return linearDepth; // normalize
}

void main() {
    // parametric line equation, isolate t
    float t = -inNearPoint.y / (inFarPoint.y - inNearPoint.y);
    vec3 fragPos = inNearPoint + t * (inFarPoint - inNearPoint);

    // compute linear depth for fading effect
    float linearDepth = compute_linear_depth(fragPos);
    float fading = max(0, (linearDepth - 0.25));

    gl_FragDepth = compute_frag_depth(fragPos);
//    outColor = (grid(fragPos, 0.2) + grid(fragPos, 0.05)) * float(t > 0); // opacity = 0 when t <= 0
    outColor = grid(fragPos, 0.2) * float(t > 0); // opacity = 0 when t <= 0
    outColor.a *= fading;
}
