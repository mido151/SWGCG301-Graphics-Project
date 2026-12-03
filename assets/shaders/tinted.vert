#version 330 core
// Tinted material vertex shader (Rahma - task 33)

layout(location = 0) in vec3 position;

uniform mat4 transform;   // projection * view * model, set per object by the forward renderer

void main() {
    gl_Position = transform * vec4(position, 1.0);
}
