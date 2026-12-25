#pragma once

#include "path.hpp"
#include "player.hpp"

#include <cstdint>
#include <vector>

constexpr int PLAYER_MAX_HEALTH = 20;
constexpr int ZOMBIE_MAX_HEALTH = 20;
constexpr int SWORD_DAMAGE = 12;
constexpr int FIST_DAMAGE = 1;
constexpr int ZOMBIE_DAMAGE = 5;
constexpr float HIT_INVULNERABLE = 0.4f;
constexpr float SWORD_COOLDOWN = 0.55f;
constexpr float FIST_COOLDOWN = 0.4f;
constexpr float ZOMBIE_ATTACK_COOLDOWN = 0.65f;
constexpr float SWORD_REACH = 3.2f;
constexpr float FIST_REACH = 2.5f;
constexpr float SWORD_KNOCKBACK = 14.0f;
constexpr float ZOMBIE_KNOCKBACK = 8.5f;
constexpr float ZOMBIE_SPEED = 3.3f;
constexpr float ZOMBIE_SPEED_MAX = 6.0f;
constexpr float ZOMBIE_HALF_WIDTH = 0.3f;
constexpr float ZOMBIE_HEIGHT = 1.95f;
constexpr float ZOMBIE_ARM_FORWARD = 0.28f;
constexpr float ZOMBIE_ARM_SIDE = 0.33f;
constexpr float ZOMBIE_ARM_RADIUS = 0.24f;
constexpr uint8_t ITEM_SWORD = 255;
constexpr uint8_t ITEM_GUN = 254;
constexpr uint8_t ITEM_SHOTGUN = 253;
constexpr uint8_t ITEM_SPEAR = 252;
constexpr uint8_t ITEM_BOMB = 251;
constexpr uint8_t ITEM_HAMMER = 250;
constexpr uint8_t ITEM_CROSSBOW = 249;
constexpr int HOTBAR_CAP = 7;
constexpr int SHOTGUN_MAG = 4;
constexpr int BOMB_STOCK_MAX = 3;
constexpr float PLAYER_BOMB_RANGE = 12.0f;
constexpr float PLAYER_BOMB_COOLDOWN = 0.7f;
constexpr int GUN_DAMAGE = 7;
constexpr float GUN_COOLDOWN = 0.38f;
constexpr float GUN_KNOCKBACK = 6.0f;
constexpr float BULLET_SPEED = 55.0f;
constexpr float BULLET_LIFE = 1.4f;
constexpr float GUN_HIT_INVULNERABLE = 0.08f;
constexpr float HEADSHOT_MUL = 2.0f;
constexpr float SPIT_SPEED = 16.0f;
constexpr float CAMPFIRE_HEAL_EVERY = 0.55f;

enum ZombieKind : int {
    KIND_NORMAL,
    KIND_RUNNER,
    KIND_BRUTE,
    KIND_SPITTER,
    KIND_BOSS,
    KIND_BOMB,
    KIND_SHIELD,
    KIND_LEAP,
    KIND_ARMOR,
    KIND_SPLIT,
    KIND_HEALER,
    KIND_BLINK,
    KIND_GRAB,
    KIND_CRAWL
};

struct Gib {
    Vec3 position{};
    Vec3 velocity{};
    float life = 0.9f;
    float layer = 0;
    float size = 0.12f;
    bool alive = true;
};

struct Bullet {
    Vec3 position{};
    Vec3 velocity{};
    float life = BULLET_LIFE;
    bool alive = true;
    int damage = GUN_DAMAGE;
    bool hostile = false;
    float traveled = 0;
    bool pellet = false;
    bool bomb = false;
    bool bolt = false;
    int pierceLeft = 0;
    int remainingDamage = 0;
    Vec3 bombOrigin{};
};

struct Body {
    Vec3 feet{};
    Vec3 velocity{};
    float halfWidth = ZOMBIE_HALF_WIDTH;
    float height = ZOMBIE_HEIGHT;
    bool onGround = false;
    bool touchingWall = false;
    float stun = 0;
};

struct Zombie {
    Body body;
    Combatant combat;
    float yaw = 0;
    float attackCooldown = 0;
    float walkCycle = 0;
    float hurtFlash = 0;
    float speed = ZOMBIE_SPEED;
    float speedMul = 1.0f;
    float repathIn = 0;
    float repathEvery = 0.45f;
    float reactionIn = 0;
    float reactionEvery = 0.25f;
    float turnRate = 6.0f;
    Vec3 chaseTarget{};
    Vec3 approachOffset{};
    PathCell waypoint{};
    bool hasWaypoint = false;
    bool aware = false;
    uint32_t rng = 1;
    bool paidOut = false;
    bool gibbed = false;
    ZombieKind kind = KIND_NORMAL;
    int damage = ZOMBIE_DAMAGE;
    float scale = 1.0f;
    float spitCooldown = 0;
    float specialCooldown = 0;
    float specialWindup = 0;
    Vec3 leapTarget{};
    bool leaping = false;
    bool exploded = false;
    bool splitsOnDeath = false;
    float shieldBroken = 0;
    int bossPhase = 1;
    float bossTransition = 0;
    int wave = 1;
};

inline int bossPhaseForHealth(int health, int maxHealth) {
    if (maxHealth <= 0) return 1;
    float t = (float)health / (float)maxHealth;
    if (t > 2.0f / 3.0f) return 1;
    if (t > 1.0f / 3.0f) return 2;
    return 3;
}

inline Combatant makePlayerCombatant() { return {PLAYER_MAX_HEALTH, PLAYER_MAX_HEALTH, 0}; }
inline Combatant makeZombieCombatant() { return {ZOMBIE_MAX_HEALTH, ZOMBIE_MAX_HEALTH, 0}; }
inline bool zombieAlive(const Combatant& combat) { return combat.health > 0; }
inline int swordHitsToKill() { return (ZOMBIE_MAX_HEALTH + SWORD_DAMAGE - 1) / SWORD_DAMAGE; }

inline bool applyDamage(Combatant& target, int amount, float invulnerableTime) {
    if (target.health <= 0 || target.invulnerable > 0) return false;
    target.health = std::max(0, target.health - amount);
    target.invulnerable = invulnerableTime;
    return true;
}

inline void tickCombat(Combatant& combat, float deltaTime) {
    combat.invulnerable = std::max(0.0f, combat.invulnerable - deltaTime);
}

inline void applyKnockback(Body& body, Vec3 from, float strength) {
    Vec3 away = {body.feet.x - from.x, 0, body.feet.z - from.z};
    if (dot(away, away) < 0.0001f) away = {1, 0, 0};
    away = normalize(away);
    body.velocity.x = away.x * strength;
    body.velocity.z = away.z * strength;
    body.velocity.y = std::max(body.velocity.y, strength * 0.4f);
    body.stun = 0.25f;
}

