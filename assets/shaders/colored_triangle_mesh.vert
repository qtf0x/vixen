#version 460
// need this extension to do buffer_reference
#extension GL_EXT_buffer_reference : require

layout (location = 0) out vec3 fragColor;
layout (location = 1) out vec2 fragUV;

struct Vertex {
    vec3 position;
    float uv_x;
    vec3 normal;
    float uv_y;
    vec4 color;
    vec4 tangent;
};

// "pointer" type to struct containing our vertex buffer for pulling...
layout (std430, buffer_reference, buffer_reference_align = 8) readonly buffer VertexBuffer {
    Vertex vertices[];
};

// ...so host only needs to push address of buffer!
layout (std430, push_constant) uniform Registers {
    mat4 render_matrix;
    VertexBuffer vertex_buffer;
} registers;

void main() {
    // load vertex data from device address
    Vertex vtx = registers.vertex_buffer.vertices[gl_VertexIndex];

    // transform to NDC, pass color/uv through
    gl_Position = registers.render_matrix * vec4(vtx.position, 1.f);
    fragColor = vtx.color.xyz;
    fragUV = vec2(vtx.uv_x, vtx.uv_y);
}
