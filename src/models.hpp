#pragma once

#include "combat.hpp"

inline void pushBox(std::vector<Vertex>& out, Vec3 min, Vec3 max, const float layers[6], float extraShade = 1.0f) {
    const Vec3 size = max - min;
    for (int f = 0; f < 6; f++) {
        const Face& face = FACES[f];
        Vertex quad[4];
        int normalAxis = face.dx ? 0 : face.dy ? 1 : 2;
        for (int i = 0; i < 4; i++) {
            const float* c = face.corners[i];
            float u = normalAxis == 0 ? c[2] : c[0];
            float v = normalAxis == 1 ? c[2] : 1 - c[1];
            quad[i] = {
                {min.x + c[0] * size.x, min.y + c[1] * size.y, min.z + c[2] * size.z},
                {u, v},
                layers[f],
                face.shade * extraShade,
            };
        }
        for (int i : {0, 1, 2, 0, 2, 3}) out.push_back(quad[i]);
    }
}

inline void pushBox(std::vector<Vertex>& out, Vec3 min, Vec3 max, float layer, float extraShade = 1.0f) {
    float layers[6] = {layer, layer, layer, layer, layer, layer};
    pushBox(out, min, max, layers, extraShade);
}

inline void pushTransformedBox(std::vector<Vertex>& out, const Mat4& transform, Vec3 min, Vec3 max,
                               const float layers[6], float extraShade = 1.0f) {
    size_t start = out.size();
    pushBox(out, min, max, layers, extraShade);
    for (size_t i = start; i < out.size(); i++) {
        Vec3 p = transformPoint(transform, {out[i].position[0], out[i].position[1], out[i].position[2]});
        out[i].position[0] = p.x;
        out[i].position[1] = p.y;
        out[i].position[2] = p.z;
    }
}

inline void pushTransformedBox(std::vector<Vertex>& out, const Mat4& transform, Vec3 min, Vec3 max,
                               float layer, float extraShade = 1.0f) {
    float layers[6] = {layer, layer, layer, layer, layer, layer};
    pushTransformedBox(out, transform, min, max, layers, extraShade);
}

// Espada local: empunhadura na origem, lâmina para +Y. Fio no ±Z (golpe para a frente).
inline void pushSword(std::vector<Vertex>& out, const Mat4& transform) {
    pushTransformedBox(out, transform, {-0.04f, -0.18f, -0.04f}, {0.04f, 0.12f, 0.04f}, TEX_LOG_SIDE);
    pushTransformedBox(out, transform, {-0.03f, 0.10f, -0.14f}, {0.03f, 0.18f, 0.14f}, TEX_STONE);
    pushTransformedBox(out, transform, {-0.012f, 0.16f, -0.035f}, {0.012f, 0.82f, 0.035f}, TEX_SWORD);
}