inline bool rayHitsAabb(Vec3 origin, Vec3 direction, Vec3 min, Vec3 max, float maxDistance, float& hitDistance) {
    float tmin = 0, tmax = maxDistance;
    for (int axis = 0; axis < 3; axis++) {
        if (std::abs(direction[axis]) < 1e-8f) {
            if (origin[axis] < min[axis] || origin[axis] > max[axis]) return false;
            continue;
        }
        float inv = 1.0f / direction[axis];
        float t0 = (min[axis] - origin[axis]) * inv;
        float t1 = (max[axis] - origin[axis]) * inv;
        if (t0 > t1) std::swap(t0, t1);
        tmin = std::max(tmin, t0);
        tmax = std::min(tmax, t1);
        if (tmax < tmin) return false;
    }
    hitDistance = tmin;
    return true;
}

inline Vec3 bodyMin(const Body& body) {
    return {body.feet.x - body.halfWidth, body.feet.y, body.feet.z - body.halfWidth};
}

inline Vec3 bodyMax(const Body& body) {
    return {body.feet.x + body.halfWidth, body.feet.y + body.height, body.feet.z + body.halfWidth};
}

inline bool rayHitsBody(Vec3 origin, Vec3 direction, const Body& body, float maxDistance, float& hitDistance) {
    return rayHitsAabb(origin, direction, bodyMin(body), bodyMax(body), maxDistance, hitDistance);
}

inline bool rayHitsHead(Vec3 origin, Vec3 direction, const Zombie& zombie, float maxDistance, float& hitDistance) {
    float s = zombie.scale;
    Vec3 feet = zombie.body.feet;
    float headBottom = zombie.kind == KIND_CRAWL ? feet.y + zombie.body.height * 0.55f : feet.y + 1.20f * s;
    float headTop = zombie.kind == KIND_CRAWL ? feet.y + zombie.body.height : feet.y + 1.70f * s;
    float half = zombie.kind == KIND_CRAWL ? zombie.body.halfWidth : 0.25f * s;
    Vec3 min = {feet.x - half, headBottom, feet.z - half};
    Vec3 max = {feet.x + half, headTop, feet.z + half};
    return rayHitsAabb(origin, direction, min, max, maxDistance, hitDistance);
}

inline bool bodiesOverlap(const Body& a, Vec3 feetB, float halfB, float heightB) {
    return std::abs(a.feet.x - feetB.x) < a.halfWidth + halfB &&
           std::abs(a.feet.z - feetB.z) < a.halfWidth + halfB &&
           a.feet.y < feetB.y + heightB && feetB.y < a.feet.y + a.height;
}

inline bool inMeleeRange(const Body& a, Vec3 feetB, float halfB, float heightB) {
    float dx = a.feet.x - feetB.x, dz = a.feet.z - feetB.z;
    float reach = a.halfWidth + halfB + 0.15f;
    return dx * dx + dz * dz <= reach * reach && a.feet.y < feetB.y + heightB && feetB.y < a.feet.y + a.height;
}

inline Vec3 zombieForward(const Zombie& zombie) {
    return {std::cos(zombie.yaw), 0, std::sin(zombie.yaw)};
}

inline bool shieldBlocksShot(const Zombie& zombie, Vec3 incomingDir) {
    if (zombie.shieldBroken > 0) return false;
    if (zombie.kind != KIND_SHIELD) return false;
    Vec3 in = incomingDir;
    in.y = 0;
    if (dot(in, in) < 1e-6f) return false;
    in = normalize(in);
    return dot(zombieForward(zombie), in) < -0.35f;
}

inline int gunDamageOn(const Zombie& zombie, int baseDamage) {
    if (zombie.kind == KIND_ARMOR) return std::max(1, baseDamage / 4);
    return baseDamage;
}

// Três círculos no XZ: tronco e as duas mãos, alinhados com o yaw.
inline void zombieHull(const Zombie& zombie, Vec3 centers[3], float radii[3]) {
    Vec3 forward = zombieForward(zombie);
    Vec3 right = {-forward.z, 0, forward.x};
    centers[0] = zombie.body.feet;
    radii[0] = zombie.body.halfWidth;
    centers[1] = zombie.body.feet + forward * ZOMBIE_ARM_FORWARD + right * ZOMBIE_ARM_SIDE;
    centers[2] = zombie.body.feet + forward * ZOMBIE_ARM_FORWARD - right * ZOMBIE_ARM_SIDE;
    radii[1] = radii[2] = ZOMBIE_ARM_RADIUS;
}

inline Vec3 xzSeparation(Vec3 a, float radiusA, Vec3 b, float radiusB) {
    float dx = a.x - b.x, dz = a.z - b.z;
    float dist = std::sqrt(dx * dx + dz * dz);
    float minDist = radiusA + radiusB;
    if (dist >= minDist) return {0, 0, 0};
    if (dist < 1e-4f) {
        unsigned hash = (unsigned)(reinterpret_cast<uintptr_t>(&a) ^ (reinterpret_cast<uintptr_t>(&b) * 2654435761u));
        float angle = (hash % 628) / 100.0f;
        dx = std::cos(angle);
        dz = std::sin(angle);
        dist = 1;
    }
    float push = (minDist - dist) / dist;
    return {dx * push, 0, dz * push};
}

inline void applySeparation(Vec3& feet, float worldHalf, float height, Vec3 delta) {
    if (delta.x == 0 && delta.z == 0) return;
    Vec3 old = feet;
    feet.x += delta.x;
    feet.z += delta.z;
    if (collidesAt(feet, worldHalf, height)) feet = old;
}

inline bool verticalOverlap(float ay, float ah, float by, float bh) {
    return ay < by + bh && by < ay + ah;
}

inline void separateHulls(Zombie& zombieA, Zombie& zombieB) {
    if (!verticalOverlap(zombieA.body.feet.y, zombieA.body.height, zombieB.body.feet.y, zombieB.body.height)) return;
    Vec3 hullA[3], hullB[3];
    float radiusA[3], radiusB[3];
    zombieHull(zombieA, hullA, radiusA);
    zombieHull(zombieB, hullB, radiusB);
    Vec3 strongest{};
    float strongestSq = 0;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            Vec3 push = xzSeparation(hullA[i], radiusA[i], hullB[j], radiusB[j]);
            float lengthSq = push.x * push.x + push.z * push.z;
            if (lengthSq > strongestSq) {
                strongest = push;
                strongestSq = lengthSq;
            }
        }
    applySeparation(zombieA.body.feet, zombieA.body.halfWidth, zombieA.body.height, strongest * 0.5f);
    applySeparation(zombieB.body.feet, zombieB.body.halfWidth, zombieB.body.height, strongest * -0.5f);
}

