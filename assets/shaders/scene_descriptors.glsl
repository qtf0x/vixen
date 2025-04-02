/* Set 0 - Global Scene Data ------------------------------------------------ */

layout (std140, set = 0, binding = 0) uniform SceneData {
    mat4 view;
    mat4 proj;
    mat4 viewProj;

    vec4 camPos;

    vec4 lightPositions[4];
    vec4 lightColors[4];
} sceneData;

// IBL LUTs

layout (set = 0, binding = 1) uniform textureCube irradianceMap;
layout (set = 0, binding = 2) uniform sampler irradianceSampler;

layout (set = 0, binding = 3) uniform textureCube specularMap;
layout (set = 0, binding = 4) uniform sampler specularSampler;

layout (set = 0, binding = 5) uniform texture2D brdfMap;
layout (set = 0, binding = 6) uniform sampler brdfSampler;
