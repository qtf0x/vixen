/* Set 0 - Global Scene Data ------------------------------------------------ */

layout (std140, set = 0, binding = 0) uniform SceneData {
    mat4 view;
    mat4 proj;
    mat4 viewProj;

    vec4 camPos;

    vec4 lightPositions[4];
    vec4 lightColors[4];
} sceneData;

layout (set = 0, binding = 1) uniform textureCube irradianceMap;
layout (set = 0, binding = 2) uniform sampler irradianceSampler;
