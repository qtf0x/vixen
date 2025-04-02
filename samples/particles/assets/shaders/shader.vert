#version 460

//layout(binding = 0) uniform UniformBufferObject {
//    mat4 model, view, proj;
//} ubo;

layout(location = 0) in vec2 inPosition;
layout(location = 1) in vec4 inColor;
//layout(location = 2) in vec2 inTexCoord;

layout(location = 0) out vec3 fragColor;
//layout(location = 1) out vec2 fragTexCoord;

void main() {
    gl_PointSize = 8.0;
    gl_Position = vec4(inPosition.xy, 1.0, 1.0);
    //gl_Position = ubo.proj * ubo.view * ubo.model * vec4(inPosition, 1.0);
    fragColor = inColor.rgb;
    //fragTexCoord = inTexCoord;
}
