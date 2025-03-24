#extension GL_EXT_buffer_reference : require

struct Vertex {
    vec3 position;
    float uv_x;
    vec3 normal;
    float uv_y;
    vec4 color;
};

// "pointer" type to struct containing our vertex buffer for pulling...
layout (std430, buffer_reference, buffer_reference_align = 8) readonly buffer VertexBuffer {
    Vertex vertices[];
};

// ...so host only needs to push address of buffer!
layout (std430, push_constant) uniform Registers {
    mat4 model;
    VertexBuffer vertex_buffer;
    bool albedo;
    bool roughness;
    bool metallic;
    bool occlusion;
    bool emissive;
    bool attenuation;
} registers;
