#include "audio.hpp"
#include "feedback.hpp"
#include "models.hpp"
#include "pause.hpp"
#include "shop.hpp"
#include "waves.hpp"
#include "weapons.hpp"

#include <cstdio>
#include <cstring>

int failures = 0;
#define EXPECT(cond)                                                     \
    do {                                                                 \
        if (!(cond)) {                                                   \
            printf("FALHOU linha %d: %s\n", __LINE__, #cond);            \
            failures++;                                                  \
        }                                                                \
    } while (0)

void clearWorld() {
    memset(world, 0, sizeof world);
    for (int x = 0; x < WORLD_X; x++)
        for (int z = 0; z < WORLD_Z; z++) world[x][0][z] = STONE;
}

void simulate(Player& p, MovementInput input, float seconds) {
    for (float t = 0; t < seconds; t += 1.0f / 60) updatePlayer(p, input, 1.0f / 60);
}

int main() {
    // Mira: olhando para baixo a partir de (10.5, 3, 10.5), acerta o chão em y=0 e a célula anterior é y=1.
    clearWorld();
    RayHit hit;
    EXPECT(raycast({10.5f, 3, 10.5f}, {0, -1, 0}, 6, hit));
    EXPECT(hit.block[0] == 10 && hit.block[1] == 0 && hit.block[2] == 10);
    EXPECT(hit.previous[1] == 1);
    // Mira lateral: bloco em x=14, raio vindo de x=10.5 pela direção +x.
    world[14][2][10] = DIRT;
    EXPECT(raycast({10.5f, 2.5f, 10.5f}, {1, 0, 0}, 6, hit));
    EXPECT(hit.block[0] == 14 && hit.previous[0] == 13);
    // Fora de alcance.
    EXPECT(!raycast({10.5f, 2.5f, 10.5f}, {-1, 0, 0}, 6, hit));
    // Água não bloqueia a mira.
    world[10][1][10] = WATER;
    EXPECT(raycast({10.5f, 3, 10.5f}, {0, -1, 0}, 6, hit) && hit.block[1] == 0);

    // setBlock marca o chunk e os vizinhos na borda.
    memset(chunkDirty, 0, sizeof chunkDirty);
    setBlock(16, 5, 40, STONE);
    EXPECT(chunkDirty[1][2] && chunkDirty[0][2]);
    EXPECT(!chunkDirty[2][2]);

    // Gravidade e chão: cai de y=10 e para em cima da camada y=0.
    clearWorld();
    Player p;
    p.feet = {20.5f, 10, 20.5f};
    simulate(p, {{0, 0, 0}, false, false, false}, 2);
    EXPECT(p.onGround);
    EXPECT(std::abs(p.feet.y - 1.0f) < 0.01f);

    // Pulo sobe cerca de 1.29 bloco.
    float peak = p.feet.y;
    p.velocity.y = 0;
    updatePlayer(p, {{0, 0, 0}, true, false, false}, 1.0f / 60);
    for (int i = 0; i < 60; i++) {
        updatePlayer(p, {{0, 0, 0}, false, false, false}, 1.0f / 60);
        peak = std::max(peak, p.feet.y);
    }
    EXPECT(peak - 1.0f > 1.1f && peak - 1.0f < 1.45f);

    // Parede: anda em +x contra uma parede de 2 blocos em x=25 e encosta nela sem atravessar.
    for (int y = 1; y <= 2; y++) world[25][y][20] = STONE;
    simulate(p, {{1, 0, 0}, false, false, false}, 3);
    EXPECT(p.feet.x < 25 - PLAYER_HALF_WIDTH + 0.01f && p.feet.x > 24.6f);
    EXPECT(p.touchingWall);

    // Queda rápida (50 blocos/s) não atravessa o chão graças aos subpassos.
    p.feet = {30.5f, 60, 30.5f};
    p.velocity = {0, -50, 0};
    simulate(p, {{0, 0, 0}, false, false, false}, 3);
    EXPECT(std::abs(p.feet.y - 1.0f) < 0.01f);

    // O jogador não atravessa o muro da vila, mesmo com o portão aberto.
    p.feet = {(float)WALL_MIN + 3.5f, 1.01f, (float)(WORLD_Z / 2) + 0.5f};
    simulate(p, {{-1, 0, 0}, false, false, false}, 3);
    EXPECT(p.feet.x > (float)WALL_MIN + PLAYER_HALF_WIDTH);

    // Não deixa colocar bloco dentro do jogador.
    int inside[3] = {(int)p.feet.x, (int)p.feet.y, (int)p.feet.z};
    EXPECT(blockOverlapsPlayer(inside, p));
    int outside[3] = {inside[0] + 2, inside[1], inside[2]};
    EXPECT(!blockOverlapsPlayer(outside, p));

    // Água: piscina de 4 de profundidade, afunda devagar e nada para cima.
    clearWorld();
    for (int x = 40; x < 50; x++)
        for (int z = 40; z < 50; z++)
            for (int y = 1; y <= 4; y++) world[x][y][z] = WATER;
    p = {};
    p.feet = {45.5f, 4.5f, 45.5f};
    updatePlayer(p, {{0, 0, 0}, false, false, false}, 0.5f);
    EXPECT(p.velocity.y >= -3.0f);
    simulate(p, {{0, 0, 0}, true, false, false}, 2);
    EXPECT(p.feet.y > 4.0f);

    // Sai da água pulando contra a margem: chão de pedra em y=1..4 a partir de x=50 (topo em y=5).
    for (int z = 40; z < 50; z++)
        for (int y = 1; y <= 4; y++) world[50][y][z] = STONE;
    for (int x = 51; x < 60; x++)
        for (int z = 40; z < 50; z++)
            for (int y = 1; y <= 4; y++) world[x][y][z] = STONE;
    p = {};
    p.feet = {48.5f, 3.5f, 45.5f};
    simulate(p, {{1, 0, 0}, true, false, false}, 1.5f);
    EXPECT(p.feet.x > 50.5f && p.feet.y >= 5.0f);

    // Malha: um bloco isolado no ar gera 6 faces (36 vértices) e a água vai para a malha separada.
    clearWorld();
    world[5][10][5] = STONE;
    world[8][10][8] = WATER;
    ChunkMesh mesh = buildChunkMesh(0, 0);
    size_t floorVertices = (16 * 16 + 2 * 16) * 6;  // topo da camada y=0 mais as laterais na borda do mundo
    size_t fogSlices = 30 * 6;
    EXPECT(mesh.opaque.size() == floorVertices + 36);
    EXPECT(mesh.water.size() == 36 + fogSlices);

    // Vila: muro, casas, poço e grama no chão.
    memset(world, 0, sizeof world);
    generateVillage();
    int water = 0, planks = 0, glass = 0, grass = 0;
    for (auto& plane : world)
        for (auto& column : plane)
            for (uint8_t b : column) {
                water += b == WATER;
                planks += b == PLANKS;
                glass += b == GLASS;
                grass += b == GRASS;
            }
    printf("água %d, tábuas %d, vidro %d, grama %d\n", water, planks, glass, grass);
    EXPECT(water > 0 && planks > 0 && glass > 0 && grass > 0);
    int manorX = WALL_MIN + BUILDING_GAP + 1, manorZ = WALL_MIN + BUILDING_GAP + 1;
    EXPECT(world[manorX + 4][FLOOR_Y + 1][manorZ + 9] == AIR);
    EXPECT(world[manorX + 5][FLOOR_Y + 2][manorZ + 9] == AIR);
    EXPECT(world[manorX + 6][FLOOR_Y + 3][manorZ + 9] == AIR);
    EXPECT(world[manorX + 8][FLOOR_Y + 4][manorZ + 5] == PLANKS);
    EXPECT(world[manorX + 1][FLOOR_Y + 1][manorZ + 2] == PLANKS);
    EXPECT(world[manorX + 1][FLOOR_Y + 4][manorZ + 5] == PLANKS);
    EXPECT(world[manorX + 1][FLOOR_Y + 4][manorZ + 2] == AIR);
    EXPECT(world[manorX + 1][FLOOR_Y + 2][manorZ + 3] == PLANKS);
    int towerX = WALL_MAX - BUILDING_GAP - 8, towerZ = WALL_MIN + BUILDING_GAP + 1;
    int towerDeck = FLOOR_Y + 10;
    EXPECT(world[towerX + 1][FLOOR_Y + 1][towerZ + 1] == PLANKS);
    EXPECT(world[towerX + 1][FLOOR_Y + 1][towerZ + 2] == PLANKS);
    EXPECT(world[towerX + 3][towerDeck][towerZ + 3] == PLANKS);
    EXPECT(world[towerX - 1][towerDeck][towerZ + 2] == PLANKS);
    EXPECT(world[towerX + 8][towerDeck][towerZ + 2] == PLANKS);
    EXPECT(world[towerX + 2][towerDeck][towerZ - 1] == PLANKS);
    EXPECT(world[towerX + 2][towerDeck][towerZ + 8] == PLANKS);
    EXPECT(world[towerX + 3][towerDeck + 2][towerZ + 3] == AIR);
    EXPECT(world[towerX - 1][towerDeck + 1][towerZ + 2] == PLANKS);
    EXPECT(world[manorX + 5][FLOOR_Y + 4][manorZ + 10] == PLANKS);
    EXPECT(world[manorX + 5][FLOOR_Y + 5][manorZ + 9] == AIR);
    bool tooClose = false;
    for (int x = WALL_MIN + 1; x < WALL_MAX && !tooClose; x++)
        for (int z = WALL_MIN + 1; z < WALL_MAX && !tooClose; z++)
            for (int y = FLOOR_Y + 1; y < WORLD_Y; y++)
                if (isSolid(world[x][y][z]) &&
                    (x < WALL_MIN + BUILDING_GAP || x > WALL_MAX - BUILDING_GAP ||
                     z < WALL_MIN + BUILDING_GAP || z > WALL_MAX - BUILDING_GAP))
                    tooClose = true;
    EXPECT(!tooClose);
    EXPECT(world[CAMPFIRE_X][FLOOR_Y + 1][CAMPFIRE_Z] == CAMPFIRE);
    EXPECT(world[CAMPFIRE_X - 1][FLOOR_Y + 1][CAMPFIRE_Z - 3] == LOG_X);
    EXPECT(world[CAMPFIRE_X - 3][FLOOR_Y + 1][CAMPFIRE_Z - 1] == LOG_Z);
    EXPECT(world[WALL_MAX - 5][FLOOR_Y + 6][WALL_MAX - 5] == PLANKS);
    int well = WORLD_X / 2;
    EXPECT(world[well][FLOOR_Y][well] == WATER);
    EXPECT(world[well][FLOOR_Y + 1][well] == AIR);
    EXPECT(world[well][FLOOR_Y + 2][well] == AIR);
    EXPECT(world[well - 2][FLOOR_Y + 1][well - 2] == LOG);
    EXPECT(world[well][FLOOR_Y + 4][well] == PLANKS);
    EXPECT(world[WORLD_X / 2][FLOOR_Y + 1][WALL_MIN] == AIR);
    EXPECT(world[WORLD_X / 2][FLOOR_Y + 1][2] == AIR);
    EXPECT(isSolid(world[WALL_MIN][FLOOR_Y + 2][10]));
    EXPECT(world[2][FLOOR_Y + 1][2] == LOG);
    EXPECT(world[2][FLOOR_Y + 3][12] == LOG);
    bool outerMound = false;
    for (int x = 0; x < WALL_MIN; x++)
        for (int z = 0; z < WORLD_Z; z++)
            if (world[x][FLOOR_Y][z] == DIRT || world[x][FLOOR_Y][z] == STONE || world[x][FLOOR_Y][z] == SAND)
                outerMound = true;
    EXPECT(outerMound);
    EXPECT(makeScenePush(Mat4{}, daySky(1), false).edgeFog > 0);
    EXPECT(makeScenePush(Mat4{}, daySky(1), true).edgeFog == 0);
    EXPECT(WALL_MIN - 0 == 10 && WORLD_X - WALL_MAX - 1 == 10);
    EXPECT(wallFogAmount((float)WALL_MIN, (float)(WORLD_X / 2)) == 0.0f);
    EXPECT(wallFogAmount((float)WALL_MIN - 0.5f, (float)(WORLD_X / 2)) > 0.24f);
    EXPECT(wallFogAmount((float)WALL_MIN - 4.5f, (float)(WORLD_X / 2)) >
           wallFogAmount((float)WALL_MIN - 0.5f, (float)(WORLD_X / 2)));
    EXPECT(wallFogAmount(0.5f, (float)(WORLD_X / 2)) == 1.0f);
    EXPECT(world[WORLD_X / 2][FLOOR_Y + 1][WALL_MIN - 5] == LOG);
    EXPECT(world[WALL_MIN - 5][FLOOR_Y + 1][WORLD_Z / 2] == LOG);
    Vec3 spawn = villageCenter();
    EXPECT(!playerCollides(spawn));
    {
        Player trapped;
        trapped.feet = {(float)(WORLD_X / 2) + 0.5f, (float)FLOOR_Y + 1.01f, (float)WALL_MIN + 2.5f};
        simulate(trapped, {{0, 0, -1}, false, false, false}, 2);
        EXPECT(trapped.feet.z > (float)WALL_MIN + PLAYER_HALF_WIDTH);
    }

    // Ondas: a primeira já vem cheia, a segunda aumenta. Fim de onda abre a loja.
    EXPECT(waveEnemyCount(1) == 8 && waveEnemyCount(2) == 11);
    {
        std::vector<Zombie> pack;
        spawnWave(pack, 1);
        EXPECT((int)pack.size() == 8 && livingZombies(pack) == 8);
        WaveState waves;
        Player p;
        p.feet = villageCenter();
        p.combat = makePlayerCombatant();
        p.combat.health = 12;
        tickWaves(waves, pack, p, WAVE_REST + 0.01f);
        EXPECT(waves.wave == 1 && waves.fighting && livingZombies(pack) == 8);
        for (Zombie& z : pack) z.combat.health = 0;
        tickWaves(waves, pack, p, 0.016f);
        EXPECT(!waves.fighting && waves.shopping && p.combat.health == 12);
        beginNextWave(waves, pack);
        EXPECT(waves.wave == 2 && waves.fighting && !waves.shopping && (int)pack.size() == 11);
    }

    // Moedas e loja: 1 a 3 por kill, compras separam pistola e espada.
    {
        Zombie z = spawnZombie({20.5f, 1, 20.5f});
        z.combat.health = 0;
        int drop = coinsForKill(z);
        EXPECT(drop >= 1 && drop <= 3);
        EXPECT(coinsForKill(z) == 0);
        Player p;
        p.combat = makePlayerCombatant();
        p.combat.health = 10;
        p.coins = 3;
        EXPECT(!shopBuy(p, SHOP_SPEED));
        p.coins = 4;
        EXPECT(shopBuy(p, SHOP_SPEED) && p.upgradeSpeed == 1 && p.coins == 0);
        p.coins = 3;
        EXPECT(shopBuy(p, SHOP_HEAL) && p.combat.health == 18);
        p.coins = 5;
        EXPECT(shopBuy(p, SHOP_GUN_DAMAGE) && playerGunDamage(p) == GUN_DAMAGE + 2);
        EXPECT(playerSwordDamage(p) == SWORD_DAMAGE);
        p.coins = 4;
        EXPECT(shopBuy(p, SHOP_SWORD_RATE));
        EXPECT(playerSwordCooldown(p) < SWORD_COOLDOWN);
        EXPECT(playerGunCooldown(p) == GUN_COOLDOWN);
        p.coins = 5;
        int maxBefore = p.combat.maxHealth;
        EXPECT(shopBuy(p, SHOP_HEALTH) && p.combat.maxHealth == maxBefore + HEALTH_PER_LEVEL);
        EXPECT(playerMoveSpeed(p, false) > 4.3f);
        EXPECT(shopCursorWrap(p, 0, -1) == shopRowCount(p) - 1);
        EXPECT(shopCursorWrap(p, shopRowCount(p) - 1, 1) == 0);
        p.coins = 8;
        EXPECT(shopBuy(p, SHOP_KNOCK) && p.perkKnock);
        EXPECT(!shopBuy(p, SHOP_KNOCK));
        p.coins = 0;
        int hp = p.combat.maxHealth;
        EXPECT(shopBuy(p, SHOP_SELL_HP) && p.combat.maxHealth == hp - 4 && p.coins == 6);
        Player w;
        w.combat = makePlayerCombatant();
        uint8_t bar[HOTBAR_CAP];
        EXPECT(fillHotbar(w, bar) == 2);
        EXPECT(bar[0] == ITEM_GUN && bar[1] == ITEM_SWORD);
        EXPECT(!shopCanBuy(w, SHOP_SHOTGUN));
        w.coins = 30;
        EXPECT(shopCanBuy(w, SHOP_SHOTGUN));
        EXPECT(!shopCanBuy(w, SHOP_SPEAR));
        EXPECT(shopBuy(w, SHOP_SHOTGUN) && w.ownsShotgun);
        EXPECT(!shopCanBuy(w, SHOP_SHOTGUN));
        EXPECT(!shopBuy(w, SHOP_SHOTGUN));
        EXPECT(shopOfferHidden(w, SHOP_SHOTGUN));
        EXPECT(!shopOfferHidden(w, SHOP_CROSSBOW));
        w.coins = 60;
        EXPECT(shopBuy(w, SHOP_CROSSBOW));
        int n = fillHotbar(w, bar);
        EXPECT(n == 4);
        EXPECT(bar[0] == ITEM_GUN && bar[1] == ITEM_SWORD);
        EXPECT(bar[2] == ITEM_SHOTGUN && bar[3] == ITEM_CROSSBOW);
        w.ownsBomb = true;
        w.bombs = 2;
        restockBombsOnShopOpen(w);
        EXPECT(w.bombs == 3);
        restockBombsOnShopOpen(w);
        EXPECT(w.bombs == 3);
    }

    // Combate: dano, i-frames, morte do zumbi e recarga do golpe.
    {
        Combatant zombie = makeZombieCombatant();
        Combatant playerHp = makePlayerCombatant();
        EXPECT(zombie.health == 20 && playerHp.health == 20);
        EXPECT(applyDamage(zombie, 7, 0.5f));
        EXPECT(zombie.health == 13);
        EXPECT(!applyDamage(zombie, 7, 0.5f));  // i-frames
        EXPECT(zombie.health == 13);
        zombie.invulnerable = 0;
        applyDamage(zombie, 7, 0.5f);
        zombie.invulnerable = 0;
        applyDamage(zombie, 7, 0.5f);
        EXPECT(!zombieAlive(zombie));
        EXPECT(zombie.health == 0);
    }

    // O raio acerta a caixa do zumbi e ignora quem está atrás do alcance.
    {
        Zombie z{};
        z.body.feet = {10.5f, 1, 12.5f};
        float hitDistance = 0;
        EXPECT(rayHitsBody({10.5f, 1.6f, 10.5f}, {0, 0, 1}, z.body, 3.0f, hitDistance));
        EXPECT(hitDistance > 1.5f && hitDistance < 2.2f);
        EXPECT(!rayHitsBody({10.5f, 1.6f, 10.5f}, {0, 0, 1}, z.body, 1.0f, hitDistance));
        EXPECT(!rayHitsBody({10.5f, 1.6f, 10.5f}, {1, 0, 0}, z.body, 6.0f, hitDistance));
    }

    // Espada mata em 2 golpes, soco não.
    {
        Zombie z = spawnZombie({20.5f, 1, 20.5f});
        EXPECT(swordHitsToKill() == 2);
        for (int i = 0; i < 2; i++) {
            z.combat.invulnerable = 0;
            EXPECT(zombieAlive(z.combat));
            applyDamage(z.combat, SWORD_DAMAGE, HIT_INVULNERABLE);
        }
        EXPECT(!zombieAlive(z.combat));
    }

    // Knockback empurra o zumbi para longe do jogador.
    {
        Zombie z = spawnZombie({21.5f, 1, 20.5f});
        Vec3 from = {20.5f, 1, 20.5f};
        applyKnockback(z.body, from, SWORD_KNOCKBACK);
        EXPECT(z.body.velocity.x > 0);
        EXPECT(z.body.velocity.y > 0);
    }

    // Zumbis não ocupam o mesmo espaço nem entram no jogador.
    {
        clearWorld();
        Player p;
        p.feet = {20.5f, 1.01f, 20.5f};
        std::vector<Zombie> pack = {spawnZombie({20.5f, 1.01f, 20.5f}), spawnZombie({20.5f, 1.01f, 20.5f})};
        resolveCrowd(pack, p);
        float dz = pack[0].body.feet.x - pack[1].body.feet.x;
        float dw = pack[0].body.feet.z - pack[1].body.feet.z;
        EXPECT(std::sqrt(dz * dz + dw * dw) >= 2 * ZOMBIE_HALF_WIDTH - 0.02f);
        for (const Zombie& z : pack) {
            float px = z.body.feet.x - p.feet.x, pz = z.body.feet.z - p.feet.z;
            EXPECT(std::sqrt(px * px + pz * pz) >= ZOMBIE_HALF_WIDTH + PLAYER_HALF_WIDTH - 0.02f);
        }
        pack[0].yaw = 0;
        pack[1].yaw = (float)M_PI;
        pack[0].body.feet = {20.5f, 1.01f, 20.5f};
        pack[1].body.feet = {21.1f, 1.01f, 20.5f};
        p.feet = {10.5f, 1.01f, 10.5f};
        resolveCrowd(pack, p);
        float facing = std::sqrt((pack[0].body.feet.x - pack[1].body.feet.x) * (pack[0].body.feet.x - pack[1].body.feet.x) +
                                 (pack[0].body.feet.z - pack[1].body.feet.z) * (pack[0].body.feet.z - pack[1].body.feet.z));
        EXPECT(facing >= ZOMBIE_ARM_FORWARD + ZOMBIE_ARM_RADIUS + ZOMBIE_HALF_WIDTH - 0.05f);
    }

    // Pathfinding: desvia de um muro com abertura em vez de encostar e parar.
    {
        clearWorld();
        PathCell next{};
        EXPECT(findZombieStep({10, 1, 10}, {20, 1, 20}, next));
        EXPECT(next.x == 11 && next.z == 11);
        world[11][1][10] = STONE;
        world[11][2][10] = STONE;
        EXPECT(findZombieStep({10, 1, 10}, {20, 1, 20}, next));
        EXPECT(!(next.x == 11 && next.z == 11));
        world[11][1][10] = AIR;
        world[11][2][10] = AIR;
        for (int z = 6; z <= 18; z++) {
            if (z == 16) continue;
            world[14][1][z] = STONE;
            world[14][2][z] = STONE;
        }
        EXPECT(findZombieStep({13, 1, 10}, {20, 1, 10}, next));
        EXPECT(!(next.x == 14 && next.z == 10));
        Player p;
        p.feet = {20.5f, 1.01f, 10.5f};
        p.combat = makePlayerCombatant();
        Zombie z = spawnZombie({8.5f, 1.01f, 10.5f});
        for (int i = 0; i < 600; i++) updateZombie(z, p, 1.0f / 60);
        EXPECT(z.body.feet.x > 14.5f);
    }

    // Zumbi anda na direção do jogador e ataca quando encosta.
    {
        clearWorld();
        Player p;
        p.feet = {30.5f, 1.01f, 30.5f};
        p.combat = makePlayerCombatant();
        Zombie z = spawnZombie({34.5f, 1.01f, 30.5f});
        for (int i = 0; i < 180; i++) updateZombie(z, p, 1.0f / 60);
        EXPECT(z.body.feet.x < 33.0f);
        z.body.feet = {30.8f, 1.01f, 30.5f};
        z.attackCooldown = 0;
        updateZombie(z, p, 1.0f / 60);
        EXPECT(p.combat.health < 20);
    }

    // Pistola: o projétil acerta o zumbi e some na parede.
    {
        clearWorld();
        Zombie z = spawnZombie({10.5f, 1.01f, 16.5f});
        std::vector<Bullet> bullets;
        float cooldown = 0;
        EXPECT(fireGun({10.5f, 1.15f, 10.5f}, {0, 0, 1}, cooldown, bullets));
        EXPECT(!fireGun({10.5f, 1.15f, 10.5f}, {0, 0, 1}, cooldown, bullets));
        EXPECT(bullets.size() == 1);
        for (int i = 0; i < 60; i++) updateBullets(bullets, &z, 1, 1.0f / 60);
        EXPECT(z.combat.health == ZOMBIE_MAX_HEALTH - GUN_DAMAGE);
        EXPECT(bullets.empty() || !bullets[0].alive);

        z = spawnZombie({10.5f, 1.01f, 16.5f});
        world[10][1][13] = STONE;
        world[10][2][13] = STONE;
        bullets.clear();
        cooldown = 0;
        fireGun({10.5f, 1.15f, 10.5f}, {0, 0, 1}, cooldown, bullets);
        for (int i = 0; i < 60; i++) updateBullets(bullets, &z, 1, 1.0f / 60);
        EXPECT(z.combat.health == ZOMBIE_MAX_HEALTH);
    }

    {
        CameraShake shake;
        addTrauma(shake, 0.5f);
        EXPECT(shake.trauma == 0.5f);
        tickShake(shake, 0.1f);
        EXPECT(shake.trauma > 0.1f && shake.trauma < 0.5f);
        addTrauma(shake, 5.0f);
        EXPECT(shake.trauma == 1.0f);
        Vec3 off = shakeOffset(shake);
        EXPECT(off.x != 0 || off.y != 0);
    }

    {
        Zombie runner = spawnZombie({5.5f, 1, 5.5f}, KIND_RUNNER);
        Zombie brute = spawnZombie({6.5f, 1, 5.5f}, KIND_BRUTE);
        EXPECT(runner.speed > brute.speed);
        EXPECT(brute.combat.maxHealth > runner.combat.maxHealth);
        Zombie late = spawnZombie({7.5f, 1, 5.5f}, KIND_RUNNER);
        dressZombie(late, KIND_RUNNER, 200, 40.0f);
        EXPECT(late.speed <= ZOMBIE_SPEED_MAX);
        EXPECT(waveZombieSpeed(40) <= ZOMBIE_SPEED_MAX);
        EXPECT(daySlot(1) == 0 && daySlot(5) == 4 && daySlot(6) == 0);
        EXPECT(std::strcmp(dayPhaseName(1), "NASCER DO SOL") == 0);
        EXPECT(std::strcmp(dayPhaseName(5), "MADRUGADA") == 0);
        EXPECT(daySky(5).ambient < daySky(2).ambient);
        EXPECT(kindDebutWave(KIND_BOMB) == 2);
        EXPECT(kindDebutWave(KIND_SHIELD) == 3);
        EXPECT(kindDebutWave(KIND_LEAP) == 4);
        EXPECT(kindDebutWave(KIND_ARMOR) == 6);
        EXPECT(kindDebutWave(KIND_SPLIT) == 7);
        EXPECT(kindDebutWave(KIND_HEALER) == 8);
        EXPECT(kindDebutWave(KIND_BLINK) == 9);
        EXPECT(kindDebutWave(KIND_GRAB) == 11);
        EXPECT(kindDebutWave(KIND_CRAWL) == 12);
        EXPECT(!kindUnlocked(KIND_BOMB, 1));
        EXPECT(kindUnlocked(KIND_BOMB, 2));
        EXPECT(!kindUnlocked(KIND_BLINK, 2));
        EXPECT(featuredKind(2) == KIND_BOMB);
        EXPECT(featuredKind(5) == KIND_NORMAL);
        EXPECT(waveZombieKind(1, 0, 8) == KIND_NORMAL);
        EXPECT(waveZombieKind(2, 0, 11) == KIND_BOMB);
        EXPECT(waveZombieKind(5, waveEnemyCount(5) - 1, waveEnemyCount(5)) == KIND_BOSS);
        std::vector<Zombie> pack;
        spawnWave(pack, 5);
        bool boss = false;
        int bosses = 0;
        for (const Zombie& z : pack)
            if (z.kind == KIND_BOSS) {
                boss = true;
                bosses++;
                EXPECT(z.bossPhase == 1 && z.wave == 5);
            }
        EXPECT(boss);
        EXPECT(bosses == 1);
        EXPECT(bossPhaseForHealth(100, 100) == 1);
        EXPECT(bossPhaseForHealth(70, 100) == 1);
        EXPECT(bossPhaseForHealth(66, 100) == 2);
        EXPECT(bossPhaseForHealth(34, 100) == 2);
        EXPECT(bossPhaseForHealth(33, 100) == 3);
        EXPECT(bossPhaseForHealth(1, 100) == 3);
        clearWorld();
        Zombie bossT = spawnZombie({40.5f, 1.01f, 40.5f}, KIND_BOSS);
        dressZombie(bossT, KIND_BOSS, 100, 3.0f);
        bossT.wave = 5;
        bossT.combat.maxHealth = bossT.combat.health = 100;
        bossT.combat.health = 70;
        std::vector<Zombie> tpack;
        tpack.push_back(bossT);
        maybeStartBossTransition(tpack[0], &tpack);
        EXPECT(tpack[0].bossPhase == 1);
        EXPECT((int)tpack.size() == 1);
        tpack[0].combat.health = 60;
        maybeStartBossTransition(tpack[0], &tpack);
        EXPECT(tpack[0].bossTransition > 1.0f);
        EXPECT((int)tpack.size() == 4);
        int tBlinks = 0, tBosses = 0;
        for (const Zombie& z : tpack) {
            if (z.kind == KIND_BLINK) tBlinks++;
            if (z.kind == KIND_BOSS) tBosses++;
        }
        EXPECT(tBosses == 1 && tBlinks == 0);
        std::vector<Zombie> early;
        Zombie dummy = spawnZombie({20.5f, 1.01f, 20.5f}, KIND_BOSS);
        dressZombie(dummy, KIND_BOSS, 20, 3);
        dummy.wave = 2;
        spawnBossAdds(early, dummy, 2, 3);
        for (const Zombie& z : early) {
            EXPECT(z.kind != KIND_BOSS);
            EXPECT(z.kind != KIND_BLINK);
            EXPECT(kindDebutWave(z.kind) <= 2);
        }
        pack.clear();
        spawnWave(pack, 2);
        int bombs = 0, blinks = 0;
        for (const Zombie& z : pack) {
            if (z.kind == KIND_BOMB) bombs++;
            if (z.kind == KIND_BLINK) blinks++;
        }
        EXPECT(bombs >= 1 && blinks == 0);
        pack.clear();
        spawnWave(pack, 5);
        bool armor = false;
        for (const Zombie& z : pack)
            if (z.kind == KIND_ARMOR) armor = true;
        EXPECT(!armor);
        Zombie headZ = spawnZombie({10.5f, 1, 12.5f});
        float headDist = 0;
        EXPECT(rayHitsHead({10.5f, 2.45f, 10.5f}, {0, 0, 1}, headZ, 6.0f, headDist));
        int ammo = 1;
        float cd = 0;
        std::vector<Bullet> mag;
        EXPECT(fireGun({0, 1, 0}, {0, 0, 1}, cd, mag, GUN_COOLDOWN, GUN_DAMAGE, &ammo));
        EXPECT(ammo == 0);
        cd = 0;
        EXPECT(!fireGun({0, 1, 0}, {0, 0, 1}, cd, mag, GUN_COOLDOWN, GUN_DAMAGE, &ammo));
        EXPECT(nearCampfire(campfirePos()));
        EXPECT(!nearCampfire(villageCenter()));
        Zombie bomb = spawnZombie({5.5f, 1, 5.5f}, KIND_BOMB);
        dressZombie(bomb, KIND_BOMB, 28, 4.0f);
        EXPECT(bomb.scale < 1.0f && bomb.speed > 4.0f);
        Zombie armorZ = spawnZombie({6.5f, 1, 5.5f}, KIND_ARMOR);
        dressZombie(armorZ, KIND_ARMOR, 28, 4.0f);
        EXPECT(armorZ.scale > 1.1f && armorZ.speed < 4.0f);
        Zombie crawl = spawnZombie({7.5f, 1, 5.5f}, KIND_CRAWL);
        dressZombie(crawl, KIND_CRAWL, 28, 4.0f);
        EXPECT(crawl.body.height < 1.1f);
        EXPECT(bomb.splitsOnDeath == false);
        Zombie split = spawnZombie({8.5f, 1, 5.5f}, KIND_SPLIT);
        dressZombie(split, KIND_SPLIT, 20, 3.0f);
        EXPECT(split.splitsOnDeath);
        clearWorld();
        Zombie shield = spawnZombie({10.5f, 1.01f, 16.5f}, KIND_SHIELD);
        dressZombie(shield, KIND_SHIELD, 40, 3.0f);
        shield.yaw = -(float)M_PI / 2;
        EXPECT(shieldBlocksShot(shield, {0, 0, 1}));
        EXPECT(!shieldBlocksShot(shield, {0, 0, -1}));
        int hp = shield.combat.health;
        std::vector<Bullet> shieldShots;
        float shieldCd = 0;
        fireGun({10.5f, 1.15f, 10.5f}, {0, 0, 1}, shieldCd, shieldShots);
        for (int i = 0; i < 60; i++) updateBullets(shieldShots, &shield, 1, 1.0f / 60);
        EXPECT(shield.combat.health == hp);
        Zombie back = spawnZombie({10.5f, 1.01f, 16.5f}, KIND_SHIELD);
        dressZombie(back, KIND_SHIELD, 40, 3.0f);
        back.yaw = (float)M_PI / 2;
        shieldCd = 0;
        shieldShots.clear();
        fireGun({10.5f, 1.15f, 10.5f}, {0, 0, 1}, shieldCd, shieldShots);
        for (int i = 0; i < 60; i++) updateBullets(shieldShots, &back, 1, 1.0f / 60);
        EXPECT(back.combat.health < back.combat.maxHealth);
        Zombie plated = spawnZombie({10.5f, 1.01f, 16.5f}, KIND_ARMOR);
        dressZombie(plated, KIND_ARMOR, 40, 3.0f);
        EXPECT(gunDamageOn(plated, GUN_DAMAGE) <= GUN_DAMAGE / 4 + 1);
        int swordHp = plated.combat.health;
        applyDamage(plated.combat, SWORD_DAMAGE, 0);
        EXPECT(swordHp - plated.combat.health == SWORD_DAMAGE);
        Player bombTarget;
        bombTarget.feet = {10.5f, 1.01f, 10.5f};
        bombTarget.combat = makePlayerCombatant();
        Zombie fuse = spawnZombie({10.5f, 1.01f, 11.2f}, KIND_BOMB);
        dressZombie(fuse, KIND_BOMB, 20, 3.0f);
        EXPECT(bombShouldExplode(fuse, bombTarget.feet));
        explodeBomb(fuse, &bombTarget, &fuse, 1);
        EXPECT(!zombieAlive(fuse.combat));
        EXPECT(bombTarget.combat.health < PLAYER_MAX_HEALTH);
        EXPECT(fuse.exploded);
        Zombie deadBomb = spawnZombie({10.5f, 1.01f, 11.2f}, KIND_BOMB);
        dressZombie(deadBomb, KIND_BOMB, 20, 3.0f);
        deadBomb.combat.health = 0;
        int hpAfter = bombTarget.combat.health;
        if (bombShouldExplode(deadBomb, bombTarget.feet) && zombieAlive(deadBomb.combat))
            explodeBomb(deadBomb, &bombTarget, &deadBomb, 1);
        EXPECT(bombTarget.combat.health == hpAfter);
        Vec3 clamped{(float)WALL_MIN + 0.2f, 1, 40};
        clampFeetInsideArena(clamped);
        EXPECT(clamped.x > (float)WALL_MIN + 0.3f);
        Zombie leap = spawnZombie({10.5f, 1.01f, 10.5f}, KIND_LEAP);
        dressZombie(leap, KIND_LEAP, 20, 3.0f);
        leap.specialCooldown = 0;
        Vec3 leapStart = leap.body.feet;
        tickLeap(leap, {18.5f, 1.01f, 10.5f}, 0.016f);
        EXPECT(leap.leaping);
        for (int i = 0; i < 90; i++) tickLeap(leap, {18.5f, 1.01f, 10.5f}, 1.0f / 60);
        EXPECT(leap.body.feet.x > leapStart.x + 2.0f);
        Zombie blink = spawnZombie({40.5f, 1.01f, 40.5f}, KIND_BLINK);
        dressZombie(blink, KIND_BLINK, 20, 3.0f);
        blink.specialCooldown = 0;
        Player blinkPlayer;
        blinkPlayer.feet = {48.5f, 1.01f, 40.5f};
        Vec3 blinkStart = blink.body.feet;
        tickBlink(blink, blinkPlayer, 0.02f);
        EXPECT(std::abs(blink.body.feet.x - blinkStart.x) + std::abs(blink.body.feet.z - blinkStart.z) > 2.0f);
        EXPECT(!outsideArena((int)std::floor(blink.body.feet.x), (int)std::floor(blink.body.feet.z)));
        Player grabPlayer;
        grabPlayer.feet = {10.5f, 1.01f, 10.5f};
        Zombie grab = spawnZombie({10.8f, 1.01f, 10.5f}, KIND_GRAB);
        dressZombie(grab, KIND_GRAB, 20, 3.0f);
        grab.specialCooldown = 0;
        tickGrab(grab, grabPlayer, 0.016f);
        EXPECT(grabPlayer.stun >= 0.5f);
        Zombie healer = spawnZombie({12.5f, 1.01f, 10.5f}, KIND_HEALER);
        dressZombie(healer, KIND_HEALER, 20, 3.0f);
        healer.specialCooldown = 0;
        Zombie ally = spawnZombie({12.5f, 1.01f, 11.0f}, KIND_NORMAL);
        dressZombie(ally, KIND_NORMAL, 20, 3.0f);
        ally.combat.health = 4;
        Zombie healPack[2] = {healer, ally};
        tickHealer(healPack[0], healPack, 2, 0.02f);
        EXPECT(healPack[1].combat.health > 4);
        std::vector<Zombie> splitPack;
        Zombie splitter = spawnZombie({20.5f, 1.01f, 20.5f}, KIND_SPLIT);
        dressZombie(splitter, KIND_SPLIT, 20, 3.0f);
        splitter.combat.health = 0;
        spawnSplitlings(splitPack, splitter);
        EXPECT((int)splitPack.size() == 2);
        EXPECT(splitPack[0].kind == KIND_CRAWL && !splitPack[0].splitsOnDeath);
        int splitN = (int)splitPack.size();
        splitPack[0].combat.health = 0;
        spawnSplitlings(splitPack, splitPack[0]);
        EXPECT((int)splitPack.size() == splitN);
        Zombie low = spawnZombie({10.5f, 1.01f, 16.5f}, KIND_CRAWL);
        dressZombie(low, KIND_CRAWL, 20, 3.0f);
        float crawlDist = 0;
        EXPECT(!rayHitsBody({10.5f, 1.6f, 10.5f}, {0, 0, 1}, low.body, 8.0f, crawlDist));
        EXPECT(rayHitsBody({10.5f, 1.15f, 10.5f}, {0, 0, 1}, low.body, 8.0f, crawlDist));
        Zombie normalMesh = spawnZombie({5.5f, 1, 5.5f}, KIND_NORMAL);
        dressZombie(normalMesh, KIND_NORMAL, 20, 3.0f);
        Zombie shieldMesh = spawnZombie({6.5f, 1, 5.5f}, KIND_SHIELD);
        dressZombie(shieldMesh, KIND_SHIELD, 20, 3.0f);
        std::vector<Vertex> meshA, meshB;
        pushZombie(meshA, normalMesh);
        pushZombie(meshB, shieldMesh);
        EXPECT(meshB.size() > meshA.size());
        std::vector<Bullet> pellets;
        float shotCd = 0;
        int shotAmmo = 4;
        Vec3 shotDir{0, 0, 1};
        EXPECT(fireShotgun({10.5f, 1.6f, 10.5f}, shotDir, shotCd, pellets, 0.4f, 3, &shotAmmo));
        EXPECT((int)pellets.size() == 5);
        EXPECT(shotAmmo == 3);
        bool spread = false;
        for (int i = 1; i < 5; i++) {
            if (std::abs(pellets[i].velocity.x - pellets[0].velocity.x) > 0.01f) spread = true;
        }
        EXPECT(spread);
        EXPECT(!fireShotgun({10.5f, 1.6f, 10.5f}, shotDir, shotCd, pellets, 0.4f, 3, &shotAmmo));
        clearWorld();
        Zombie boltA = spawnZombie({10.5f, 1.01f, 16.5f});
        dressZombie(boltA, KIND_NORMAL, 10, 3.0f);
        boltA.combat.health = boltA.combat.maxHealth = 10;
        Zombie boltB = spawnZombie({10.5f, 1.01f, 20.5f});
        dressZombie(boltB, KIND_NORMAL, 6, 3.0f);
        boltB.combat.health = boltB.combat.maxHealth = 6;
        Zombie boltC = spawnZombie({14.5f, 1.01f, 16.5f});
        dressZombie(boltC, KIND_NORMAL, 20, 3.0f);
        Zombie boltPack[3] = {boltA, boltB, boltC};
        std::vector<Bullet> bolts;
        float boltCd = 0;
        bool loaded = true;
        EXPECT(fireCrossbow({10.5f, 1.15f, 10.5f}, {0, 0, 1}, boltCd, bolts, 1.4f, 12, &loaded));
        EXPECT(!loaded);
        for (int i = 0; i < 180; i++) updateBullets(bolts, boltPack, 3, 1.0f / 60);
        EXPECT(!zombieAlive(boltPack[0].combat));
        EXPECT(boltPack[1].combat.health == 4);
        EXPECT(boltPack[2].combat.health == boltPack[2].combat.maxHealth);
        Player bombPlayer;
        bombPlayer.combat = makePlayerCombatant();
        bombPlayer.feet = {10.5f, 1.01f, 10.5f};
        int bombHp = bombPlayer.combat.health;
        explodePlayerBomb({10.5f, 1.01f, 12.5f}, &bombPlayer, nullptr, 0);
        EXPECT(bombPlayer.combat.health < bombHp);
        std::vector<Bullet> tossed;
        float bombCd = 0;
        int stock = 2;
        EXPECT(throwBomb({10.5f, 1.6f, 10.5f}, {0, 0, 1}, bombCd, tossed, &stock));
        EXPECT(stock == 1);
        EXPECT(tossed[0].bomb);
        tossed[0].position = {10.5f, 1.6f, 32.5f};
        tossed[0].bombOrigin = {10.5f, 1.6f, 10.5f};
        for (int i = 0; i < 5; i++) updateBullets(tossed, nullptr, 0, 1.0f / 60, nullptr, &bombPlayer);
        if (!tossed.empty() && tossed[0].alive) {
            float rz = tossed[0].position.z - tossed[0].bombOrigin.z;
            EXPECT(rz <= PLAYER_BOMB_RANGE + 0.6f);
        }
        clearWorld();
        Zombie spearA = spawnZombie({10.5f, 1.01f, 13.5f});
        Zombie spearB = spawnZombie({10.5f, 1.01f, 14.5f});
        Zombie spearSide = spawnZombie({11.7f, 1.01f, 13.5f});
        dressZombie(spearA, KIND_NORMAL, 20, 3);
        dressZombie(spearB, KIND_NORMAL, 20, 3);
        dressZombie(spearSide, KIND_NORMAL, 20, 3);
        Zombie spearPack[3] = {spearA, spearB, spearSide};
        float spearCd = 0;
        int spearHits = trySpear({10.5f, 1.6f, 10.5f}, {0, 0, 1}, spearPack, 3, spearCd, 12, 0.55f, 8.0f);
        EXPECT(spearHits == 2);
        EXPECT(spearPack[0].combat.health < 20 && spearPack[1].combat.health < 20);
        EXPECT(spearPack[2].combat.health == 20);
        clearWorld();
        Player hammerUser;
        hammerUser.combat = makePlayerCombatant();
        Zombie sh = spawnZombie({10.5f, 1.01f, 12.5f}, KIND_SHIELD);
        dressZombie(sh, KIND_SHIELD, 40, 3.0f);
        sh.yaw = -(float)M_PI / 2;
        EXPECT(shieldBlocksShot(sh, {0, 0, 1}));
        hammerUser.attackCooldown = 0;
        hammerUser.hammerCharge = 0.2f;
        AttackResult r1 = releaseHammer(hammerUser, {10.5f, 1.6f, 10.5f}, {0, 0, 1}, &sh, 1);
        EXPECT(r1.hit);
        EXPECT(sh.body.stun < 0.2f);
        EXPECT(sh.shieldBroken <= 0);
        dressZombie(sh, KIND_SHIELD, 40, 3.0f);
        sh.yaw = -(float)M_PI / 2;
        sh.body.stun = 0;
        sh.combat.invulnerable = 0;
        hammerUser.attackCooldown = 0;
        hammerUser.hammerCharge = 1.35f;
        AttackResult r3 = releaseHammer(hammerUser, {10.5f, 1.6f, 10.5f}, {0, 0, 1}, &sh, 1);
        EXPECT(r3.hit);
        EXPECT(sh.body.stun >= 0.5f);
        EXPECT(sh.shieldBroken > 0);
        EXPECT(!shieldBlocksShot(sh, {0, 0, 1}));
        clearWorld();
        Player bossP;
        bossP.feet = {48.5f, 1.01f, 40.5f};
        bossP.combat = makePlayerCombatant();
        Zombie phaseBoss = spawnZombie({40.5f, 1.01f, 40.5f}, KIND_BOSS);
        dressZombie(phaseBoss, KIND_BOSS, 100, 3.0f);
        phaseBoss.wave = 5;
        phaseBoss.combat.maxHealth = phaseBoss.combat.health = 100;
        phaseBoss.specialCooldown = 0;
        std::vector<Zombie> phasePack;
        phasePack.push_back(phaseBoss);
        std::vector<Bullet> bossSpits;
        for (int i = 0; i < 10; i++) updateZombie(phasePack[0], bossP, 0.016f, &bossSpits, &phasePack);
        EXPECT(!phasePack[0].leaping);
        phasePack[0].combat.health = 50;
        phasePack[0].bossPhase = 2;
        phasePack[0].bossTransition = 0;
        phasePack[0].specialCooldown = 0;
        phasePack[0].leaping = false;
        tickLeap(phasePack[0], bossP.feet, 0.016f);
        EXPECT(phasePack[0].leaping);
        phasePack[0].combat.health = 20;
        phasePack[0].bossPhase = 3;
        phasePack[0].bossTransition = 0;
        phasePack[0].spitCooldown = 0;
        phasePack[0].aware = true;
        phasePack[0].body.feet = {40.5f, 1.01f, 40.5f};
        bossP.feet = {48.5f, 1.01f, 40.5f};
        bossSpits.clear();
        updateZombie(phasePack[0], bossP, 0.016f, &bossSpits, &phasePack);
        EXPECT((int)bossSpits.size() == 3);
        for (const Bullet& b : bossSpits) EXPECT(b.hostile);
        phasePack[0].combat.health = 60;
        phasePack[0].bossPhase = 1;
        phasePack[0].bossTransition = 0;
        phasePack[0].combat.invulnerable = 0;
        std::vector<Zombie> transPack;
        transPack.push_back(phasePack[0]);
        updateZombie(transPack[0], bossP, 0.016f, &bossSpits, &transPack);
        EXPECT(transPack[0].bossTransition > 0);
        float transLeft = transPack[0].bossTransition;
        updateZombie(transPack[0], bossP, 0.5f, &bossSpits, &transPack);
        EXPECT(transPack[0].bossTransition < transLeft);
        for (int i = 0; i < 20; i++) updateZombie(transPack[0], bossP, 0.2f, &bossSpits, &transPack);
        EXPECT(transPack[0].bossTransition == 0);
        EXPECT(transPack[0].bossPhase == 2);
        std::vector<Vertex> gunMesh, shotMesh;
        Mat4 id{};
        id.m[0] = id.m[5] = id.m[10] = id.m[15] = 1.0f;
        pushGun(gunMesh, id);
        pushShotgun(shotMesh, id);
        EXPECT(shotMesh.size() > 0);
        Zombie bossMesh = spawnZombie({5.5f, 1, 5.5f}, KIND_BOSS);
        dressZombie(bossMesh, KIND_BOSS, 40, 3);
        bossMesh.bossPhase = 3;
        std::vector<Vertex> bossVerts;
        pushZombie(bossVerts, bossMesh);
        EXPECT(bossVerts.size() > 0);
    }

    {
        AudioClip wav;
        EXPECT(loadWavPcm16("assets/audio/shot.wav", wav));
        EXPECT(wav.samples.size() > 100);
        EXPECT(loadWavPcm16("assets/audio/vila.wav", wav));
        EXPECT(wav.samples.size() > 10000);
    }

    {
        EXPECT(pauseButtonAt(0, 0) == PAUSE_CONTINUE);
        EXPECT(pauseButtonAt(0, 0.18f) == PAUSE_QUIT);
        EXPECT(pauseButtonAt(0.9f, 0) == -1);
        EXPECT(pauseCursorWrap(0, 1) == PAUSE_QUIT);
        EXPECT(pauseCursorWrap(1, 1) == PAUSE_CONTINUE);
        EXPECT(pauseNdcX(960, 1920) == 0.0f);
        EXPECT(pauseNdcY(0, 1080) == -1.0f);
    }

    printf(failures ? "%d falha(s)\n" : "tudo ok\n", failures);
    return failures != 0;
}