inline void pushZombie(std::vector<Vertex>& out, const Zombie& zombie) {
    if (!zombieAlive(zombie.combat)) return;
    float flash = zombie.hurtFlash > 0 ? 1.6f : 1.0f;
    float s = zombie.scale;
    bool crawl = zombie.kind == KIND_CRAWL;
    float hs = zombie.kind == KIND_HEALER ? 0.82f : 1.0f;
    float armZ = zombie.kind == KIND_GRAB ? 1.35f : 1.0f;
    float torsoShade = flash;
    if (zombie.kind == KIND_BOMB) torsoShade *= 1.35f;
    if (zombie.kind == KIND_HEALER) torsoShade *= 1.2f;
    if (zombie.kind == KIND_BLINK || zombie.kind == KIND_SPLIT) torsoShade *= 1.15f;
    if (zombie.kind == KIND_BOSS && zombie.bossPhase == 3) torsoShade *= 1.2f;
    float headY0 = crawl ? 0.28f : 1.20f * s;
    float headY1 = crawl ? 0.52f : 1.70f * s;
    float torsoY0 = crawl ? 0.12f : 0.70f * s;
    float torsoY1 = crawl ? 0.40f : 1.20f * s;
    float armY0 = crawl ? 0.18f : 1.02f * s;
    float armY1 = crawl ? 0.32f : 1.20f * s;
    float handY0 = crawl ? 0.16f : 1.04f * s;
    float handY1 = crawl ? 0.28f : 1.18f * s;
    float hipY = crawl ? 0.18f : 0.70f * s;
    float legH = crawl ? 0.16f : ((zombie.kind == KIND_LEAP || (zombie.kind == KIND_BOSS && zombie.bossPhase == 2))
                                      ? 0.70f * s * 1.15f
                                      : 0.70f * s);
    float legShade = flash * (zombie.kind == KIND_BOSS && zombie.bossPhase == 2 ? 1.15f : 1.0f);
    Mat4 world = translate(zombie.body.feet) * rotateY(-zombie.yaw + (float)M_PI / 2);
    float leg = std::sin(zombie.walkCycle) * 0.5f;
    float head[6] = {
        (float)TEX_ZOMBIE_SKIN, (float)TEX_ZOMBIE_SKIN,
        (float)TEX_ZOMBIE_SKIN, (float)TEX_ZOMBIE_SKIN,
        (float)TEX_ZOMBIE_FACE, (float)TEX_ZOMBIE_SKIN,
    };
    pushTransformedBox(out, world, {-0.25f * s * hs, headY0, -0.25f * s * hs}, {0.25f * s * hs, headY1, 0.25f * s * hs},
                       head, flash);
    pushTransformedBox(out, world, {-0.25f * s, torsoY0, -0.12f * s}, {0.25f * s, torsoY1, 0.12f * s}, TEX_ZOMBIE_SHIRT,
                       torsoShade);
    if (zombie.kind == KIND_ARMOR)
        pushTransformedBox(out, world, {-0.32f * s, torsoY0, -0.16f * s}, {0.32f * s, torsoY1, 0.16f * s}, TEX_STONE,
                           flash);
    if (zombie.kind == KIND_BOMB)
        pushTransformedBox(out, world, {-0.10f * s, torsoY0 + 0.12f * s, 0.10f * s},
                           {0.10f * s, torsoY0 + 0.32f * s, 0.22f * s}, TEX_SAND, flash);
    if (zombie.kind == KIND_SHIELD)
        pushTransformedBox(out, world, {-0.22f * s, 0.70f * s, 0.28f * s}, {0.22f * s, 1.45f * s, 0.42f * s}, TEX_STONE,
                           flash);
    pushTransformedBox(out, world, {-0.42f * s, armY0, 0.06f * s}, {-0.24f * s, armY1, 0.34f * s * armZ}, TEX_ZOMBIE_SHIRT,
                       flash);
    pushTransformedBox(out, world, {0.24f * s, armY0, 0.06f * s}, {0.42f * s, armY1, 0.34f * s * armZ}, TEX_ZOMBIE_SHIRT,
                       flash);
    pushTransformedBox(out, world, {-0.40f * s, handY0, 0.34f * s * armZ}, {-0.26f * s, handY1, 0.52f * s * armZ},
                       TEX_ZOMBIE_SKIN, flash);
    pushTransformedBox(out, world, {0.26f * s, handY0, 0.34f * s * armZ}, {0.40f * s, handY1, 0.52f * s * armZ},
                       TEX_ZOMBIE_SKIN, flash);
    Mat4 hip = world * translate({0, hipY, 0});
    pushTransformedBox(out, hip * rotateX(leg) * translate({0, -hipY, 0}), {-0.22f * s, 0.00f, -0.10f * s},
                       {-0.02f * s, legH, 0.10f * s}, TEX_ZOMBIE_PANTS, legShade);
    pushTransformedBox(out, hip * rotateX(-leg) * translate({0, -hipY, 0}), {0.02f * s, 0.00f, -0.10f * s},
                       {0.22f * s, legH, 0.10f * s}, TEX_ZOMBIE_PANTS, legShade);
}

inline void pushGib(std::vector<Vertex>& out, const Gib& gib) {
    if (!gib.alive) return;
    Vec3 p = gib.position;
    float h = gib.size;
    pushBox(out, {p.x - h, p.y, p.z - h}, {p.x + h, p.y + h * 1.4f, p.z + h}, gib.layer, 1.2f);
}

