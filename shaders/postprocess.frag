#version 330 core

in vec2 vTexCoord;
out vec4 fragColor;

uniform sampler2D uSceneTexture;
uniform float uVignetteStrength;
uniform float uVignetteRadius;
uniform float uVignetteSoftness;
uniform vec2 uResolution;

void main() {
    vec4 sceneColor = texture(uSceneTexture, vTexCoord);

    // Correct the horizontal distance for the render target's aspect ratio.
    vec2 centered = vTexCoord - vec2(0.5);
    float aspectRatio = max(uResolution.x, 1.0) / max(uResolution.y, 1.0);
    centered.x *= aspectRatio;
    float distanceFromCenter = length(centered);

    float radius = max(uVignetteRadius, 0.0);
    float softness = max(uVignetteSoftness, 0.0001);
    float edgeFade = smoothstep(radius, radius + softness, distanceFromCenter);
    float strength = clamp(uVignetteStrength, 0.0, 1.0);
    float brightness = 1.0 - strength * edgeFade;

    fragColor = vec4(sceneColor.rgb * brightness, sceneColor.a);
}
