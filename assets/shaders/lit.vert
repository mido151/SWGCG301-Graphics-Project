#version 330 core
// Lit material vertex shader (Nour - Phase 3 task N1).
// Sends the world position, the world normal and the texture coordinates to lit.frag,
// because lighting is computed in WORLD space (that is where the lights and camera are).

layout(location = 0) in vec3 position;
layout(location = 2) in vec2 tex_coord;
layout(location = 3) in vec3 normal;

uniform mat4 transform;                  // projection * view * model, same as in Phase 2
uniform mat4 objectToWorld;              // the model matrix
uniform mat4 objectToWorldInvTranspose;  // transpose(inverse(model)): keeps normals correct when the scale is not uniform

out vec3 vWorldPosition;
out vec3 vWorldNormal;
out vec2 vTexCoord;

void main() {
    gl_Position = transform * vec4(position, 1.0);
    vWorldPosition = (objectToWorld * vec4(position, 1.0)).xyz;     // w = 1: a point, so it moves
    vWorldNormal = (objectToWorldInvTranspose * vec4(normal, 0.0)).xyz;   // w = 0: a direction, so it does not move
    vTexCoord = tex_coord;
}
