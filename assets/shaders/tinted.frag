#version 330 core
// Tinted material fragment shader (Rahma - task 33): every pixel gets the same color.

uniform vec4 tint;   // r, g, b, a (a < 1 is see-through when the material enables blending)

out vec4 fragColor;

void main() {
    fragColor = tint;
}