inline void separateZombieFromPlayer(Zombie& zombie, Player& player) {
    if (!verticalOverlap(zombie.body.feet.y, zombie.body.height, player.feet.y, PLAYER_HEIGHT)) return;
    Vec3 hull[3];
    float radius[3];
    zombieHull(zombie, hull, radius);
    Vec3 strongest{};
    float strongestSq = 0;
    for (int i = 0; i < 3; i++) {
        Vec3 push = xzSeparation(hull[i], radius[i], player.feet, PLAYER_HALF_WIDTH);
        float lengthSq = push.x * push.x + push.z * push.z;
        if (lengthSq > strongestSq) {
            strongest = push;
            strongestSq = lengthSq;
        }
    }
    applySeparation(zombie.body.feet, zombie.body.halfWidth, zombie.body.height, strongest * 0.9f);
    applySeparation(player.feet, PLAYER_HALF_WIDTH, PLAYER_HEIGHT, strongest * -0.1f);
}

inline uint32_t zombieRng(Zombie& zombie) {
    zombie.rng = zombie.rng * 1664525u + 1013904223u;
    return zombie.rng;
}

inline float zombieUnit(Zombie& zombie) { return (zombieRng(zombie) & 0xFFFF) / 65535.0f; }

inline int coinsForKill(Zombie& zombie) {
    if (zombie.paidOut || zombieAlive(zombie.combat)) return 0;
    zombie.paidOut = true;
    if (zombie.kind == KIND_BOSS) return 8 + (int)(zombieRng(zombie) % 5);
    if (zombie.kind == KIND_BRUTE) return 3 + (int)(zombieRng(zombie) % 3);
    return 1 + (int)(zombieRng(zombie) % 3);
}

inline void dressZombie(Zombie& zombie, ZombieKind kind, int waveHealth, float waveSpeed) {
    zombie.kind = kind;
    zombie.damage = ZOMBIE_DAMAGE;
    float scale = 1.0f, healthMul = 1.0f, speedMul = 1.0f;
    float half = ZOMBIE_HALF_WIDTH;
    switch (kind) {
        case KIND_RUNNER:
            scale = 0.82f;
            healthMul = 0.7f;
            speedMul = 1.55f;
            zombie.damage = 4;
            half = 0.24f;
            break;
        case KIND_BRUTE:
            scale = 1.28f;
            healthMul = 2.1f;
            speedMul = 0.62f;
            zombie.damage = 8;
            half = 0.42f;
            break;
        case KIND_SPITTER:
            scale = 0.95f;
            healthMul = 0.85f;
            speedMul = 0.88f;
            zombie.damage = 3;
            break;
        case KIND_BOSS:
            scale = 1.45f;
            healthMul = 4.5f;
            speedMul = 0.7f;
            zombie.damage = 10;
            half = 0.48f;
            break;
        case KIND_BOMB:
            scale = 0.78f;
            healthMul = 0.55f;
            speedMul = 1.65f;
            zombie.damage = 8;
            half = 0.22f;
            break;
        case KIND_SHIELD:
            scale = 1.05f;
            healthMul = 1.15f;
            speedMul = 0.9f;
            break;
        case KIND_LEAP:
            scale = 1.12f;
            healthMul = 1.0f;
            speedMul = 0.85f;
            break;
        case KIND_ARMOR:
            scale = 1.22f;
            healthMul = 1.8f;
            speedMul = 0.58f;
            zombie.damage = 7;
            half = 0.38f;
            break;
        case KIND_SPLIT:
            scale = 1.0f;
            healthMul = 0.9f;
            zombie.splitsOnDeath = true;
            break;
        case KIND_HEALER:
            scale = 0.88f;
            healthMul = 0.6f;
            speedMul = 0.7f;
            zombie.damage = 3;
            break;
        case KIND_BLINK:
            scale = 0.95f;
            healthMul = 0.9f;
            speedMul = 1.05f;
            break;
        case KIND_GRAB:
            scale = 1.08f;
            healthMul = 1.1f;
            speedMul = 0.8f;
            break;
        case KIND_CRAWL:
            scale = 0.7f;
            healthMul = 0.5f;
            speedMul = 1.35f;
            half = 0.28f;
            break;
        default:
            break;
    }
    zombie.scale = scale;
    zombie.body.halfWidth = half;
    zombie.body.height = kind == KIND_CRAWL ? 0.52f : std::min(2.15f, ZOMBIE_HEIGHT * scale);
    zombie.combat.maxHealth = zombie.combat.health = std::max(1, (int)(waveHealth * healthMul));
    zombie.speed = std::min(ZOMBIE_SPEED_MAX, waveSpeed * zombie.speedMul * speedMul);
}

inline int kindDebutWave(ZombieKind kind) {
    switch (kind) {
        case KIND_BOMB: return 2;
        case KIND_SHIELD: return 3;
        case KIND_LEAP: return 4;
        case KIND_ARMOR: return 6;
        case KIND_SPLIT: return 7;
        case KIND_HEALER: return 8;
        case KIND_BLINK: return 9;
        case KIND_GRAB: return 11;
        case KIND_CRAWL: return 12;
        default: return 1;
    }
}

inline bool kindUnlocked(ZombieKind kind, int wave) { return wave >= kindDebutWave(kind); }

inline ZombieKind featuredKind(int wave) {
    if (wave <= 0 || wave % 5 == 0) return KIND_NORMAL;
    static const ZombieKind order[] = {KIND_BOMB, KIND_SHIELD, KIND_LEAP, KIND_ARMOR, KIND_SPLIT,
                                       KIND_HEALER, KIND_BLINK, KIND_GRAB, KIND_CRAWL};
    ZombieKind best = KIND_NORMAL;
    int bestDebut = 0;
    for (ZombieKind kind : order) {
        int debut = kindDebutWave(kind);
        if (debut <= wave && debut >= bestDebut) {
            best = kind;
            bestDebut = debut;
        }
    }
    return best;
}

inline ZombieKind waveZombieKind(int wave, int index, int count) {
    if (wave > 0 && wave % 5 == 0 && index == count - 1) return KIND_BOSS;
    if (wave < 2) return KIND_NORMAL;
    ZombieKind featured = featuredKind(wave);
    int pct = (featured != KIND_NORMAL && kindDebutWave(featured) == wave) ? 20 : 12;
    int quota = std::max(1, count * pct / 100);
    if (featured != KIND_NORMAL && index < quota) return featured;
    int slot = index % 10;
    if (wave >= 3 && slot == 3) return KIND_SPITTER;
    if (slot == 1 || slot == 6) return KIND_RUNNER;
    if (wave >= 2 && slot == 8) return KIND_BRUTE;
    if (wave >= 4 && slot == 4 && kindUnlocked(KIND_LEAP, wave)) return KIND_LEAP;
    if (wave >= 3 && slot == 5 && kindUnlocked(KIND_SHIELD, wave)) return KIND_SHIELD;
    if (wave >= 6 && slot == 7 && kindUnlocked(KIND_ARMOR, wave)) return KIND_ARMOR;
    if (wave >= 7 && slot == 9 && kindUnlocked(KIND_SPLIT, wave)) return KIND_SPLIT;
    if (wave >= 8 && slot == 0 && kindUnlocked(KIND_HEALER, wave)) return KIND_HEALER;
    if (wave >= 9 && slot == 2 && kindUnlocked(KIND_BLINK, wave)) return KIND_BLINK;
    if (wave >= 11 && slot == 4 && kindUnlocked(KIND_GRAB, wave)) return KIND_GRAB;
    if (wave >= 12 && slot == 7 && kindUnlocked(KIND_CRAWL, wave)) return KIND_CRAWL;
    return KIND_NORMAL;
}

