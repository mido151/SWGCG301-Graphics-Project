#version 330 core
// Lit material fragment shader (Nour - Phase 3 tasks N1 and N2): Blinn-Phong lighting with
// directional, point and spot lights, and five texture maps.

#define MAX_LIGHTS 16
#define DIRECTIONAL 0
#define POINT 1
#define SPOT 2

struct Light {
    int type;           // DIRECTIONAL, POINT or SPOT
    vec3 position;      // world space (point and spot)
    vec3 direction;     // world space, where the light is GOING (directional and spot)
    vec3 color;
    vec3 attenuation;   // constant, linear, quadratic (point and spot)
    vec2 coneAngles;    // inner, outer, in radians (spot)
};

struct Material {
    sampler2D albedo;            // unit 0: the surface color
    sampler2D specular;          // unit 1: the color of the shiny highlight (black = not shiny)
    sampler2D roughness;         // unit 2: 0 = smooth (small sharp highlight), 1 = rough (wide dull highlight)
    sampler2D ambientOcclusion;  // unit 3: 1 = open, 0 = hidden corner that ambient light cannot reach
    sampler2D emission;          // unit 4: light the surface gives off by itself
};

uniform Light lights[MAX_LIGHTS];
uniform int lightCount;          // how many entries of lights[] are used
uniform Material material;
uniform vec3 cameraPosition;
uniform vec3 ambientLight;

in vec3 vWorldPosition;
in vec3 vWorldNormal;
in vec2 vTexCoord;

out vec4 fragColor;

void main() {
    // Interpolation between the three corners makes the normal shorter, so normalize again.
    vec3 normal = normalize(vWorldNormal);
    vec3 toCamera = normalize(cameraPosition - vWorldPosition);

    // ---- N2: read the five maps ----
    vec4 albedo = texture(material.albedo, vTexCoord);
    vec3 specularColor = texture(material.specular, vTexCoord).rgb;
    float roughness = texture(material.roughness, vTexCoord).r;
    float ambientOcclusion = texture(material.ambientOcclusion, vTexCoord).r;
    vec3 emission = texture(material.emission, vTexCoord).rgb;

    // Smooth surface -> big exponent -> small sharp highlight. Rough -> small exponent -> wide highlight.
    float shininess = mix(128.0, 4.0, roughness);

    // Ambient occlusion darkens ONLY the ambient light (direct lights are handled below).
    vec3 color = albedo.rgb * ambientLight * ambientOcclusion;

    // ---- N1: add every light ----
    for (int i = 0; i < min(lightCount, MAX_LIGHTS); i++) {
        vec3 toLight;
        float strength = 1.0;

        if (lights[i].type == DIRECTIONAL) {
            toLight = -lights[i].direction;   // the light goes along "direction", so it comes from the opposite side
        } else {
            vec3 difference = lights[i].position - vWorldPosition;
            float d = length(difference);
            toLight = difference / d;
            // Farther away -> weaker: 1 / (constant + linear * d + quadratic * d * d)
            vec3 a = lights[i].attenuation;
            strength = 1.0 / (a.x + a.y * d + a.z * d * d);

            if (lights[i].type == SPOT) {
                // Compare cosines, not angles: a bigger cosine means closer to the middle of the cone.
                float cosAngle = dot(normalize(lights[i].direction), -toLight);
                float cosInner = cos(lights[i].coneAngles.x);
                float cosOuter = cos(lights[i].coneAngles.y);
                // 1 inside the inner angle, 0 outside the outer angle, a smooth fade in between.
                strength *= smoothstep(cosOuter, cosInner, cosAngle);
            }
        }
        toLight = normalize(toLight);

        // Diffuse (Lambert): brightest when the light hits the surface straight on.
        float diffuse = max(dot(normal, toLight), 0.0);

        // Specular (Blinn-Phong): uses the "half vector" between the light and camera directions.
        // Only when the light reaches the front of the surface, so the back side never shines.
        float specular = 0.0;
        if (diffuse > 0.0) {
            vec3 halfVector = normalize(toLight + toCamera);
            specular = pow(max(dot(normal, halfVector), 0.0), shininess);
        }

        color += lights[i].color * strength * (albedo.rgb * diffuse + specularColor * specular);
    }

    // Emission is added at the end, so glowing parts are visible even with no light at all.
    color += emission;

    fragColor = vec4(color, albedo.a);
}
