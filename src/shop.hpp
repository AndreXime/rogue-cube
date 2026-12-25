#pragma once

#include "combat.hpp"

enum ShopOffer : int {
    SHOP_SHOTGUN,
    SHOP_SPEAR,
    SHOP_BOMB,
    SHOP_HAMMER,
    SHOP_CROSSBOW,
    SHOP_SPEED,
    SHOP_HEALTH,
    SHOP_HEAL,
    SHOP_GUN_RATE,
    SHOP_SWORD_RATE,
    SHOP_GUN_DAMAGE,
    SHOP_SWORD_DAMAGE,
    SHOP_KNOCK,
    SHOP_JUMP,
    SHOP_MAG,
    SHOP_SELL_HP,
    SHOP_OFFER_COUNT
};

constexpr int HEAL_AMOUNT = 8;
constexpr int HEALTH_PER_LEVEL = 4;
constexpr int DAMAGE_PER_LEVEL = 2;

inline const char* shopOfferName(int offer) {
    switch (offer) {
        case SHOP_SHOTGUN: return "ESCOPETA";
        case SHOP_SPEAR: return "LANCA";
        case SHOP_BOMB: return "BOMBA";
        case SHOP_HAMMER: return "MARTELO";
        case SHOP_CROSSBOW: return "BESTA";
        case SHOP_SPEED: return "VELOCIDADE";
        case SHOP_HEALTH: return "VIDA MAXIMA";
        case SHOP_HEAL: return "CURAR";
        case SHOP_GUN_RATE: return "CAD. PISTOLA";
        case SHOP_SWORD_RATE: return "CAD. ESPADA";
        case SHOP_GUN_DAMAGE: return "DANO PISTOLA";
        case SHOP_SWORD_DAMAGE: return "DANO ESPADA";
        case SHOP_KNOCK: return "EMPURRAO";
        case SHOP_JUMP: return "PULO";
        case SHOP_MAG: return "PENTE";
        case SHOP_SELL_HP: return "VENDER VIDA";
        default: return "";
    }
}

inline int shopOfferLevel(const Player& player, int offer) {
    switch (offer) {
        case SHOP_SPEED: return player.upgradeSpeed;
        case SHOP_HEALTH: return player.upgradeHealth;
        case SHOP_GUN_RATE: return player.upgradeGunRate;
        case SHOP_SWORD_RATE: return player.upgradeSwordRate;
        case SHOP_GUN_DAMAGE: return player.upgradeGunDamage;
        case SHOP_SWORD_DAMAGE: return player.upgradeSwordDamage;
        default: return 0;
    }
}

inline int shopPrice(const Player& player, int offer) {
    int level = shopOfferLevel(player, offer);
    switch (offer) {
        case SHOP_SHOTGUN: return 30;
        case SHOP_SPEAR: return 36;
        case SHOP_BOMB: return 42;
        case SHOP_HAMMER: return 50;
        case SHOP_CROSSBOW: return 60;
        case SHOP_SPEED: return 4 + level * 3;
        case SHOP_HEALTH: return 5 + level * 4;
        case SHOP_HEAL: return 3;
        case SHOP_GUN_RATE:
        case SHOP_SWORD_RATE: return 4 + level * 3;
        case SHOP_GUN_DAMAGE:
        case SHOP_SWORD_DAMAGE: return 5 + level * 3;
        case SHOP_KNOCK: return 8;
        case SHOP_JUMP: return 7;
        case SHOP_MAG: return 9;
        case SHOP_SELL_HP: return 0;
        default: return 99;
    }
}

inline bool shopOfferHidden(const Player& player, int offer) {
    switch (offer) {
        case SHOP_SHOTGUN: return player.ownsShotgun;
        case SHOP_SPEAR: return player.ownsSpear;
        case SHOP_BOMB: return player.ownsBomb;
        case SHOP_HAMMER: return player.ownsHammer;
        case SHOP_CROSSBOW: return player.ownsCrossbow;
        default: return false;
    }
}

inline int shopVisibleCount(const Player& player) {
    int n = 0;
    for (int i = 0; i < SHOP_OFFER_COUNT; i++)
        if (!shopOfferHidden(player, i)) n++;
    return n;
}

inline int shopRowCount(const Player& player) { return shopVisibleCount(player) + 1; }

inline int shopOfferAtRow(const Player& player, int row) {
    int n = 0;
    for (int i = 0; i < SHOP_OFFER_COUNT; i++) {
        if (shopOfferHidden(player, i)) continue;
        if (n == row) return i;
        n++;
    }
    return -1;
}

inline int shopCursorWrap(const Player& player, int cursor, int delta) {
    int count = shopRowCount(player);
    return (cursor + delta % count + count) % count;
}