inline void spawnGibs(std::vector<Gib>& gibs, const Zombie& zombie) {
    uint32_t rng = zombie.rng;
    Vec3 origin = zombie.body.feet + Vec3{0, zombie.body.height * 0.55f, 0};
    float layers[] = {(float)TEX_ZOMBIE_SKIN, (float)TEX_ZOMBIE_SHIRT, (float)TEX_ZOMBIE_PANTS, (float)TEX_ZOMBIE_FACE};
    int count = zombie.kind == KIND_BOSS ? 10 : 6;
    for (int i = 0; i < count; i++) {
        rng = rng * 1664525u + 1013904223u;
        float nx = ((rng >> 8) & 255) / 255.0f - 0.5f;
        float ny = 0.4f + ((rng >> 16) & 255) / 400.0f;
        float nz = ((rng >> 24) & 255) / 255.0f - 0.5f;
        Gib gib;
        gib.position = origin;
        gib.velocity = {nx * 7.0f, ny * 8.0f, nz * 7.0f};
        gib.life = 0.7f + ((rng >> 4) & 255) / 800.0f;
        gib.layer = layers[i % 4];
        gib.size = 0.08f + zombie.scale * 0.06f;
        gibs.push_back(gib);
    }
}

inline void updateGibs(std::vector<Gib>& gibs, float deltaTime) {
    for (Gib& gib : gibs) {
        if (!gib.alive) continue;
        gib.life -= deltaTime;
        gib.velocity.y -= GRAVITY * deltaTime;
        gib.position = gib.position + gib.velocity * deltaTime;
        if (gib.position.y < 1.05f) {
            gib.position.y = 1.05f;
            gib.velocity = gib.velocity * 0.3f;
            gib.velocity.y = 0;
        }
        if (gib.life <= 0) gib.alive = false;
    }
    gibs.erase(std::remove_if(gibs.begin(), gibs.end(), [](const Gib& g) { return !g.alive; }), gibs.end());
}

inline Zombie spawnZombie(Vec3 feet, ZombieKind kind = KIND_NORMAL) {
    static uint32_t serial = 1;
    Zombie zombie;
    zombie.body.feet = feet;
    zombie.body.halfWidth = ZOMBIE_HALF_WIDTH;
    zombie.body.height = ZOMBIE_HEIGHT;
    zombie.combat = makeZombieCombatant();
    zombie.rng = (uint32_t)(feet.x * 97 + feet.z * 57) * 374761393u + serial++ * 668265263u;
    if (zombie.rng == 0) zombie.rng = 1;
    zombie.speedMul = 0.8f + zombieUnit(zombie) * 0.45f;
    zombie.speed = ZOMBIE_SPEED * zombie.speedMul;
    zombie.repathEvery = 0.32f + zombieUnit(zombie) * 0.7f;
    zombie.repathIn = zombieUnit(zombie) * zombie.repathEvery;
    zombie.reactionEvery = 0.14f + zombieUnit(zombie) * 0.45f;
    zombie.reactionIn = 0.08f + zombieUnit(zombie) * 0.7f;
    zombie.turnRate = 3.5f + zombieUnit(zombie) * 5.0f;
    zombie.approachOffset = {(zombieUnit(zombie) - 0.5f) * 3.4f, 0, (zombieUnit(zombie) - 0.5f) * 3.4f};
    zombie.chaseTarget = feet;
    dressZombie(zombie, kind, ZOMBIE_MAX_HEALTH, ZOMBIE_SPEED);
    return zombie;
}

constexpr float BOMB_RADIUS = 2.0f;
constexpr float LEAP_COOLDOWN = 3.2f;
constexpr float LEAP_SPEED = 14.0f;
constexpr float BLINK_COOLDOWN = 3.0f;
constexpr float BLINK_RANGE = 6.0f;
constexpr float GRAB_STUN = 1.0f;
constexpr float GRAB_COOLDOWN = 4.0f;
constexpr float HEAL_EVERY = 1.1f;
constexpr int HEAL_AMOUNT_ALLY = 3;
constexpr int SPLITLING_CAP = 8;

inline void clampFeetInsideArena(Vec3& feet) {
    float minC = (float)WALL_MIN + 1.4f;
    float maxC = (float)WALL_MAX - 0.4f;
    feet.x = std::clamp(feet.x, minC, maxC);
    feet.z = std::clamp(feet.z, minC, maxC);
}

inline bool bombShouldExplode(const Zombie& zombie, Vec3 playerFeet) {
    if (zombie.kind != KIND_BOMB || !zombieAlive(zombie.combat) || zombie.exploded) return false;
    float dx = zombie.body.feet.x - playerFeet.x, dz = zombie.body.feet.z - playerFeet.z;
    return dx * dx + dz * dz <= BOMB_RADIUS * BOMB_RADIUS;
}

inline void explodeBomb(Zombie& zombie, Player* player, Zombie* zombies, int zombieCount) {
    if (zombie.exploded || !zombieAlive(zombie.combat)) return;
    zombie.exploded = true;
    zombie.combat.health = 0;
    auto inRadius = [&](Vec3 feet) {
        float dx = feet.x - zombie.body.feet.x, dz = feet.z - zombie.body.feet.z;
        return dx * dx + dz * dz <= BOMB_RADIUS * BOMB_RADIUS;
    };
    if (player && inRadius(player->feet))
        applyDamage(player->combat, (int)(ZOMBIE_DAMAGE * 1.5f), HIT_INVULNERABLE);
    if (!zombies) return;
    for (int i = 0; i < zombieCount; i++) {
        if (&zombies[i] == &zombie || !zombieAlive(zombies[i].combat)) continue;
        if (inRadius(zombies[i].body.feet)) applyDamage(zombies[i].combat, SWORD_DAMAGE, HIT_INVULNERABLE);
    }
}

inline bool bossLeapActive(const Zombie& zombie) {
    return zombie.kind == KIND_BOSS && zombie.bossPhase == 2 && zombie.bossTransition == 0;
}

inline Vec3 yawOffsetDir(Vec3 dir, float yaw) {
    float c = std::cos(yaw), s = std::sin(yaw);
    return normalize({dir.x * c - dir.z * s, dir.y, dir.x * s + dir.z * c});
}

