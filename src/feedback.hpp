#pragma once

#include "math.hpp"

#include <algorithm>
#include <cstdint>

struct CameraShake {
    float trauma = 0;
    uint32_t rng = 1;
};

inline float shakeRng(CameraShake& shake) {
    shake.rng = shake.rng * 1664525u + 1013904223u;
    return (shake.rng & 0xFFFF) / 65535.0f;
}

inline void addTrauma(CameraShake& shake, float amount) {
    shake.trauma = std::min(1.0f, shake.trauma + amount);
}

inline void tickShake(CameraShake& shake, float deltaTime) {
    shake.trauma = std::max(0.0f, shake.trauma - deltaTime * 2.8f);
}

inline Vec3 shakeOffset(CameraShake& shake) {
    float mag = shake.trauma * shake.trauma * 0.14f;
    return {(shakeRng(shake) - 0.5f) * 2.0f * mag, (shakeRng(shake) - 0.5f) * 2.0f * mag * 0.55f, 0};
}
