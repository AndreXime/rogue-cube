#version 450

layout(set = 0, binding = 0) uniform sampler2DArray blockTextures;

layout(location = 0) in vec2 fragUv;
layout(location = 1) flat in float fragLayer;
layout(location = 2) in float fragShade;
layout(location = 3) in float fragDistance;
layout(location = 4) in vec3 fragWorld;

layout(push_constant) uniform PushConstants {
    mat4 viewProjection;
    vec4 sky;
    vec4 fog;
} pc;

layout(location = 0) out vec4 outColor;

vec3 mistColor() {
    vec3 haze = vec3(0.64, 0.70, 0.76);
    return mix(haze, pc.sky.rgb, 0.28) * mix(0.35, 1.0, pc.sky.w);
}

float wallMist(vec3 world) {
    float wall = pc.fog.x;
    float worldSize = pc.fog.z;
    if (worldSize <= 1.0 || pc.fog.y <= 0.0) return 0.0;
    float wallMax = worldSize - 1.0 - wall;
    float outside = max(max(wall - world.x, world.x - wallMax), max(wall - world.z, world.z - wallMax));
    if (outside <= 0.0) return 0.0;
    float t = clamp(ceil(outside) / 10.0, 0.0, 1.0);
    return clamp(0.24 + t * 0.50 + t * t * 0.26, 0.0, 1.0);
}

void main() {
    vec3 mist = mistColor();
    if (fragLayer < -4.0) {
        float alpha = mix(0.22, 0.50, clamp(fragShade, 0.0, 1.0));
        outColor = vec4(mist, alpha);
        return;
    }
    vec4 color = fragLayer < 0.0 ? vec4(1.0) : texture(blockTextures, vec3(fragUv, fragLayer));
    if (color.a < 0.5) discard;
    vec3 lit = color.rgb * fragShade * pc.sky.w;
    lit = mix(lit, mist, wallMist(fragWorld));
    outColor = vec4(lit, color.a);
}