// Cano no -Z, o mesmo eixo para onde a câmera olha no espaço de visão.
inline void pushGun(std::vector<Vertex>& out, const Mat4& transform) {
    pushTransformedBox(out, transform, {-0.025f, -0.11f, -0.02f}, {0.025f, 0.01f, 0.05f}, TEX_LOG_SIDE);
    pushTransformedBox(out, transform, {-0.03f, -0.015f, -0.16f}, {0.03f, 0.04f, 0.04f}, TEX_GUN);
    pushTransformedBox(out, transform, {-0.016f, 0.000f, -0.34f}, {0.016f, 0.028f, -0.14f}, TEX_GUN);
}

inline void pushShotgun(std::vector<Vertex>& out, const Mat4& transform) {
    pushTransformedBox(out, transform, {-0.03f, -0.12f, -0.02f}, {0.03f, 0.02f, 0.06f}, TEX_LOG_SIDE);
    pushTransformedBox(out, transform, {-0.045f, -0.02f, -0.22f}, {0.045f, 0.05f, 0.05f}, TEX_GUN);
    pushTransformedBox(out, transform, {-0.028f, 0.000f, -0.28f}, {0.028f, 0.04f, -0.10f}, TEX_GUN);
}

inline void pushSpear(std::vector<Vertex>& out, const Mat4& transform) {
    pushTransformedBox(out, transform, {-0.018f, -0.20f, -0.018f}, {0.018f, 0.55f, 0.018f}, TEX_LOG_SIDE);
    pushTransformedBox(out, transform, {-0.012f, 0.50f, -0.012f}, {0.012f, 0.92f, 0.012f}, TEX_SWORD);
}

inline void pushHeldBomb(std::vector<Vertex>& out, const Mat4& transform) {
    pushTransformedBox(out, transform, {-0.07f, -0.08f, -0.07f}, {0.07f, 0.06f, 0.07f}, TEX_SAND, 1.2f);
}

inline void pushHammer(std::vector<Vertex>& out, const Mat4& transform) {
    pushTransformedBox(out, transform, {-0.025f, -0.16f, -0.025f}, {0.025f, 0.42f, 0.025f}, TEX_LOG_SIDE);
    pushTransformedBox(out, transform, {-0.12f, 0.36f, -0.08f}, {0.12f, 0.56f, 0.08f}, TEX_STONE);
}

inline void pushCrossbow(std::vector<Vertex>& out, const Mat4& transform) {
    pushTransformedBox(out, transform, {-0.03f, -0.06f, -0.18f}, {0.03f, 0.04f, 0.08f}, TEX_LOG_SIDE);
    pushTransformedBox(out, transform, {-0.16f, -0.02f, -0.10f}, {0.16f, 0.02f, -0.02f}, TEX_STONE);
    pushTransformedBox(out, transform, {-0.008f, -0.01f, -0.32f}, {0.008f, 0.015f, -0.16f}, TEX_SWORD);
}

inline void pushBullet(std::vector<Vertex>& out, const Bullet& bullet) {
    if (!bullet.alive) return;
    Vec3 p = bullet.position;
    if (bullet.bomb) {
        pushBox(out, {p.x - 0.10f, p.y - 0.10f, p.z - 0.10f}, {p.x + 0.10f, p.y + 0.10f, p.z + 0.10f}, TEX_SAND, 1.3f);
        return;
    }
    pushBox(out, {p.x - 0.04f, p.y - 0.04f, p.z - 0.04f}, {p.x + 0.04f, p.y + 0.04f, p.z + 0.04f}, TEX_SWORD, 1.4f);
}

inline Mat4 gunViewTransform(float recoil) {
    float kick = recoil > 0 ? recoil / 0.12f : 0.0f;
    return translate({0.28f, -0.22f - kick * 0.03f, -0.48f}) * rotateY(-0.18f) * rotateX(0.08f + kick * 0.5f);
}

inline Mat4 swordViewTransform(float swing) {
    float t = swing > 0 ? 1.0f - swing / 0.25f : 0.0f;
    float chop = std::sin(t * (float)M_PI);
    return translate({0.42f - chop * 0.10f, -0.34f - chop * 0.12f, -0.68f - chop * 0.38f}) *
           rotateY(-0.28f + chop * 0.28f) * rotateX(-0.20f - chop * 1.45f) * rotateZ(0.18f - chop * 0.12f);
}