inline void tickLeap(Zombie& zombie, Vec3 playerFeet, float deltaTime) {
    bool leapKind = zombie.kind == KIND_LEAP || bossLeapActive(zombie);
    if (!leapKind || !zombieAlive(zombie.combat)) return;
    zombie.specialCooldown = std::max(0.0f, zombie.specialCooldown - deltaTime);
    if (!zombie.leaping) {
        if (zombie.specialCooldown > 0) return;
        zombie.leaping = true;
        zombie.leapTarget = playerFeet;
        zombie.specialWindup = 0.7f;
        zombie.body.velocity.y = 6.0f;
        return;
    }
    zombie.specialWindup -= deltaTime;
    float dx = zombie.leapTarget.x - zombie.body.feet.x, dz = zombie.leapTarget.z - zombie.body.feet.z;
    float dist = std::sqrt(dx * dx + dz * dz);
    if (dist > 0.05f) {
        float step = std::min(dist, LEAP_SPEED * deltaTime);
        zombie.body.feet.x += dx / dist * step;
        zombie.body.feet.z += dz / dist * step;
        clampFeetInsideArena(zombie.body.feet);
    }
    if (dist < 0.4f || zombie.specialWindup <= 0) {
        zombie.leaping = false;
        zombie.specialCooldown = LEAP_COOLDOWN;
    }
}

inline void tickBlink(Zombie& zombie, const Player& player, float deltaTime) {
    if (zombie.kind != KIND_BLINK || !zombieAlive(zombie.combat)) return;
    zombie.specialCooldown = std::max(0.0f, zombie.specialCooldown - deltaTime);
    if (zombie.specialCooldown > 0) return;
    Vec3 toPlayer = {player.feet.x - zombie.body.feet.x, 0, player.feet.z - zombie.body.feet.z};
    Vec3 flank = {-toPlayer.z, 0, toPlayer.x};
    if (dot(flank, flank) < 0.01f) flank = {1, 0, 0};
    flank = normalize(flank) * BLINK_RANGE;
    Vec3 dest = player.feet + flank;
    dest.y = zombie.body.feet.y;
    clampFeetInsideArena(dest);
    if (isSolid(blockAt((int)dest.x, (int)dest.y, (int)dest.z))) {
        dest = player.feet - flank;
        dest.y = zombie.body.feet.y;
        clampFeetInsideArena(dest);
    }
    zombie.body.feet.x = dest.x;
    zombie.body.feet.z = dest.z;
    clampFeetInsideArena(zombie.body.feet);
    zombie.specialCooldown = BLINK_COOLDOWN;
}

inline void tickGrab(Zombie& zombie, Player& player, float deltaTime) {
    if (zombie.kind != KIND_GRAB || !zombieAlive(zombie.combat)) return;
    zombie.specialCooldown = std::max(0.0f, zombie.specialCooldown - deltaTime);
    if (zombie.hurtFlash > 0 && player.stun > 0) player.stun = 0;
    if (zombie.specialCooldown > 0) return;
    if (!inMeleeRange(zombie.body, player.feet, PLAYER_HALF_WIDTH, PLAYER_HEIGHT)) return;
    player.stun = GRAB_STUN;
    zombie.specialCooldown = GRAB_COOLDOWN;
}

inline void tickHealer(Zombie& healer, Zombie* zombies, int count, float deltaTime) {
    if (healer.kind != KIND_HEALER || !zombieAlive(healer.combat) || !zombies) return;
    healer.specialCooldown = std::max(0.0f, healer.specialCooldown - deltaTime);
    if (healer.specialCooldown > 0) return;
    healer.specialCooldown = HEAL_EVERY;
    for (int i = 0; i < count; i++) {
        if (&zombies[i] == &healer || !zombieAlive(zombies[i].combat)) continue;
        float dx = zombies[i].body.feet.x - healer.body.feet.x;
        float dz = zombies[i].body.feet.z - healer.body.feet.z;
        if (dx * dx + dz * dz > 3.2f * 3.2f) continue;
        zombies[i].combat.health = std::min(zombies[i].combat.maxHealth, zombies[i].combat.health + HEAL_AMOUNT_ALLY);
    }
}

inline int livingCrawls(const std::vector<Zombie>& pack) {
    int n = 0;
    for (const Zombie& z : pack)
        if (z.kind == KIND_CRAWL && zombieAlive(z.combat)) n++;
    return n;
}

inline void spawnSplitlings(std::vector<Zombie>& pack, const Zombie& dead) {
    if (!dead.splitsOnDeath || zombieAlive(dead.combat)) return;
    if (livingCrawls(pack) >= SPLITLING_CAP) return;
    for (int side : {-1, 1}) {
        if (livingCrawls(pack) >= SPLITLING_CAP) break;
        Vec3 feet = dead.body.feet;
        feet.x += side * 0.4f;
        clampFeetInsideArena(feet);
        Zombie child = spawnZombie(feet, KIND_CRAWL);
        dressZombie(child, KIND_CRAWL, std::max(8, dead.combat.maxHealth / 2), dead.speed);
        child.splitsOnDeath = false;
        pack.push_back(child);
    }
}

constexpr float BOSS_TRANSITION = 1.5f;
constexpr int BOSS_ADDS = 3;
constexpr int BOSS_ADD_CAP = 10;

inline int livingBesidesBoss(const std::vector<Zombie>& pack) {
    int n = 0;
    for (const Zombie& z : pack)
        if (z.kind != KIND_BOSS && zombieAlive(z.combat)) n++;
    return n;
}

inline void spawnBossAdds(std::vector<Zombie>& pack, const Zombie& boss, int wave, int n) {
    int room = BOSS_ADD_CAP - livingBesidesBoss(pack);
    if (room < 0) room = 0;
    if (n > room) n = room;
    int count = 5 + wave * 3;
    int health = ZOMBIE_MAX_HEALTH + 8 + (wave - 1) * 8;
    float speed = ZOMBIE_SPEED + 0.5f + (wave - 1) * 0.32f;
    for (int i = 0; i < n; i++) {
        ZombieKind kind = waveZombieKind(wave, i, count);
        if (kind == KIND_BOSS || kindDebutWave(kind) > wave) kind = KIND_NORMAL;
        Vec3 feet = boss.body.feet;
        feet.x += (float)(i - 1) * 1.2f;
        clampFeetInsideArena(feet);
        Zombie child = spawnZombie(feet, kind);
        dressZombie(child, kind, health, speed);
        child.wave = wave;
        pack.push_back(child);
    }
}

inline void maybeStartBossTransition(Zombie& boss, std::vector<Zombie>* pack) {
    if (boss.kind != KIND_BOSS || !zombieAlive(boss.combat) || boss.bossTransition > 0) return;
    int want = bossPhaseForHealth(boss.combat.health, boss.combat.maxHealth);
    if (want <= boss.bossPhase) return;
    boss.bossTransition = BOSS_TRANSITION;
    boss.combat.invulnerable = std::max(boss.combat.invulnerable, BOSS_TRANSITION);
    boss.leaping = false;
    if (pack) spawnBossAdds(*pack, boss, boss.wave, BOSS_ADDS);
}

