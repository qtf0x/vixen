#version 460

#extension GL_GOOGLE_include_directive : require

#include "scene_descriptors.glsl"
#include "material_descriptors.glsl"
#include "push_constants.glsl"
#include "pbr.glsl"
#include "color_conversions.glsl"

const float PI = 3.141592653589793238462643383279502884;

layout (location = 0) smooth in vec3 inWorldPos;
layout (location = 1) smooth in vec3 inNormal;
layout (location = 2) smooth in vec3 inColor;
layout (location = 3) smooth in vec2 inUV;
layout (location = 4) smooth in vec3 inTangent;
layout (location = 5) flat in float inTangentHandedness;

layout (location = 0) out vec4 outColor;

// default material properties are all 1s
vec3 albedo = inColor;
float roughness = 1.0;
float metallic = 1.0;
float occlusion = 1.0;
vec3 emissive = vec3(0.0); // except emissive, obv
vec3 n = normalize(inNormal);

vec3 normalTangentToWorld(const in vec3 fragmentNormal,
                          const in vec3 surfaceNormal,
                          const in vec3 fragmentTangent,
                          const in float handedness) {
    vec3 m = normalize(fragmentNormal);
    vec3 n = normalize(surfaceNormal);

    // re-orthogonalize T with respect to N before doing cross for bitangent
    vec3 t = normalize(fragmentTangent - n * dot(fragmentTangent, n));
    vec3 b = cross(n, t) * handedness;

    return mat3(t, b, n) * m;
}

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
        occlusion = texture(sampler2D(occlusionTexture, occlusionSampler), inUV).r;
    }
    if (registers.emissive) {
        emissive = pow(texture(sampler2D(emissiveTexture, emissiveSampler), inUV).rgb, vec3(2.2));
    }
    if (registers.normal) {
        vec3 fragmentNormal = texture(sampler2D(normalTexture, normalSampler), inUV).xyz;
        fragmentNormal = fragmentNormal * 2.0 - 1.0; // back to [-1, 1]

        n = normalTangentToWorld(fragmentNormal, inNormal, inTangent, inTangentHandedness); // tangent space -> world space
    }

    // view direction
    vec3 w_o = normalize(sceneData.camPos.xyz - inWorldPos);

    // Fresnel factor
    const vec3 F_0 = mix(vec3(0.04), albedo, metallic);

    /* -- Direct Lighting -- */

    vec3 L_o = vec3(0.0);
    // solve rendering equation integral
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
        vec3 F = FresnelSchlick(h, w_o, F_0);

        // find refraction (diffuse) contribution
        vec3 k_s = F;
        vec3 k_d = (vec3(1.0) - k_s) * (1.0 - metallic);

        // Normal Distribution and Geometry Functions
        float D = TrowbridgeReitzGGX(n, h, roughness);
        // remap roughness for direct lighting
        float r = roughness + 1.0;
        float k = (r * r) / 8.0;
        float G = SmithGeometry(n, w_o, w_i, k);

        // Cook-Torrance BRDF
        vec3 specular = CookTorranceBRDF(D, F, G, w_o, w_i, n);

        // add up outgoing radiance
        L_o += (k_d * albedo / PI + specular) * L_i * max(dot(n, w_i), 0.0);
    }
    const vec3 directLight = L_o;

    /* -- Indirect Lighting -- */

    vec3 indirectLight = vec3(0.0);
    {
        const vec3 F = FresnelSchlickRoughness(n, w_o, F_0, roughness);

        // no single halfway, just use normal
        const vec3 k_s = F;
        const vec3 k_d = 1.0 - k_s;

        // look up pre-computed (convolved) diffuse irradiance
        const vec3 irradiance = texture(samplerCube(irradianceMap, irradianceSampler), n).rgb;
        const vec3 diffuse  = irradiance * albedo;

        // look up pre-filtered specular by roughness
        const vec3 R = reflect(-w_o, n);
        const float MAX_SPECULAR_LOD = 4.0;
        const vec3 prefilteredSpecular = textureLod(samplerCube(specularMap, specularSampler), R,
                                                    roughness * MAX_SPECULAR_LOD).rgb;

        // look up BRDF response based on roughness and angle between normal and view vector
        const vec2 envBRDF = texture(sampler2D(brdfMap, brdfSampler),
                                     vec2(max(dot(n, w_o), 0.0), roughness)).rg;
        const vec3 specular = prefilteredSpecular * (F * envBRDF.r + envBRDF.g);

        indirectLight = specular + ((k_d * diffuse) * occlusion);
    }

    vec3 color = emissive + indirectLight /*+ directLight*/;

    // tone mapping and gamma correction
    switch(registers.tmo) {
        case 0:
            color = toneMapUncharted2(color);
            break;
        case 1:
            color = toneMapReinhard(color);
            break;
        case 2:
            color = toneMapAcesFitted(color);
            break;
    }
    color = gammaCorrectLinearToSrgb(color);

    outColor = vec4(color, 1.0);
}
