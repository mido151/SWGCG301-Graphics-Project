#version 330 core
// Test shader used by Nour's asset demo (nour_demo). Rahma's TexturedMaterial will bring its own.

layout(location = 0) in vec3 position;
layout(location = 1) in vec4 color;
layout(location = 2) in vec2 tex_coord;

uniform mat4 transform;   // projection * view * model

out vec4 vColor;
out vec2 vTexCoord;

void main() {
    gl_Position = transform * vec4(position, 1.0);
    vColor = color;
    vTexCoord = tex_coord;
}