inline void integrateBody(Body& body, Vec3 wish, float speed, bool wantJump, float deltaTime) {
    body.stun = std::max(0.0f, body.stun - deltaTime);
    bool inWater = anyBlockInBody(body.feet, body.halfWidth, body.height,
                                  [](int x, int y, int z) { return blockAt(x, y, z) == WATER; });
    if (body.stun == 0) {
        float waterScale = inWater ? 0.6f : 1.0f;
        body.velocity.x = wish.x * speed * waterScale;
        body.velocity.z = wish.z * speed * waterScale;
    }
    if (inWater) {
        body.velocity.y = std::max(body.velocity.y - 10.0f * deltaTime, -3.0f);
        if (wantJump) body.velocity.y = body.touchingWall ? JUMP_SPEED : 3.5f;
    } else {
        body.velocity.y = std::max(body.velocity.y - GRAVITY * deltaTime, -50.0f);
        if (wantJump && body.onGround) body.velocity.y = JUMP_SPEED;
    }

    const Vec3& v = body.velocity;
    float fastest = std::max({std::abs(v.x), std::abs(v.y), std::abs(v.z)});
    int steps = std::max(1, (int)std::ceil(fastest * deltaTime / 0.4f));
    float stepTime = deltaTime / steps;
    body.onGround = false;
    body.touchingWall = false;
    for (int s = 0; s < steps; s++)
        for (int axis = 0; axis < 3; axis++) {
            float delta = body.velocity[axis] * stepTime;
            if (!moveAxis(body.feet, body.velocity, body.halfWidth, body.height, axis, delta)) continue;
            if (axis == 1 && delta < 0) body.onGround = true;
            if (axis != 1) body.touchingWall = true;
        }
}

inline PathCell cellOf(Vec3 feet) {
    return {(int)std::floor(feet.x), (int)std::floor(feet.y + 0.001f), (int)std::floor(feet.z)};
}

inline void updateZombie(Zombie& zombie, Player& player, float deltaTime, std::vector<Bullet>* spits = nullptr,
                         std::vector<Zombie>* pack = nullptr) {
    zombie.shieldBroken = std::max(0.0f, zombie.shieldBroken - deltaTime);
    tickCombat(zombie.combat, deltaTime);
    if (zombie.kind == KIND_BOSS && pack) maybeStartBossTransition(zombie, pack);
    if (zombie.kind == KIND_BOSS && zombie.bossTransition > 0) {
        zombie.bossTransition = std::max(0.0f, zombie.bossTransition - deltaTime);
        if (zombie.bossTransition == 0)
            zombie.bossPhase = bossPhaseForHealth(zombie.combat.health, zombie.combat.maxHealth);
    }
    zombie.attackCooldown = std::max(0.0f, zombie.attackCooldown - deltaTime);
    zombie.hurtFlash = std::max(0.0f, zombie.hurtFlash - deltaTime);
    zombie.spitCooldown = std::max(0.0f, zombie.spitCooldown - deltaTime);
    if (!zombieAlive(zombie.combat)) return;
    if (zombie.kind == KIND_BOSS && zombie.bossTransition > 0) {
        integrateBody(zombie.body, {0, 0, 0}, 0, false, deltaTime);
        return;
    }

    zombie.reactionIn -= deltaTime;
    if (zombie.reactionIn <= 0) {
        zombie.reactionIn = zombie.reactionEvery * (0.75f + zombieUnit(zombie) * 0.5f);
        zombie.chaseTarget = player.feet + zombie.approachOffset;
        zombie.aware = true;
    }

    Vec3 toChase = {zombie.chaseTarget.x - zombie.body.feet.x, 0, zombie.chaseTarget.z - zombie.body.feet.z};
    float distanceSq = toChase.x * toChase.x + toChase.z * toChase.z;
    zombie.repathIn -= deltaTime;
    PathCell here = cellOf(zombie.body.feet);
    PathCell goal = cellOf(zombie.chaseTarget);
    if (zombie.hasWaypoint) {
        float wx = zombie.waypoint.x + 0.5f - zombie.body.feet.x;
        float wz = zombie.waypoint.z + 0.5f - zombie.body.feet.z;
        if (wx * wx + wz * wz < 0.16f) zombie.repathIn = 0;
    }
    if (zombie.body.touchingWall)
        zombie.repathIn = std::min(zombie.repathIn, 0.08f + zombieUnit(zombie) * 0.22f);

    bool close = distanceSq < 2.4f * 2.4f;
    if (zombie.aware && !close && zombie.repathIn <= 0) {
        zombie.repathIn = zombie.repathEvery * (0.7f + zombieUnit(zombie) * 0.6f);
        PathCell next{};
        zombie.hasWaypoint = findZombieStep(here, goal, next);
        zombie.waypoint = next;
    }
    if (close) zombie.hasWaypoint = false;

    Vec3 wish{0, 0, 0};
    if (!zombie.aware) {
        wish = {0, 0, 0};
    } else if (zombie.hasWaypoint) {
        wish = {zombie.waypoint.x + 0.5f - zombie.body.feet.x, 0, zombie.waypoint.z + 0.5f - zombie.body.feet.z};
    } else if (distanceSq > 0.04f) {
        wish = toChase;
    }
    float toPx = player.feet.x - zombie.body.feet.x, toPz = player.feet.z - zombie.body.feet.z;
    float playerDist = std::sqrt(toPx * toPx + toPz * toPz);
    bool bossFan = zombie.kind == KIND_BOSS && zombie.bossPhase == 3 && zombie.bossTransition == 0;
    bool spitRange =
        (zombie.kind == KIND_SPITTER || bossFan) && zombie.aware && playerDist > 4.2f && playerDist < 15.0f;
    if (spitRange && playerDist < 10.5f) wish = {0, 0, 0};
    Vec3 face = wish;
    if (spitRange) face = {player.feet.x - zombie.body.feet.x, 0, player.feet.z - zombie.body.feet.z};
    if (dot(face, face) > 0.0001f) {
        face = normalize(face);
        float targetYaw = std::atan2(face.z, face.x);
        float deltaYaw = targetYaw - zombie.yaw;
        for (int wrap = 0; wrap < 8 && deltaYaw > (float)M_PI; wrap++) deltaYaw -= 2.0f * (float)M_PI;
        for (int wrap = 0; wrap < 8 && deltaYaw < -(float)M_PI; wrap++) deltaYaw += 2.0f * (float)M_PI;
        float maxTurn = zombie.turnRate * deltaTime;
        if (deltaYaw > maxTurn) deltaYaw = maxTurn;
        if (deltaYaw < -maxTurn) deltaYaw = -maxTurn;
        zombie.yaw += deltaYaw;
        if (dot(wish, wish) > 0.0001f) wish = {std::cos(zombie.yaw), 0, std::sin(zombie.yaw)};
        else wish = {0, 0, 0};
    }
    if (spitRange && zombie.spitCooldown == 0 && spits) {
        zombie.spitCooldown = 1.25f + zombieUnit(zombie) * 0.5f;
        Vec3 origin = zombie.body.feet + Vec3{0, zombie.body.height * 0.72f, 0};
        Vec3 toEye = player.eye() - origin;
        Vec3 dir = normalize(toEye);
        if (bossFan) {
            for (float yaw : {-0.25f, 0.0f, 0.25f}) {
                Vec3 d = yawOffsetDir(dir, yaw);
                spits->push_back({origin + d * 0.3f, d * SPIT_SPEED, 2.4f, true, zombie.damage, true});
            }
        } else {
            spits->push_back({origin + dir * 0.3f, dir * SPIT_SPEED, 2.4f, true, zombie.damage, true});
        }
    }

    bool wantJump = zombie.body.touchingWall ||
                    (zombie.hasWaypoint && zombie.waypoint.y > here.y);
    if (zombie.kind == KIND_LEAP || bossLeapActive(zombie)) tickLeap(zombie, player.feet, deltaTime);
    if (zombie.leaping) wish = {0, 0, 0};
    zombie.walkCycle += deltaTime * (dot(wish, wish) > 0.01f ? 8.0f : 0.0f);
    float useSpeed = zombie.speed * (zombie.kind == KIND_BOSS && zombie.bossPhase == 3 ? 1.25f : 1.0f);
    if (useSpeed > ZOMBIE_SPEED_MAX) useSpeed = ZOMBIE_SPEED_MAX;
    if (!zombie.leaping) integrateBody(zombie.body, wish, useSpeed, wantJump, deltaTime);

    if (zombie.kind == KIND_BOMB && bombShouldExplode(zombie, player.feet)) {
        if (pack) explodeBomb(zombie, &player, pack->data(), (int)pack->size());
        else explodeBomb(zombie, &player, &zombie, 1);
    }
    if (zombie.kind == KIND_BLINK) tickBlink(zombie, player, deltaTime);
    if (zombie.kind == KIND_GRAB) tickGrab(zombie, player, deltaTime);
    if (zombie.kind == KIND_HEALER && pack) tickHealer(zombie, pack->data(), (int)pack->size(), deltaTime);

    bool closeEnough = inMeleeRange(zombie.body, player.feet, PLAYER_HALF_WIDTH, PLAYER_HEIGHT);
    if (closeEnough && zombie.attackCooldown == 0 && applyDamage(player.combat, zombie.damage, HIT_INVULNERABLE)) {
        zombie.attackCooldown = ZOMBIE_ATTACK_COOLDOWN;
        Body playerBody{player.feet, player.velocity, PLAYER_HALF_WIDTH, PLAYER_HEIGHT, player.onGround, player.touchingWall, player.stun};
        float knock = ZOMBIE_KNOCKBACK * (zombie.kind == KIND_BOSS || zombie.kind == KIND_BRUTE ? 1.35f : 1.0f);
        applyKnockback(playerBody, zombie.body.feet, knock);
        player.velocity = playerBody.velocity;
        player.stun = playerBody.stun;
    }
}

