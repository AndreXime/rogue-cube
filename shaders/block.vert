#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec2 inUv;
layout(location = 2) in float inLayer;
layout(location = 3) in float inShade;

layout(push_constant) uniform PushConstants {
    mat4 viewProjection;
    vec4 sky;
    vec4 fog;
} pc;

layout(location = 0) out vec2 fragUv;
layout(location = 1) flat out float fragLayer;
layout(location = 2) out float fragShade;
layout(location = 3) out float fragDistance;
layout(location = 4) out vec3 fragWorld;

void main() {
    gl_Position = pc.viewProjection * vec4(inPosition, 1.0);
    fragUv = inUv;
    fragLayer = inLayer;
    fragShade = inShade;
    fragDistance = gl_Position.w;
    fragWorld = inPosition;
}
