#version 330 core

layout(location = 0) in vec2 aPosition;

out vec2 vTexCoord;

void main() {
    // The oversized fullscreen triangle uses (-1,-1), (3,-1), and (-1,3).
    // This mapping interpolates to [0,1] across the visible viewport.
    vTexCoord = aPosition * 0.5 + 0.5;
    gl_Position = vec4(aPosition, 0.0, 1.0);
}