inline void resolveCrowd(std::vector<Zombie>& zombies, Player& player) {
    for (int iteration = 0; iteration < 8; iteration++) {
        for (size_t i = 0; i < zombies.size(); i++) {
            if (!zombieAlive(zombies[i].combat)) continue;
            for (size_t j = i + 1; j < zombies.size(); j++) {
                if (!zombieAlive(zombies[j].combat)) continue;
                separateHulls(zombies[i], zombies[j]);
            }
        }
        for (Zombie& zombie : zombies) {
            if (!zombieAlive(zombie.combat)) continue;
            separateZombieFromPlayer(zombie, player);
        }
    }
}

inline int closestZombieHit(Vec3 origin, Vec3 direction, Zombie* zombies, int zombieCount, float reach, float& hitDistance) {
    int bestIndex = -1;
    hitDistance = reach;
    for (int i = 0; i < zombieCount; i++) {
        if (!zombieAlive(zombies[i].combat)) continue;
        float distance = 0;
        if (!rayHitsBody(origin, direction, zombies[i].body, reach, distance) || distance >= hitDistance) continue;
        hitDistance = distance;
        bestIndex = i;
    }
    return bestIndex;
}

struct AttackResult {
    bool hit = false;
    int zombieIndex = -1;
};

inline AttackResult tryMeleeAttack(Vec3 origin, Vec3 direction, Zombie* zombies, int zombieCount,
                                   bool holdingSword, float& cooldown, int damage = -1, float cooldownTime = -1.0f,
                                   float knockback = -1.0f) {
    AttackResult result;
    if (cooldown > 0) return result;
    cooldown = cooldownTime > 0 ? cooldownTime : (holdingSword ? SWORD_COOLDOWN : FIST_COOLDOWN);
    float reach = holdingSword ? SWORD_REACH : FIST_REACH;
    if (damage < 0) damage = holdingSword ? SWORD_DAMAGE : FIST_DAMAGE;
    if (knockback < 0) knockback = holdingSword ? SWORD_KNOCKBACK : SWORD_KNOCKBACK * 0.4f;
    float best = reach;
    int bestIndex = -1;
    for (int i = 0; i < zombieCount; i++) {
        if (!zombieAlive(zombies[i].combat)) continue;
        float distance = 0;
        if (!rayHitsBody(origin, direction, zombies[i].body, reach, distance) || distance >= best) continue;
        best = distance;
        bestIndex = i;
    }
    if (bestIndex < 0) return result;
    if (applyDamage(zombies[bestIndex].combat, damage, HIT_INVULNERABLE)) {
        applyKnockback(zombies[bestIndex].body, origin, knockback);
        zombies[bestIndex].hurtFlash = 0.15f;
        result.hit = true;
        result.zombieIndex = bestIndex;
    }
    return result;
}

inline int coinsFromAttack(AttackResult result, Zombie* zombies) {
    if (result.zombieIndex < 0) return 0;
    return coinsForKill(zombies[result.zombieIndex]);
}

inline void explodePlayerBomb(Vec3 at, Player* player, Zombie* zombies, int zombieCount) {
    auto inRadius = [&](Vec3 feet) {
        float dx = feet.x - at.x, dz = feet.z - at.z;
        return dx * dx + dz * dz <= BOMB_RADIUS * BOMB_RADIUS;
    };
    if (player && inRadius(player->feet))
        applyDamage(player->combat, (int)(ZOMBIE_DAMAGE * 1.5f), HIT_INVULNERABLE);
    if (!zombies) return;
    float knock = (player && player->perkKnock) ? SWORD_KNOCKBACK * 1.45f : SWORD_KNOCKBACK;
    for (int i = 0; i < zombieCount; i++) {
        if (!zombieAlive(zombies[i].combat) || !inRadius(zombies[i].body.feet)) continue;
        applyDamage(zombies[i].combat, SWORD_DAMAGE, HIT_INVULNERABLE);
        applyKnockback(zombies[i].body, at, knock);
        zombies[i].hurtFlash = 0.15f;
    }
}

inline Bullet makeBullet(Vec3 origin, Vec3 direction, int damage = GUN_DAMAGE) {
    Vec3 dir = normalize(direction);
    return {origin + dir * 0.35f, dir * BULLET_SPEED, BULLET_LIFE, true, damage};
}

