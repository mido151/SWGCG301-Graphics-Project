#version 330 core
// Test shader used by Nour's asset demo (nour_demo).

in vec4 vColor;
in vec2 vTexCoord;

uniform sampler2D tex;
uniform vec4 tint;

out vec4 fragColor;

void main() {
    fragColor = tint * vColor * texture(tex, vTexCoord);
}