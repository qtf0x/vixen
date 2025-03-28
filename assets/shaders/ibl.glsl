vec3 cubemapView(const in ivec2 texCoord, const in int layer,
                 const in ivec2 faceSize) {
    vec3 viewDir = vec3(texCoord - (faceSize / 2.0), 0.0);
    const float radius = faceSize.x / 2.0;

    // find view direction based on image layer
    switch (layer) {
        case 0: // negative X
        viewDir.z = -viewDir.x;
        viewDir.x = radius;
        viewDir.y *= -1.0;
        break;
        case 1: // positive X
        viewDir.z = viewDir.x;
        viewDir.x = -radius;
        viewDir.y *= -1.0;
        break;
        case 2: // negative Y
        viewDir.z = viewDir.y;
        viewDir.y = radius;
        break;
        case 3: // positive Y
        viewDir.z = -viewDir.y;
        viewDir.y = -radius;
        break;
        case 4: // negative Z
        viewDir.y *= -1.0;
        viewDir.z = radius;
        break;
        case 5: // positive Z
        viewDir.xy *= -1.0;
        viewDir.z = -radius;
        break;
    }

    return normalize(viewDir);
}

/**
 * Van Der Corpus sequence - mirrors a decimal binary representation around its
 * decimal point.
 */
float RadicalInverse_VdC(in uint bits) {
    bits = (bits << 16u) | (bits >> 16u);
    bits = ((bits & 0x55555555u) << 1u) | ((bits & 0xAAAAAAAAu) >> 1u);
    bits = ((bits & 0x33333333u) << 2u) | ((bits & 0xCCCCCCCCu) >> 2u);
    bits = ((bits & 0x0F0F0F0Fu) << 4u) | ((bits & 0xF0F0F0F0u) >> 4u);
    bits = ((bits & 0x00FF00FFu) << 8u) | ((bits & 0xFF00FF00u) >> 8u);

    return float(bits) * 2.3283064365386963e-10; // / 0x10000000
}

/**
 * Quasi-random low-discrepency sequence over a hemisphere.
 */
vec2 Hammersley(const in uint iteration, const in uint totalSamples) {
    return vec2(float(iteration) / float(totalSamples),
                RadicalInverse_VdC(iteration));
}

vec3 ImportanceSampleGGX(const in vec2 randAngles,
                         const in vec3 normal,
                         const in float roughness) {
    const float PI = 3.141592653589793238462643383279502884;

    const float alpha2 = roughness * roughness;

    const float phi = 2.0 * PI * randAngles.x;
    const float cosTheta = sqrt((1.0 - randAngles.y) /
                                (1.0 + (alpha2 * alpha2 - 1.0) * randAngles.y));
    const float sinTheta = sqrt(1.0 - cosTheta * cosTheta);

    // from spherical to cartesian coordinates (in tangent space)
    const vec3 halfway = vec3(cos(phi) * sinTheta,
                              sin(phi) * sinTheta,
                              cosTheta);

    // tangent space to world space
    const vec3 up = abs(normal.z) < 0.999 ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);
    const vec3 tangent = normalize(cross(up, normal));
    const vec3 bitangent = cross(normal, tangent);

    const vec3 sampleDir = tangent * halfway.x +
                           bitangent * halfway.y +
                           normal * halfway.z;
    return normalize(sampleDir);
}