inline bool fireGun(Vec3 origin, Vec3 direction, float& cooldown, std::vector<Bullet>& bullets,
                    float cooldownTime = GUN_COOLDOWN, int damage = GUN_DAMAGE, int* ammo = nullptr) {
    if (cooldown > 0) return false;
    if (ammo && *ammo <= 0) return false;
    cooldown = cooldownTime;
    if (ammo) (*ammo)--;
    bullets.push_back(makeBullet(origin, direction, damage));
    return true;
}

inline int updateBullets(std::vector<Bullet>& bullets, Zombie* zombies, int zombieCount, float deltaTime,
                         int* hits = nullptr, Player* player = nullptr) {
    int coins = 0;
    for (Bullet& bullet : bullets) {
        if (!bullet.alive) continue;
        bullet.life -= deltaTime;
        if (bullet.life <= 0) {
            if (bullet.bomb) explodePlayerBomb(bullet.position, player, zombies, zombieCount);
            bullet.alive = false;
            continue;
        }
        if (bullet.bomb) bullet.velocity.y -= GRAVITY * deltaTime;
        float speed = std::sqrt(dot(bullet.velocity, bullet.velocity));
        if (speed < 0.01f) {
            if (bullet.bomb) explodePlayerBomb(bullet.position, player, zombies, zombieCount);
            bullet.alive = false;
            continue;
        }
        float step = speed * deltaTime;
        Vec3 direction = bullet.velocity * (1.0f / speed);
        float dx = bullet.position.x - bullet.bombOrigin.x;
        float dz = bullet.position.z - bullet.bombOrigin.z;
        if (bullet.bomb && dx * dx + dz * dz >= PLAYER_BOMB_RANGE * PLAYER_BOMB_RANGE) {
            explodePlayerBomb(bullet.position, player, zombies, zombieCount);
            bullet.alive = false;
            continue;
        }
        RayHit wall;
        bool wallHit = raycast(bullet.position, direction, step, wall);
        if (bullet.bomb) {
            float zombieDistance = step;
            int zombieIndex = closestZombieHit(bullet.position, direction, zombies, zombieCount, step, zombieDistance);
            bool boom = wallHit;
            if (zombieIndex >= 0 && (!wallHit || zombieDistance <= wall.distance)) boom = true;
            Vec3 at = bullet.position;
            if (wallHit) at = bullet.position + direction * wall.distance;
            else if (zombieIndex >= 0) at = bullet.position + direction * zombieDistance;
            if (boom) {
                explodePlayerBomb(at, player, zombies, zombieCount);
                bullet.alive = false;
                continue;
            }
            bullet.position = bullet.position + direction * step;
            continue;
        }
        if (bullet.hostile && player) {
            Body box{player->feet, player->velocity, PLAYER_HALF_WIDTH, PLAYER_HEIGHT};
            float hitDistance = 0;
            bool hitPlayer = rayHitsBody(bullet.position, direction, box, step, hitDistance);
            if (hitPlayer && (!wallHit || hitDistance <= wall.distance)) {
                if (applyDamage(player->combat, bullet.damage, HIT_INVULNERABLE)) {
                    applyKnockback(box, bullet.position, ZOMBIE_KNOCKBACK * 0.6f);
                    player->velocity = box.velocity;
                    player->stun = box.stun;
                }
                bullet.alive = false;
                continue;
            }
        } else if (bullet.bolt) {
            Vec3 pos = bullet.position;
            float remain = step;
            bool stopped = false;
            while (remain > 0.001f && bullet.pierceLeft > 0 && bullet.remainingDamage > 0) {
                float zombieDistance = remain;
                int zombieIndex = closestZombieHit(pos, direction, zombies, zombieCount, remain, zombieDistance);
                RayHit wallHitBolt;
                bool hitBoltWall = raycast(pos, direction, remain, wallHitBolt);
                if (zombieIndex < 0 || (hitBoltWall && wallHitBolt.distance < zombieDistance)) {
                    if (hitBoltWall) {
                        bullet.alive = false;
                        stopped = true;
                    } else {
                        pos = pos + direction * remain;
                        bullet.traveled += remain;
                        remain = 0;
                    }
                    break;
                }
                if (shieldBlocksShot(zombies[zombieIndex], direction)) {
                    bullet.alive = false;
                    stopped = true;
                    break;
                }
                int hp = zombies[zombieIndex].combat.health;
                int dmg = gunDamageOn(zombies[zombieIndex], bullet.remainingDamage);
                if (applyDamage(zombies[zombieIndex].combat, dmg, GUN_HIT_INVULNERABLE)) {
                    applyKnockback(zombies[zombieIndex].body, pos, GUN_KNOCKBACK);
                    zombies[zombieIndex].hurtFlash = 0.12f;
                    if (hits) (*hits)++;
                }
                coins += coinsForKill(zombies[zombieIndex]);
                bool killed = !zombieAlive(zombies[zombieIndex].combat);
                bullet.remainingDamage = killed ? bullet.remainingDamage - hp : 0;
                bullet.pierceLeft--;
                pos = pos + direction * (zombieDistance + 0.05f);
                remain -= zombieDistance + 0.05f;
                bullet.traveled += zombieDistance + 0.05f;
                if (!killed || bullet.remainingDamage <= 0 || bullet.pierceLeft <= 0) {
                    bullet.alive = false;
                    stopped = true;
                    break;
                }
            }
            if (stopped) continue;
            bullet.position = pos;
            continue;
        } else {
            float zombieDistance = step;
            int zombieIndex = closestZombieHit(bullet.position, direction, zombies, zombieCount, step, zombieDistance);
            if (zombieIndex >= 0 && (!wallHit || zombieDistance <= wall.distance)) {
                if (shieldBlocksShot(zombies[zombieIndex], direction)) {
                    bullet.alive = false;
                    continue;
                }
                int shotDamage = bullet.damage;
                if (bullet.pellet && bullet.traveled > 6.0f) shotDamage = std::max(1, shotDamage / 2);
                int dmg = gunDamageOn(zombies[zombieIndex], shotDamage);
                float headDist = 0;
                if (rayHitsHead(bullet.position, direction, zombies[zombieIndex], zombieDistance + 0.05f, headDist))
                    dmg = (int)(dmg * HEADSHOT_MUL);
                if (applyDamage(zombies[zombieIndex].combat, dmg, GUN_HIT_INVULNERABLE)) {
                    applyKnockback(zombies[zombieIndex].body, bullet.position, GUN_KNOCKBACK);
                    zombies[zombieIndex].hurtFlash = 0.12f;
                    if (hits) (*hits)++;
                }
                coins += coinsForKill(zombies[zombieIndex]);
                bullet.alive = false;
                continue;
            }
        }
        if (wallHit) {
            bullet.alive = false;
            continue;
        }
        bullet.position = bullet.position + direction * step;
        bullet.traveled += step;
        if (bullet.pellet && bullet.traveled > 10.0f) bullet.alive = false;
    }
    bullets.erase(std::remove_if(bullets.begin(), bullets.end(), [](const Bullet& b) { return !b.alive; }),
                  bullets.end());
    return coins;
}