inline void restockBombsOnShopOpen(Player& player) {
    if (!player.ownsBomb) return;
    player.bombs = std::min(BOMB_STOCK_MAX, player.bombs + 1);
}

inline bool shopCanBuy(const Player& player, int offer) {
    if (offer < 0 || offer >= SHOP_OFFER_COUNT) return false;
    if (shopOfferHidden(player, offer)) return false;
    if (offer == SHOP_KNOCK && player.perkKnock) return false;
    if (offer == SHOP_JUMP && player.perkJump) return false;
    if (offer == SHOP_MAG && player.perkMag) return false;
    if (offer == SHOP_SELL_HP) return player.combat.maxHealth > 12;
    if (player.coins < shopPrice(player, offer)) return false;
    if (offer == SHOP_HEAL && player.combat.health >= player.combat.maxHealth) return false;
    return true;
}

inline bool shopBuy(Player& player, int offer) {
    if (!shopCanBuy(player, offer)) return false;
    player.coins -= shopPrice(player, offer);
    switch (offer) {
        case SHOP_SHOTGUN:
            player.ownsShotgun = true;
            player.shotgunAmmo = SHOTGUN_MAG;
            break;
        case SHOP_SPEAR: player.ownsSpear = true; break;
        case SHOP_BOMB:
            player.ownsBomb = true;
            player.bombs = BOMB_STOCK_MAX;
            break;
        case SHOP_HAMMER: player.ownsHammer = true; break;
        case SHOP_CROSSBOW:
            player.ownsCrossbow = true;
            player.crossbowLoaded = true;
            break;
        case SHOP_SPEED: player.upgradeSpeed++; break;
        case SHOP_HEALTH:
            player.upgradeHealth++;
            player.combat.maxHealth += HEALTH_PER_LEVEL;
            player.combat.health += HEALTH_PER_LEVEL;
            break;
        case SHOP_HEAL:
            player.combat.health = std::min(player.combat.maxHealth, player.combat.health + HEAL_AMOUNT);
            break;
        case SHOP_GUN_RATE: player.upgradeGunRate++; break;
        case SHOP_SWORD_RATE: player.upgradeSwordRate++; break;
        case SHOP_GUN_DAMAGE: player.upgradeGunDamage++; break;
        case SHOP_SWORD_DAMAGE: player.upgradeSwordDamage++; break;
        case SHOP_KNOCK: player.perkKnock = true; break;
        case SHOP_JUMP: player.perkJump = true; break;
        case SHOP_MAG:
            player.perkMag = true;
            player.ammo += 4;
            break;
        case SHOP_SELL_HP:
            player.coins += 6;
            player.combat.maxHealth -= 4;
            player.combat.health = std::min(player.combat.health, player.combat.maxHealth);
            break;
        default: return false;
    }
    return true;
}

inline float playerMoveSpeed(const Player& player, bool sprint) {
    float base = sprint ? 5.6f : 4.3f;
    return base * (1.0f + 0.12f * (float)player.upgradeSpeed);
}

inline float playerWaterSpeed(const Player& player, bool sprint) {
    float base = sprint ? 3.5f : 2.5f;
    return base * (1.0f + 0.12f * (float)player.upgradeSpeed);
}

inline int playerSwordDamage(const Player& player) { return SWORD_DAMAGE + player.upgradeSwordDamage * DAMAGE_PER_LEVEL; }
inline int playerGunDamage(const Player& player) { return GUN_DAMAGE + player.upgradeGunDamage * DAMAGE_PER_LEVEL; }
inline int playerMagSize(const Player& player) { return GUN_MAG + (player.perkMag ? 4 : 0); }
inline float playerSwordKnockback(const Player& player) {
    return SWORD_KNOCKBACK * (player.perkKnock ? 1.45f : 1.0f);
}
inline float playerSwordCooldown(const Player& player) {
    return SWORD_COOLDOWN / (1.0f + 0.18f * (float)player.upgradeSwordRate);
}
inline float playerGunCooldown(const Player& player) {
    return GUN_COOLDOWN / (1.0f + 0.18f * (float)player.upgradeGunRate);
}

// Clip Vulkan: Y cresce para baixo. Linha 0 no topo da loja.
inline float shopRowTop(int row) { return -0.55f + (float)row * 0.052f; }
inline float shopRowBottom(int row) { return shopRowTop(row) + 0.048f; }
constexpr int SHOP_ROW_COUNT = SHOP_OFFER_COUNT + 1;

inline int shopCursorWrap(int cursor, int delta) {
    int count = SHOP_ROW_COUNT;
    return (cursor + delta % count + count) % count;
}
