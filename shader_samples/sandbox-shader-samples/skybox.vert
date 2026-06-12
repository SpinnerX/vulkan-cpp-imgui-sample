#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inColor;
layout(location = 2) in vec2 inTexCoords;
layout(location = 3) in vec3 inNormals;


layout(set = 0, binding = 0) uniform global_uniform {
    vec4 forwards;
    vec4 right;
    vec4 up;
} cameraData;

layout(location = 0) out vec3 forwards;

const vec2  screen_corners[6] = vec2[](
    vec2(-1.0, -1.0),
    vec2(-1.0, 1.0),
    vec2(1.0, 1.0),
    vec2(1.0, 1.0),
    vec2(1.0, 1.0),
    vec2(-1.0, -1.0)
);

void main() {
    // tex_coord = inPosition;
    
    // identity matrix
    // gl_Position = global_ubo.proj * global_ubo.view * vec4(inPosition, 1.0);
    // out_color = texture(samplers[SAMP_DIFFUSE], tex_coord);

    vec2 pos = screen_corners[gl_VertexIndex];
    gl_Position = vec4(pos, 0.0, 1.0);

    forwards = normalize(cameraData.forwards + pos.x * cameraData.right - pos.y * cameraData.up).xyz;
}