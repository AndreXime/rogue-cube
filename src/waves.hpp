#pragma once

#include "shop.hpp"

constexpr float WAVE_REST = 3.5f;
constexpr int WAVE_HEAL = 0;

struct DaySky {
    float r, g, b, ambient, fogStart, fogEnd;
};

inline int daySlot(int wave) { return wave <= 0 ? 0 : (wave - 1) % 5; }

inline const char* dayPhaseName(int wave) {
    static const char* names[] = {"NASCER DO SOL", "MEIO DIA", "FINAL DA TARDE", "NOITE", "MADRUGADA"};
    return names[daySlot(wave)];
}

inline DaySky daySky(int wave) {
    switch (daySlot(wave)) {
        case 0: return {0.98f, 0.58f, 0.38f, 0.88f, 32.0f, 70.0f};
        case 1: return {0.62f, 0.80f, 0.98f, 1.00f, 40.0f, 80.0f};
        case 2: return {0.90f, 0.42f, 0.22f, 0.72f, 26.0f, 58.0f};
        case 3: return {0.05f, 0.07f, 0.16f, 0.38f, 16.0f, 40.0f};
        default: return {0.10f, 0.08f, 0.20f, 0.28f, 10.0f, 28.0f};
    }
}

struct ScenePush {
    Mat4 viewProjection;
    float skyR, skyG, skyB, ambient;
    float fogStart, fogEnd, worldSize, edgeFog;
};

inline ScenePush makeScenePush(const Mat4& viewProjection, DaySky sky, bool hud) {
    ScenePush push{};
    push.viewProjection = viewProjection;
    push.skyR = sky.r;
    push.skyG = sky.g;
    push.skyB = sky.b;
    push.ambient = hud ? 1.0f : sky.ambient;
    push.fogStart = hud ? 0.0f : (float)WALL_MIN;
    push.fogEnd = hud ? 0.0f : 0.1f;
    push.worldSize = hud ? 0.0f : (float)WORLD_X;
    push.edgeFog = hud ? 0.0f : 1.0f;
    return push;
}

inline int waveEnemyCount(int wave) { return 5 + wave * 3; }
inline int waveZombieHealth(int wave) { return ZOMBIE_MAX_HEALTH + 8 + (wave - 1) * 8; }
inline float waveZombieSpeed(int wave) {
    return std::min(ZOMBIE_SPEED_MAX, ZOMBIE_SPEED + 0.5f + (wave - 1) * 0.32f);
}

inline int livingZombies(const std::vector<Zombie>& zombies) {
    int living = 0;
    for (const Zombie& zombie : zombies)
        if (zombieAlive(zombie.combat)) living++;
    return living;
}

inline void spawnWave(std::vector<Zombie>& zombies, int wave) {
    zombies.clear();
    int count = waveEnemyCount(wave);
    int health = waveZombieHealth(wave);
    float speed = waveZombieSpeed(wave);
    for (int i = 0; i < count; i++) {
        Vec3 feet = gateSpawn(i);
        feet.x += ((i / 4) % 3 - 1) * 0.8f;
        ZombieKind kind = waveZombieKind(wave, i, count);
        Zombie zombie = spawnZombie(feet, kind);
        dressZombie(zombie, kind, health, speed);
        zombie.wave = wave;
        zombies.push_back(zombie);
    }
}

struct WaveState {
    int wave = 0;
    float rest = WAVE_REST;
    bool fighting = false;
    bool shopping = false;
    int shopCursor = 0;
};

inline void resetPlayerUpgrades(Player& player) {
    player.coins = 0;
    player.upgradeSpeed = 0;
    player.upgradeHealth = 0;
    player.upgradeGunRate = 0;
    player.upgradeSwordRate = 0;
    player.upgradeGunDamage = 0;
    player.upgradeSwordDamage = 0;
    player.perkKnock = false;
    player.perkJump = false;
    player.perkMag = false;
    player.ownsShotgun = false;
    player.ownsSpear = false;
    player.ownsBomb = false;
    player.ownsHammer = false;
    player.ownsCrossbow = false;
    player.shotgunAmmo = 0;
    player.bombs = 0;
    player.crossbowLoaded = false;
    player.hammerCharge = 0;
    player.hammerCharging = false;
    player.ammo = GUN_MAG;
    player.reloadIn = 0;
    player.reloadKind = ITEM_GUN;
    player.comboWindow = 0;
    player.comboStep = 0;
}

// Entre ondas a loja pausa o jogo. Morrer zera a run.
inline void resetRun(WaveState& waves, std::vector<Zombie>& zombies, Player& player) {
    waves = {};
    zombies.clear();
    player.feet = villageCenter();
    player.velocity = {0, 0, 0};
    player.stun = 0;
    resetPlayerUpgrades(player);
    player.combat = makePlayerCombatant();
    player.combat.invulnerable = 0.7f;
}

inline void beginNextWave(WaveState& waves, std::vector<Zombie>& zombies) {
    waves.shopping = false;
    waves.wave++;
    waves.fighting = true;
    spawnWave(zombies, waves.wave);
}

inline void tickWaves(WaveState& waves, std::vector<Zombie>& zombies, Player& player, float deltaTime) {
    if (waves.shopping) return;
    if (waves.fighting) {
        if (livingZombies(zombies) > 0) return;
        waves.fighting = false;
        waves.shopping = true;
        waves.shopCursor = 0;
        restockBombsOnShopOpen(player);
        return;
    }
    waves.rest -= deltaTime;
    if (waves.rest > 0) return;
    beginNextWave(waves, zombies);
}
