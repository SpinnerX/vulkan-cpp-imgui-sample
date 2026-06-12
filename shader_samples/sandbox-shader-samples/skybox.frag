#version 450

// layout(location = 0) in vec3 inTexCoords;

// layout(location = 0) out vec3 outColor;

// // samplers
// const int SAMP_DIFFUSE = 0;
// layout(set = 1, binding = 0) uniform samplerCube samplers[1];

// void main() {
//     outColor = texture(samplers[SAMP_DIFFUSE], inTexCoords);
// }

layout(location = 0) in vec3 forwards;

layout(set = 1, binding = 0) uniform samplerCube cubemapMaterial;

layout(location = 0) out vec4 outColor;

void main() {
    outColor = texture(cubemapMaterial, forwards);
}