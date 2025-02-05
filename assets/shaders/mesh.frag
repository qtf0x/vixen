#version 460

#extension GL_GOOGLE_include_directive : require

#include "descriptors.glsl"

layout (location = 0) in vec3 inNormal;
layout (location = 1) in vec3 inColor;
layout (location = 2) in vec2 inUV;

layout (location = 0) out vec4 outColor;

void main() {
    // hard-code dogshit sun + ambient light for now
    float lightValue = max(dot(inNormal, sceneData.sunlightDir.xyz), 0.1f);

    vec3 color = inColor * texture(sampler2D(colorTexture, colorSampler), inUV).xyz;
    vec3 ambient = color * sceneData.ambientColor.xyz;

    outColor = vec4(color * lightValue * sceneData.sunlightDir.w + ambient, 1.f);
}
