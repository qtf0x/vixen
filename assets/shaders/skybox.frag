#version 460

layout (set = 1, binding = 0) uniform textureCube sbTex;
layout (set = 1, binding = 1) uniform sampler sbSmp;

layout (location = 0) in vec3 texCoord;

layout (location = 0) out vec4 fragColor;

void main() {
    vec3 envColor = texture(samplerCube(sbTex, sbSmp), texCoord).rgb;

    envColor /= (envColor + vec3(1.0));      // tone-map to SDR
//    envColor = pow(envColor, vec3(1.0/2.2)); // apply gamma correction

    fragColor = vec4(envColor, 1.0);
}
