/* Set 0 - Global Scene Data ------------------------------------------------ */

layout (std140, set = 0, binding = 0) uniform SceneData {
    mat4 view;
    mat4 proj;
    mat4 viewProj;

    vec4 camPos;

    vec4 lightPositions[4];
    vec4 lightColors[4];

//    vec4 ambientColor;
//    vec4 sunlightDir; // w for sun power
//    vec4 sunlightPower;
} sceneData;

/* Set 1 - Per-Material Data ------------------------------------------------ */

layout (set = 1, binding = 0) uniform GLTFMaterialData {
    vec4 colorFactors;
    vec4 metalRoughFactors;
} materialData;

layout (set = 1, binding = 1) uniform texture2D colorTexture;
layout (set = 1, binding = 2) uniform sampler colorSampler;

layout (set = 1, binding = 3) uniform texture2D metalRoughTexture;
layout (set = 1, binding = 4) uniform sampler metalRoughSampler;

layout (set = 1, binding = 5) uniform texture2D occlusionTexture;
layout (set = 1, binding = 6) uniform sampler occlusionSampler;

layout (set = 1, binding = 7) uniform texture2D normalTexture;
layout (set = 1, binding = 8) uniform sampler normalSampler;

layout (set = 1, binding = 9) uniform texture2D emissiveTexture;
layout (set = 1, binding = 10) uniform sampler emissiveSampler;
