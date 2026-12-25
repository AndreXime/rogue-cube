#pragma once

#include "shop.hpp"

inline int fillHotbar(const Player& player, uint8_t* out) {
    int n = 0;
    out[n++] = ITEM_GUN;
    out[n++] = ITEM_SWORD;
    if (player.ownsShotgun) out[n++] = ITEM_SHOTGUN;
    if (player.ownsSpear) out[n++] = ITEM_SPEAR;
    if (player.ownsBomb) out[n++] = ITEM_BOMB;
    if (player.ownsHammer) out[n++] = ITEM_HAMMER;
    if (player.ownsCrossbow) out[n++] = ITEM_CROSSBOW;
    return n;
}

inline Vec3 yawedDirection(Vec3 direction, float yaw) {
    float c = std::cos(yaw), s = std::sin(yaw);
    return normalize({direction.x * c - direction.z * s, direction.y, direction.x * s + direction.z * c});
}

inline bool fireShotgun(Vec3 origin, Vec3 direction, float& cooldown, std::vector<Bullet>& bullets,
                        float cooldownTime, int pelletDamage, int* ammo) {
    if (cooldown > 0) return false;
    if (ammo && *ammo <= 0) return false;
    cooldown = cooldownTime;
    if (ammo) (*ammo)--;
    for (int k = -2; k <= 2; k++) {
        Vec3 dir = yawedDirection(direction, (float)k / 2.0f * 0.157f);
        Bullet pellet = makeBullet(origin, dir, pelletDamage);
        pellet.pellet = true;
        bullets.push_back(pellet);
    }
    return true;
}

inline bool fireCrossbow(Vec3 origin, Vec3 direction, float& cooldown, std::vector<Bullet>& bullets,
                         float cooldownTime, int damage, bool* loaded) {
    if (cooldown > 0) return false;
    if (loaded && !*loaded) return false;
    cooldown = cooldownTime;
    if (loaded) *loaded = false;
    Vec3 dir = normalize(direction);
    Bullet bolt = makeBullet(origin, dir, damage);
    bolt.velocity = dir * (BULLET_SPEED * 0.45f);
    bolt.bolt = true;
    bolt.pierceLeft = 3;
    bolt.remainingDamage = damage;
    bullets.push_back(bolt);
    return true;
}

inline bool throwBomb(Vec3 origin, Vec3 direction, float& cooldown, std::vector<Bullet>& bullets, int* stock) {
    if (cooldown > 0) return false;
    if (stock && *stock <= 0) return false;
    cooldown = PLAYER_BOMB_COOLDOWN;
    if (stock) (*stock)--;
    Vec3 dir = normalize(direction);
    Bullet bomb;
    bomb.position = origin + dir * 0.4f;
    bomb.velocity = dir * 14.0f + Vec3{0, 4.0f, 0};
    bomb.life = 2.5f;
    bomb.alive = true;
    bomb.bomb = true;
    bomb.bombOrigin = origin;
    bullets.push_back(bomb);
    return true;
}

inline int trySpear(Vec3 origin, Vec3 direction, Zombie* zombies, int zombieCount, float& cooldown, int damage,
                    float cooldownTime, float knockback) {
    cooldown = cooldownTime;
    Vec3 look = direction;
    look.y = 0;
    if (dot(look, look) < 1e-6f) look = {0, 0, 1};
    look = normalize(look);
    struct Hit {
        int index;
        float distance;
    };
    Hit hits[2] = {{-1, 99.0f}, {-1, 99.0f}};
    constexpr float SPEAR_REACH = 4.6f;
    for (int i = 0; i < zombieCount; i++) {
        if (!zombieAlive(zombies[i].combat)) continue;
        float distance = 0;
        if (!rayHitsBody(origin, direction, zombies[i].body, SPEAR_REACH, distance)) continue;
        Vec3 toZ = {zombies[i].body.feet.x - origin.x, 0, zombies[i].body.feet.z - origin.z};
        if (dot(toZ, toZ) < 1e-6f) continue;
        toZ = normalize(toZ);
        if (dot(look, toZ) < 0.96f) continue;
        if (hits[0].index < 0 || distance < hits[0].distance) {
            hits[1] = hits[0];
            hits[0] = {i, distance};
        } else if (hits[1].index < 0 || distance < hits[1].distance) {
            hits[1] = {i, distance};
        }
    }
    int n = 0;
    for (Hit hit : hits) {
        if (hit.index < 0) continue;
        if (applyDamage(zombies[hit.index].combat, damage, HIT_INVULNERABLE)) {
            applyKnockback(zombies[hit.index].body, origin, knockback);
            zombies[hit.index].hurtFlash = 0.15f;
            n++;
        }
    }
    return n;
}

inline int hammerChargeLevel(float charge) {
    if (charge < 0.90f) return 1;
    if (charge < 1.35f) return 2;
    return 3;
}

inline void tickHammerCharge(Player& player, float deltaTime, bool holding) {
    if (!holding) return;
    player.hammerCharging = true;
    player.hammerCharge = std::min(1.35f, player.hammerCharge + deltaTime);
}

inline AttackResult releaseHammer(Player& player, Vec3 origin, Vec3 direction, Zombie* zombies, int count) {
    int level = hammerChargeLevel(player.hammerCharge);
    player.hammerCharge = 0;
    player.hammerCharging = false;
    int damage = playerSwordDamage(player);
    if (level == 1) damage = std::max(1, (int)(damage * 0.9f));
    else if (level == 2) damage = std::max(1, (int)(damage * 1.3f));
    else damage = std::max(1, (int)(damage * 1.8f));
    float cool = playerSwordCooldown(player) * (level == 3 ? 1.25f : 1.0f);
    float knock = playerSwordKnockback(player);
    AttackResult result = tryMeleeAttack(origin, direction, zombies, count, true, player.attackCooldown, damage, cool, knock);
    if (result.hit && result.zombieIndex >= 0) {
        if (level == 1) zombies[result.zombieIndex].body.stun = 0;
        else zombies[result.zombieIndex].body.stun = level == 3 ? 1.0f : 0.45f;
        if (level == 3) zombies[result.zombieIndex].shieldBroken = 1.5f;
    }
    return result;
}
