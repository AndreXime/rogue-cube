#pragma once

#include "world.hpp"

#include <algorithm>

constexpr float PLAYER_HALF_WIDTH = 0.3f;
constexpr float PLAYER_HEIGHT = 1.8f;
constexpr float EYE_HEIGHT = 1.62f;
constexpr float GRAVITY = 28.0f;
constexpr float JUMP_SPEED = 8.5f;
constexpr int GUN_MAG = 8;
constexpr float GUN_RELOAD = 1.15f;

struct Combatant {
    int health = 20;
    int maxHealth = 20;
    float invulnerable = 0;
};

struct Player {
    Vec3 feet;
    Vec3 velocity{0, 0, 0};
    bool onGround = false;
    bool flying = false;
    bool touchingWall = false;
    float stun = 0;
    Combatant combat{20, 20, 0};
    float attackCooldown = 0;
    float swing = 0;
    float recoil = 0;
    int coins = 0;
    int upgradeSpeed = 0;
    int upgradeHealth = 0;
    int upgradeGunRate = 0;
    int upgradeSwordRate = 0;
    int upgradeGunDamage = 0;
    int upgradeSwordDamage = 0;
    int ammo = GUN_MAG;
    float reloadIn = 0;
    uint8_t reloadKind = 254;
    float comboWindow = 0;
    int comboStep = 0;
    bool perkKnock = false;
    bool perkJump = false;
    bool perkMag = false;
    bool ownsShotgun = false;
    bool ownsSpear = false;
    bool ownsBomb = false;
    bool ownsHammer = false;
    bool ownsCrossbow = false;
    int shotgunAmmo = 0;
    int bombs = 0;
    bool crossbowLoaded = false;
    float hammerCharge = 0;
    bool hammerCharging = false;

    Vec3 eye() const { return feet + Vec3{0, EYE_HEIGHT, 0}; }
};

struct MovementInput {
    Vec3 horizontalDirection;  // unitário ou zero
    bool jump, descend, sprint;
};

// Bordas do mundo e o fundo funcionam como paredes invisíveis.
inline bool blocksMovement(int x, int y, int z) {
    if (x < 0 || z < 0 || y < 0 || x >= WORLD_X || z >= WORLD_Z) return true;
    return isSolid(blockAt(x, y, z));
}

inline bool outsideArena(int x, int z) {
    return x <= WALL_MIN || x >= WALL_MAX || z <= WALL_MIN || z >= WALL_MAX;
}

inline bool playerBlocksMovement(int x, int y, int z) {
    if (outsideArena(x, z)) return true;
    return blocksMovement(x, y, z);
}

template <typename Predicate>
bool anyBlockInBody(Vec3 feet, float halfWidth, float height, Predicate matches) {
    for (int x = (int)std::floor(feet.x - halfWidth); x <= (int)std::floor(feet.x + halfWidth); x++)
        for (int y = (int)std::floor(feet.y); y <= (int)std::floor(feet.y + height); y++)
            for (int z = (int)std::floor(feet.z - halfWidth); z <= (int)std::floor(feet.z + halfWidth); z++)
                if (matches(x, y, z)) return true;
    return false;
}

template <typename Predicate>
bool anyBlockInBody(Vec3 feet, Predicate matches) {
    return anyBlockInBody(feet, PLAYER_HALF_WIDTH, PLAYER_HEIGHT, matches);
}

inline bool collidesAt(Vec3 feet, float halfWidth, float height) {
    return anyBlockInBody(feet, halfWidth, height, blocksMovement);
}

inline bool playerCollides(Vec3 feet) {
    return anyBlockInBody(feet, PLAYER_HALF_WIDTH, PLAYER_HEIGHT, playerBlocksMovement);
}

inline bool playerInWater(Vec3 feet) {
    return anyBlockInBody(feet, [](int x, int y, int z) { return blockAt(x, y, z) == WATER; });
}

