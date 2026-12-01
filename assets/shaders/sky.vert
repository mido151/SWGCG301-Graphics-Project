#version 330 core
// Sky vertex shader (Nour - tasks 50, 51)

layout(location = 0) in vec3 position;
layout(location = 2) in vec2 tex_coord;

// projection * view * translate(cameraPosition): the sphere is centered on the camera.
uniform mat4 transform;

out vec2 vTexCoord;

void main() {
    vTexCoord = tex_coord;
    vec4 clipPosition = transform * vec4(position, 1.0);
    // Depth trick: use w as z. After the perspective divide, z/w = 1.0 = the far plane,
    // so the sky is behind everything else.
    gl_Position = clipPosition.xyww;
}