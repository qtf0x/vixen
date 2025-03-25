#version 460

#extension GL_GOOGLE_include_directive : require

#include "scene_descriptors.glsl"
#include "material_descriptors.glsl"
#include "push_constants.glsl"
#include "pbr.glsl"

layout (location = 0) in vec3 inWorldPos;
layout (location = 1) in vec3 inNormal;
layout (location = 2) in vec3 inColor;
layout (location = 3) in vec2 inUV;

layout (location = 0) out vec4 outColor;

// default material properties are all 1s
vec3 albedo = inColor;
float roughness = 1.0;
float metallic = 1.0;
float occulsion = 1.0;
vec3 emissive = vec3(0.0); // except emissive, obv

void main() {
    // check for global material settings
    if (registers.albedo) {
        albedo *= texture(sampler2D(colorTexture, colorSampler), inUV).rgb;
        albedo *= materialData.colorFactors.xyz;
    }
    if (registers.roughness) {
        roughness = texture(sampler2D(metalRoughTexture, metalRoughSampler), inUV).g;
        roughness *= materialData.metalRoughFactors.g;
    }
    if (registers.metallic) {
        metallic = texture(sampler2D(metalRoughTexture, metalRoughSampler), inUV).b;
        metallic *= materialData.metalRoughFactors.b;
    }
    if (registers.occlusion) {
        occulsion = texture(sampler2D(occlusionTexture, occlusionSampler), inUV).r;
    }
    if (registers.emissive) {
        emissive = pow(texture(sampler2D(emissiveTexture, emissiveSampler), inUV).rgb, vec3(2.2));
    }

    vec3 n = normalize(inNormal);
//    vec3 n = texture(sampler2D(normalTexture, normalSampler), inUV).xyz;
//    n = normalize(n * 2.0 - 1.0); // back to [-1, 1]
    vec3 w_o = normalize(sceneData.camPos.xyz - inWorldPos);

    // solve rendering equation integral for direct lighting
    vec3 L_o = vec3(0.0);
    for (int i = 0; i < 4; ++i) {
        vec3 w_i = normalize(sceneData.lightPositions[i].xyz - inWorldPos);
        vec3 h = normalize(w_o + w_i);

        // calculate attenuated incoming radiance
        float distance = length(sceneData.lightPositions[i].xyz - inWorldPos);
        float attenuation = 1.0;
        if (registers.attenuation) {
            attenuation = 1.0 / (1.0 + distance * distance); // inverse-square law
        } else {
            //attenuation = 1.0 / distance; // linear attenuation (shit)
        }
        vec3 L_i = sceneData.lightColors[i].rgb * attenuation;

        // Fresnel
        vec3 F_0 = vec3(0.04);
        F_0 = mix(F_0, albedo, metallic);
        vec3 F = FresnelSchlick(h, w_o, F_0);

        // find refraction (diffuse) contribution
        vec3 k_s = F;
        vec3 k_d = (vec3(1.0) - k_s) * (1.0 - metallic);

        // Normal Distribution and Geometry Functions
        float D = TrowbridgeReitzGGX(n, h, roughness);
        float G = SmithGeometry(n, w_o, w_i, roughness);

        // Cook-Torrance BRDF
        vec3 specular = CookTorranceBRDF(D, F, G, w_o, w_i, n);

        // add up outgoing radiance
        L_o += (k_d * albedo / PI + specular) * L_i * max(dot(n, w_i), 0.0);
    }

    // arbitrary ambient term
    vec3 ambient = vec3(0.03) * albedo * occulsion;

    vec3 color = emissive + ambient + L_o;

    // tone mapping and gamma correction
    color /= color + vec3(1.0);
//        color = pow(color, vec3(1.0/2.2));

    outColor = vec4(color, 1.0);
}