inline bool blockOverlapsPlayer(const int block[3], const Player& player) {
    const Vec3& p = player.feet;
    return block[0] < p.x + PLAYER_HALF_WIDTH && block[0] + 1 > p.x - PLAYER_HALF_WIDTH &&
           block[1] < p.y + PLAYER_HEIGHT && block[1] + 1 > p.y &&
           block[2] < p.z + PLAYER_HALF_WIDTH && block[2] + 1 > p.z - PLAYER_HALF_WIDTH;
}

// Move um eixo por vez. Ao colidir, encosta o corpo na face do bloco em vez de só desfazer o passo,
// senão ele pararia flutuando a até um passo de distância do chão.
inline bool moveAxis(Vec3& feet, Vec3& velocity, float halfWidth, float height, int axis, float delta) {
    feet[axis] += delta;
    if (!collidesAt(feet, halfWidth, height)) return false;
    float below = axis == 1 ? 0.0f : halfWidth;
    float above = axis == 1 ? height : halfWidth;
    const float gap = 0.001f;
    if (delta > 0) feet[axis] = std::floor(feet[axis] + above) - above - gap;
    else feet[axis] = std::floor(feet[axis] - below) + 1 + below + gap;
    velocity[axis] = 0;
    return true;
}

inline bool moveAxis(Player& player, int axis, float delta) {
    player.feet[axis] += delta;
    if (!playerCollides(player.feet)) return false;
    float below = axis == 1 ? 0.0f : PLAYER_HALF_WIDTH;
    float above = axis == 1 ? PLAYER_HEIGHT : PLAYER_HALF_WIDTH;
    const float gap = 0.001f;
    if (delta > 0) player.feet[axis] = std::floor(player.feet[axis] + above) - above - gap;
    else player.feet[axis] = std::floor(player.feet[axis] - below) + 1 + below + gap;
    player.velocity[axis] = 0;
    return true;
}

inline void updatePlayer(Player& player, const MovementInput& input, float deltaTime) {
    player.stun = std::max(0.0f, player.stun - deltaTime);
    Vec3 wish = input.horizontalDirection;
    if (player.flying) {
        float speed = input.sprint ? 20.0f : 10.0f;
        player.velocity = {wish.x * speed, (float)(input.jump - input.descend) * speed, wish.z * speed};
    } else if (playerInWater(player.feet)) {
        float speed = (input.sprint ? 3.5f : 2.5f) * (1.0f + 0.12f * (float)player.upgradeSpeed);
        if (player.stun == 0) {
            player.velocity.x = wish.x * speed;
            player.velocity.z = wish.z * speed;
        }
        player.velocity.y = std::max(player.velocity.y - 10.0f * deltaTime, -3.0f);
        // Encostado na margem, o pulo é forte o bastante para subir um bloco e sair da água.
        if (input.jump) player.velocity.y = player.touchingWall ? JUMP_SPEED : 3.5f;
    } else {
        float speed = (input.sprint ? 5.6f : 4.3f) * (1.0f + 0.12f * (float)player.upgradeSpeed);
        if (player.stun == 0) {
            player.velocity.x = wish.x * speed;
            player.velocity.z = wish.z * speed;
        }
        player.velocity.y = std::max(player.velocity.y - GRAVITY * deltaTime, -50.0f);
        if (input.jump && player.onGround)
            player.velocity.y = JUMP_SPEED * (player.perkJump ? 1.28f : 1.0f);
    }

    // Subpassos de no máximo 0.4 bloco: o encaixe em moveAxis só funciona se o passo for menor que um bloco.
    const Vec3& v = player.velocity;
    float fastest = std::max({std::abs(v.x), std::abs(v.y), std::abs(v.z)});
    int steps = std::max(1, (int)std::ceil(fastest * deltaTime / 0.4f));
    float stepTime = deltaTime / steps;
    player.onGround = false;
    player.touchingWall = false;
    for (int s = 0; s < steps; s++)
        for (int axis = 0; axis < 3; axis++) {
            float delta = player.velocity[axis] * stepTime;
            if (!moveAxis(player, axis, delta)) continue;
            if (axis == 1 && delta < 0) player.onGround = true;
            if (axis != 1) player.touchingWall = true;
        }
}
