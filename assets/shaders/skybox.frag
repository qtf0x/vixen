#version 460

#extension GL_GOOGLE_include_directive : require

#include "color_conversions.glsl"
#include "push_constants.glsl"

layout (set = 1, binding = 0) uniform textureCube sbTex;
layout (set = 1, binding = 1) uniform sampler sbSmp;

layout (location = 0) in vec3 texCoord;

layout (location = 0) out vec4 fragColor;

void main() {
    vec3 envColor = texture(samplerCube(sbTex, sbSmp), texCoord).rgb;

    // tone mapping and gamma correction
    switch(registers.tmo) {
        case 0:
            envColor = toneMapUncharted2(envColor);
            break;
        case 1:
            envColor = toneMapReinhard(envColor);
            break;
        case 2:
            envColor = toneMapAcesFitted(envColor);
            break;
    }
    envColor = gammaCorrectLinearToSrgb(envColor);

    fragColor = vec4(envColor, 1.0);
}
