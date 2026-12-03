#version 330 core
// Sky fragment shader (Nour - task 50)

in vec2 vTexCoord;

uniform sampler2D tex;   // the night-sky picture (equirectangular: 360 degrees wide, 180 tall)
uniform vec4 tint;       // multiply color, e.g. darken the sky as the timer runs out

out vec4 fragColor;

void main() {
    fragColor = tint * texture(tex, vTexCoord);
}