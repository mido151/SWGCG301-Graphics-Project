#version 330 core
// Textured material fragment shader (Rahma - task 34). Also used by Nour's asset demo.
// color = tint * vertex color * texture color

in vec4 vColor;
in vec2 vTexCoord;

uniform sampler2D tex;
uniform vec4 tint;
uniform float alphaThreshold;   // 0 = keep every pixel. 0.5 = cut out pixels that are mostly see-through.

out vec4 fragColor;

void main() {
    fragColor = tint * vColor * texture(tex, vTexCoord);
    // Alpha testing: throw the pixel away completely (no color, no depth). Used for cut-outs
    // like leaves or fences, which then need NO sorting because they stay opaque.
    if (fragColor.a < alphaThreshold) discard;
}
