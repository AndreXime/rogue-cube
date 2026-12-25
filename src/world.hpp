#pragma once

#include "math.hpp"
#include "textures.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

enum Block : uint8_t { AIR, GRASS, DIRT, STONE, SAND, LOG, LOG_X, LOG_Z, LEAVES, PLANKS, GLASS, WATER, CAMPFIRE };

constexpr int CHUNK_SIZE = 16;
constexpr int CHUNKS_X = 5, CHUNKS_Z = 5;
constexpr int WORLD_X = CHUNK_SIZE * CHUNKS_X, WORLD_Y = 32, WORLD_Z = CHUNK_SIZE * CHUNKS_Z;
constexpr int FLOOR_Y = 1;
constexpr int WALL_MARGIN = 10;
constexpr int WALL_MIN = WALL_MARGIN, WALL_MAX = WORLD_X - WALL_MARGIN - 1;
constexpr int BUILDING_GAP = 4;

inline uint8_t world[WORLD_X][WORLD_Y][WORLD_Z];
inline bool chunkDirty[CHUNKS_X][CHUNKS_Z];

inline bool insideWorld(int x, int y, int z) {
    return x >= 0 && y >= 0 && z >= 0 && x < WORLD_X && y < WORLD_Y && z < WORLD_Z;
}

inline uint8_t blockAt(int x, int y, int z) {
    return insideWorld(x, y, z) ? world[x][y][z] : (uint8_t)AIR;
}

inline bool isTransparent(uint8_t block) { return block == AIR || block == LEAVES || block == GLASS || block == WATER; }
inline bool isSolid(uint8_t block) { return block != AIR && block != WATER; }

// A malha de um bloco depende dos vizinhos (faces e AO), então a edição pode afetar os chunks ao redor.
inline void setBlock(int x, int y, int z, uint8_t block) {
    world[x][y][z] = block;
    for (int dx = -1; dx <= 1; dx++)
        for (int dz = -1; dz <= 1; dz++)
            if (insideWorld(x + dx, y, z + dz)) chunkDirty[(x + dx) / CHUNK_SIZE][(z + dz) / CHUNK_SIZE] = true;
}

// ---------- Vila / arena ----------

inline void fillBox(int x0, int y0, int z0, int x1, int y1, int z1, uint8_t block) {
    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);
    if (z0 > z1) std::swap(z0, z1);
    for (int x = x0; x <= x1; x++)
        for (int y = y0; y <= y1; y++)
            for (int z = z0; z <= z1; z++)
                if (insideWorld(x, y, z)) world[x][y][z] = block;
}

inline void plantTree(int x, int y, int z) {
    int trunkHeight = 4;
    for (int dy = trunkHeight - 2; dy <= trunkHeight + 1; dy++) {
        int radius = dy >= trunkHeight ? 1 : 2;
        for (int dx = -radius; dx <= radius; dx++)
            for (int dz = -radius; dz <= radius; dz++) {
                bool corner = std::abs(dx) == radius && std::abs(dz) == radius;
                if (corner && radius > 1) continue;
                int lx = x + dx, ly = y + dy, lz = z + dz;
                if (insideWorld(lx, ly, lz) && world[lx][ly][lz] == AIR) world[lx][ly][lz] = LEAVES;
            }
    }
    for (int dy = 0; dy < trunkHeight; dy++)
        if (insideWorld(x, y + dy, z)) world[x][y + dy][z] = LOG;
}

inline bool outsideWall(int x, int z) {
    return x < WALL_MIN || x > WALL_MAX || z < WALL_MIN || z > WALL_MAX;
}

inline bool spawnLane(int x, int z) {
    int mid = WORLD_X / 2;
    if (z < WALL_MIN || z > WALL_MAX) return std::abs(x - mid) <= 1;
    if (x < WALL_MIN || x > WALL_MAX) return std::abs(z - mid) <= 1;
    return false;
}

inline float wallFogAmount(float x, float z) {
    float outside = std::max(std::max((float)WALL_MIN - x, x - (float)WALL_MAX),
                             std::max((float)WALL_MIN - z, z - (float)WALL_MAX));
    if (outside <= 0.0f) return 0.0f;
    float t = std::min(1.0f, std::ceil(outside) / (float)WALL_MARGIN);
    return std::min(1.0f, 0.24f + t * 0.50f + t * t * 0.26f);
}

inline unsigned worldHash(int x, int z, unsigned salt) {
    unsigned h = (unsigned)(x * 374761393 + z * 668265263 + (int)salt);
    h ^= h >> 13;
    h *= 1274126177u;
    return h;
}

inline void scatterOuterTerrain() {
    for (int x = 0; x < WORLD_X; x++)
        for (int z = 0; z < WORLD_Z; z++) {
            if (!outsideWall(x, z) || spawnLane(x, z)) continue;
            unsigned h = worldHash(x, z, 19);
            uint8_t mound = AIR;
            if ((h & 7) == 0) mound = DIRT;
            else if ((h & 15) == 1) mound = STONE;
            else if ((h & 31) == 2) mound = SAND;
            if (mound == AIR) continue;
            world[x][FLOOR_Y][z] = mound == SAND ? SAND : DIRT;
            if (((h >> 4) & 3) == 0) world[x][FLOOR_Y + 1][z] = mound;
        }
}

inline void plantRimTrees() {
    auto tryPlant = [&](int x, int z) {
        if (spawnLane(x, z) || !outsideWall(x, z)) return;
        plantTree(x, FLOOR_Y + 1, z);
    };
    tryPlant(2, 2);
    tryPlant(2, 12);
    tryPlant(WORLD_X - 3, 2);
    tryPlant(WORLD_X - 3, WORLD_Z - 3);
    tryPlant(2, WORLD_Z - 3);
    for (int i = 4; i < WORLD_X - 4; i += 8) {
        tryPlant(2, i);
        tryPlant(5, i);
        tryPlant(WORLD_X - 3, i);
        tryPlant(WORLD_X - 6, i);
        tryPlant(i, 2);
        tryPlant(i, 5);
        tryPlant(i, WORLD_Z - 3);
        tryPlant(i, WORLD_Z - 6);
    }
}

inline void buildShell(int x, int z, int width, int depth, int wallBottom, int wallTop, uint8_t wall,
                       uint8_t corner) {
    int x1 = x + width - 1, z1 = z + depth - 1;
    fillBox(x, FLOOR_Y, z, x1, FLOOR_Y, z1, PLANKS);
    for (int y = wallBottom; y <= wallTop; y++) {
        fillBox(x, y, z, x1, y, z, wall);
        fillBox(x, y, z1, x1, y, z1, wall);
        fillBox(x, y, z, x, y, z1, wall);
        fillBox(x1, y, z, x1, y, z1, wall);
        world[x][y][z] = world[x1][y][z] = world[x][y][z1] = world[x1][y][z1] = corner;
    }
}

inline void punchRect(int x0, int y0, int z0, int x1, int y1, int z1) {
    fillBox(x0, y0, z0, x1, y1, z1, AIR);
}

inline void glassRow(int x0, int y, int z0, int x1, int z1, int skipX0, int skipZ0, int skipX1, int skipZ1) {
    auto window = [&](int wx, int wz) {
        if (wx >= skipX0 && wx <= skipX1 && wz >= skipZ0 && wz <= skipZ1) return;
        world[wx][y][wz] = GLASS;
    };
    for (int i = x0 + 2; i <= x1 - 2; i += 2) {
        window(i, z0);
        window(i, z1);
    }
    for (int i = z0 + 2; i <= z1 - 2; i += 2) {
        window(x0, i);
        window(x1, i);
    }
}

inline void fillStairSlice(int x, int y, int z, int dx, int /*dz*/, int wide, uint8_t block) {
    if (dx == 0) fillBox(x, y, z, x + wide - 1, y, z, block);
    else fillBox(x, y, z, x, y, z + wide - 1, block);
}

// Degraus de 1 bloco. O último é o patamar no piso. `wide` é o eixo perpendicular à subida.
inline void buildStairs(int x, int y, int z, int dx, int dz, int steps, int wide) {
    for (int i = 0; i < steps; i++)
        fillStairSlice(x + dx * i, y + i, z + dz * i, dx, dz, wide, PLANKS);
}

inline void punchStairwell(int x, int floorY, int z, int dx, int dz, int steps, int wide) {
    for (int i = 0; i < steps - 1; i++)
        fillStairSlice(x + dx * i, floorY, z + dz * i, dx, dz, wide, AIR);
}

inline int fillInnerRing(int x0, int z0, int x1, int z1, int* xs, int* zs) {
    int n = 0;
    for (int sx = x0; sx <= x1; sx++) {
        xs[n] = sx;
        zs[n++] = z0;
    }
    for (int sz = z0 + 1; sz <= z1; sz++) {
        xs[n] = x1;
        zs[n++] = sz;
    }
    for (int sx = x1 - 1; sx >= x0; sx--) {
        xs[n] = sx;
        zs[n++] = z1;
    }
    for (int sz = z1 - 1; sz >= z0 + 1; sz--) {
        xs[n] = x0;
        zs[n++] = sz;
    }
    return n;
}

// Sobrado: porta 3x3 e escada de 3 de largura até o segundo piso.
inline void buildManor(int x, int z, bool doorHighZ) {
    const int w = 11, d = 10;
    int x1 = x + w - 1, z1 = z + d - 1;
    buildShell(x, z, w, d, FLOOR_Y + 1, FLOOR_Y + 8, PLANKS, LOG);
    if (doorHighZ) fillBox(x - 1, FLOOR_Y + 9, z - 1, x1 + 1, FLOOR_Y + 9, z1, PLANKS);
    else fillBox(x - 1, FLOOR_Y + 9, z, x1 + 1, FLOOR_Y + 9, z1 + 1, PLANKS);
    fillBox(x + 1, FLOOR_Y + 4, z + 1, x1 - 1, FLOOR_Y + 4, z1 - 1, PLANKS);
    int doorZ = doorHighZ ? z1 : z;
    int doorX0 = x + 4, doorX1 = x + 6;
    punchRect(doorX0, FLOOR_Y + 1, doorZ, doorX1, FLOOR_Y + 3, doorZ);
    glassRow(x, FLOOR_Y + 2, z, x1, z1, doorX0, doorZ, doorX1, doorZ);
    glassRow(x, FLOOR_Y + 6, z, x1, z1, doorX0, doorZ, doorX1, doorZ);
    int stairZ = doorHighZ ? z + 2 : z1 - 5;
    int stairDz = doorHighZ ? 1 : -1;
    punchStairwell(x + 1, FLOOR_Y + 4, stairZ, 0, stairDz, 4, 3);
    buildStairs(x + 1, FLOOR_Y + 1, stairZ, 0, stairDz, 4, 3);
    punchRect(doorX0, FLOOR_Y + 5, doorZ, doorX1, FLOOR_Y + 6, doorZ);
    int bz0 = doorHighZ ? z1 + 1 : z - 2;
    int bz1 = doorHighZ ? z1 + 2 : z - 1;
    fillBox(x + 2, FLOOR_Y + 4, bz0, x1 - 2, FLOOR_Y + 4, bz1, PLANKS);
    fillBox(x + 2, FLOOR_Y + 5, doorHighZ ? z1 + 2 : z - 2, x1 - 2, FLOOR_Y + 5, doorHighZ ? z1 + 2 : z - 2, PLANKS);
    world[x + 2][FLOOR_Y + 5][bz0] = world[x + 2][FLOOR_Y + 5][bz1] = LOG;
    world[x1 - 2][FLOOR_Y + 5][bz0] = world[x1 - 2][FLOOR_Y + 5][bz1] = LOG;
}

// Torre de vigia: escada de 2 de largura dá a volta nas paredes internas.
inline void buildWatchtower(int x, int z, bool doorHighZ) {
    const int w = 8, d = 8;
    int x1 = x + w - 1, z1 = z + d - 1;
    int xs[64], zs[64];
    int ring = fillInnerRing(x + 1, z + 1, x1 - 1, z1 - 1, xs, zs);
    int startY = FLOOR_Y + 1;
    int deck = FLOOR_Y + 10;
    buildShell(x, z, w, d, FLOOR_Y + 1, deck, STONE, LOG);
    int doorZ = doorHighZ ? z1 : z;
    punchRect(x + 3, FLOOR_Y + 1, doorZ, x + 4, FLOOR_Y + 3, doorZ);
    fillBox(x + 1, FLOOR_Y, z + 1, x1 - 1, FLOOR_Y, z1 - 1, GRASS);
    fillBox(x - 1, deck, z - 1, x1 + 1, deck, z1 + 1, PLANKS);
    int rz0 = z + 1, rx1 = x1 - 1, rz1 = z1 - 1;
    for (int i = 0; i < ring; i++) {
        int sy = startY + (i * (deck - startY)) / (ring - 1);
        int sx = xs[i], sz = zs[i];
        int ix = sx, iz = sz;
        if (sz == rz0) iz = sz + 1;
        else if (sx == rx1) ix = sx - 1;
        else if (sz == rz1) iz = sz - 1;
        else ix = sx + 1;
        if (sy >= deck - 4 && sy < deck) {
            world[sx][deck][sz] = AIR;
            world[ix][deck][iz] = AIR;
        }
        world[sx][sy][sz] = PLANKS;
        world[ix][sy][iz] = PLANKS;
    }
    int px0 = x - 1, px1 = x1 + 1, pz0 = z - 1, pz1 = z1 + 1;
    fillBox(px0, deck + 1, pz0, px1, deck + 1, pz0, PLANKS);
    fillBox(px0, deck + 1, pz1, px1, deck + 1, pz1, PLANKS);
    fillBox(px0, deck + 1, pz0, px0, deck + 1, pz1, PLANKS);
    fillBox(px1, deck + 1, pz0, px1, deck + 1, pz1, PLANKS);
    world[px0][deck + 1][pz0] = world[px1][deck + 1][pz0] = LOG;
    world[px0][deck + 1][pz1] = world[px1][deck + 1][pz1] = LOG;
}

// Capela: janelas altas e telhado em pirâmide.
inline void buildChapel(int x, int z, bool doorHighZ) {
    const int w = 8, d = 8;
    int x1 = x + w - 1, z1 = z + d - 1;
    buildShell(x, z, w, d, FLOOR_Y + 1, FLOOR_Y + 5, PLANKS, LOG);
    int doorZ = doorHighZ ? z1 : z;
    punchRect(x + 3, FLOOR_Y + 1, doorZ, x + 4, FLOOR_Y + 3, doorZ);
    for (int side = 0; side < 2; side++) {
        int wz = side ? z1 : z;
        world[x + 1][FLOOR_Y + 2][wz] = GLASS;
        world[x + 1][FLOOR_Y + 3][wz] = GLASS;
        world[x + 6][FLOOR_Y + 2][wz] = GLASS;
        world[x + 6][FLOOR_Y + 3][wz] = GLASS;
    }
    world[x][FLOOR_Y + 2][z + 3] = GLASS;
    world[x][FLOOR_Y + 3][z + 3] = GLASS;
    world[x1][FLOOR_Y + 2][z + 3] = GLASS;
    world[x1][FLOOR_Y + 3][z + 3] = GLASS;
    for (int i = 0; i < 4; i++)
        fillBox(x + i, FLOOR_Y + 6 + i, z + i, x1 - i, FLOOR_Y + 6 + i, z1 - i, PLANKS);
    fillBox(x + 3, FLOOR_Y + 1, z + 5, x + 4, FLOOR_Y + 1, z + 6, PLANKS);
}

inline void buildWell(int cx, int cz) {
    int x0 = cx - 2, x1 = cx + 1, z0 = cz - 2, z1 = cz + 1;
    fillBox(x0, FLOOR_Y + 1, z0, x1, FLOOR_Y + 1, z1, STONE);
    for (int x = cx - 1; x <= cx; x++)
        for (int z = cz - 1; z <= cz; z++) {
            world[x][0][z] = WATER;
            world[x][FLOOR_Y][z] = WATER;
            world[x][FLOOR_Y + 1][z] = AIR;
        }
    for (int y = FLOOR_Y + 1; y <= FLOOR_Y + 3; y++) {
        world[x0][y][z0] = LOG;
        world[x1][y][z1] = LOG;
    }
    fillBox(x0, FLOOR_Y + 4, z0, x1, FLOOR_Y + 4, z1, PLANKS);
}

inline void punchGate(int x0, int z0, int x1, int z1) {
    fillBox(x0, FLOOR_Y + 1, z0, x1, FLOOR_Y + 3, z1, AIR);
}

inline Vec3 villageCenter() {
    // Ao lado do poço, no cruzamento de pedra da praça.
    return {WORLD_X / 2 + 4.5f, (float)FLOOR_Y + 1, WORLD_Z / 2 + 0.5f};
}

constexpr int CAMPFIRE_X = WALL_MIN + BUILDING_GAP + 3;
constexpr int CAMPFIRE_Z = WALL_MAX - BUILDING_GAP - 3;

inline Vec3 campfirePos() {
    return {(float)CAMPFIRE_X + 0.5f, (float)FLOOR_Y + 1, (float)CAMPFIRE_Z + 0.5f};
}

inline bool nearCampfire(Vec3 feet) {
    float dx = feet.x - campfirePos().x, dz = feet.z - campfirePos().z;
    return dx * dx + dz * dz < 3.2f * 3.2f;
}

inline void buildCampfire() {
    int fx = CAMPFIRE_X, fz = CAMPFIRE_Z;
    fillBox(fx - 2, FLOOR_Y, fz - 2, fx + 2, FLOOR_Y, fz + 2, STONE);
    world[fx][FLOOR_Y][fz] = CAMPFIRE;
    world[fx][FLOOR_Y + 1][fz] = CAMPFIRE;
    auto layX = [&](int x, int z) { world[x][FLOOR_Y + 1][z] = LOG_X; };
    auto layZ = [&](int x, int z) { world[x][FLOOR_Y + 1][z] = LOG_Z; };
    layX(fx - 2, fz - 3);
    layX(fx - 1, fz - 3);
    layX(fx + 1, fz - 3);
    layX(fx + 2, fz - 3);
    layX(fx - 2, fz + 3);
    layX(fx - 1, fz + 3);
    layX(fx + 1, fz + 3);
    layX(fx + 2, fz + 3);
    layZ(fx - 3, fz - 2);
    layZ(fx - 3, fz - 1);
    layZ(fx - 3, fz + 1);
    layZ(fx - 3, fz + 2);
    layZ(fx + 3, fz - 1);
    layZ(fx + 3, fz + 1);
}

inline Vec3 gateSpawn(int index) {
    float y = (float)FLOOR_Y + 1;
    float mid = WORLD_X / 2 + 0.5f;
    switch (index & 3) {
        case 0: return {mid, y, (float)WALL_MIN - 2.5f};
        case 1: return {mid, y, (float)WALL_MAX + 2.5f};
        case 2: return {(float)WALL_MIN - 2.5f, y, mid};
        default: return {(float)WALL_MAX + 2.5f, y, mid};
    }
}

inline void generateVillage() {
    memset(world, 0, sizeof world);
    for (int x = 0; x < WORLD_X; x++)
        for (int z = 0; z < WORLD_Z; z++) {
            world[x][0][z] = STONE;
            world[x][FLOOR_Y][z] = GRASS;
        }

    fillBox(WALL_MIN, FLOOR_Y + 1, WALL_MIN, WALL_MAX, FLOOR_Y + 4, WALL_MIN, STONE);
    fillBox(WALL_MIN, FLOOR_Y + 1, WALL_MAX, WALL_MAX, FLOOR_Y + 4, WALL_MAX, STONE);
    fillBox(WALL_MIN, FLOOR_Y + 1, WALL_MIN, WALL_MIN, FLOOR_Y + 4, WALL_MAX, STONE);
    fillBox(WALL_MAX, FLOOR_Y + 1, WALL_MIN, WALL_MAX, FLOOR_Y + 4, WALL_MAX, STONE);
    int mid = WORLD_X / 2;
    punchGate(mid - 1, WALL_MIN, mid + 1, WALL_MIN);
    punchGate(mid - 1, WALL_MAX, mid + 1, WALL_MAX);
    punchGate(WALL_MIN, mid - 1, WALL_MIN, mid + 1);
    punchGate(WALL_MAX, mid - 1, WALL_MAX, mid + 1);

    fillBox(mid - 1, FLOOR_Y, WALL_MIN, mid + 1, FLOOR_Y, WALL_MAX, STONE);
    fillBox(WALL_MIN, FLOOR_Y, mid - 1, WALL_MAX, FLOOR_Y, mid + 1, STONE);
    fillBox(mid - 3, FLOOR_Y, mid - 3, mid + 2, FLOOR_Y, mid + 2, STONE);
    buildWell(mid, mid);

    int lo = WALL_MIN + BUILDING_GAP;
    int hi = WALL_MAX - BUILDING_GAP;
    buildManor(lo + 1, lo + 1, true);
    buildWatchtower(hi - 8, lo + 1, true);
    buildChapel(hi - 7, hi - 7, false);
    buildCampfire();

    plantTree(mid - 10, FLOOR_Y + 1, mid - 10);
    plantTree(mid + 9, FLOOR_Y + 1, mid - 10);
    plantTree(mid - 10, FLOOR_Y + 1, mid + 9);
    plantTree(mid + 9, FLOOR_Y + 1, mid + 9);

    scatterOuterTerrain();
    plantRimTrees();
    plantTree(mid, FLOOR_Y + 1, WALL_MIN - 5);
    plantTree(mid, FLOOR_Y + 1, WALL_MAX + 5);
    plantTree(WALL_MIN - 5, FLOOR_Y + 1, mid);
    plantTree(WALL_MAX + 5, FLOOR_Y + 1, mid);

    for (auto& column : chunkDirty)
        for (bool& dirty : column) dirty = true;
}

// ---------- Malha ----------

struct Vertex {
    float position[3];
    float uv[2];
    float layer;  // < 0: cor sólida (HUD e contorno), usa só o shade
    float shade;
};

struct Face {
    int dx, dy, dz;
    float shade;
    float corners[4][3];
};

inline const Face FACES[6] = {
    {1, 0, 0, 0.8f, {{1, 0, 0}, {1, 1, 0}, {1, 1, 1}, {1, 0, 1}}},
    {-1, 0, 0, 0.8f, {{0, 0, 0}, {0, 0, 1}, {0, 1, 1}, {0, 1, 0}}},
    {0, 1, 0, 1.0f, {{0, 1, 0}, {0, 1, 1}, {1, 1, 1}, {1, 1, 0}}},
    {0, -1, 0, 0.5f, {{0, 0, 0}, {1, 0, 0}, {1, 0, 1}, {0, 0, 1}}},
    {0, 0, 1, 0.65f, {{0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}}},
    {0, 0, -1, 0.65f, {{0, 0, 0}, {0, 1, 0}, {1, 1, 0}, {1, 0, 0}}},
};
constexpr int SIDE_FACE = 4;

inline uint8_t faceTexture(uint8_t block, const Face& face) {
    switch (block) {
        case GRASS: return face.dy == 1 ? TEX_GRASS_TOP : face.dy == -1 ? TEX_DIRT : TEX_GRASS_SIDE;
        case DIRT: return TEX_DIRT;
        case STONE: return TEX_STONE;
        case SAND: return TEX_SAND;
        case LOG: return face.dy != 0 ? TEX_LOG_TOP : TEX_LOG_SIDE;
        case LOG_X: return face.dx != 0 ? TEX_LOG_TOP : TEX_LOG_SIDE;
        case LOG_Z: return face.dz != 0 ? TEX_LOG_TOP : TEX_LOG_SIDE;
        case LEAVES: return TEX_LEAVES;
        case PLANKS: return TEX_PLANKS;
        case WATER: return TEX_WATER;
        case CAMPFIRE: return face.dy == 1 ? TEX_CAMPFIRE_TOP : TEX_CAMPFIRE_SIDE;
        default: return TEX_GLASS;
    }
}

inline bool faceVisible(uint8_t block, uint8_t neighbor) {
    if (block == WATER) return neighbor == AIR;
    return neighbor == AIR || (isTransparent(neighbor) && neighbor != block);
}

inline bool occludesLight(int x, int y, int z) { return !isTransparent(blockAt(x, y, z)); }

// Oclusão de ambiente por vértice: conta os blocos sólidos que encostam no canto do lado de fora da face.
inline int cornerOcclusion(const int outside[3], int normalAxis, const float corner[3]) {
    int tangentA = (normalAxis + 1) % 3, tangentB = (normalAxis + 2) % 3;
    int a[3] = {outside[0], outside[1], outside[2]};
    int b[3] = {outside[0], outside[1], outside[2]};
    a[tangentA] += corner[tangentA] > 0.5f ? 1 : -1;
    b[tangentB] += corner[tangentB] > 0.5f ? 1 : -1;
    int diagonal[3] = {a[0], a[1], a[2]};
    diagonal[tangentB] = b[tangentB];
    bool sideA = occludesLight(a[0], a[1], a[2]);
    bool sideB = occludesLight(b[0], b[1], b[2]);
    bool cornerBlock = occludesLight(diagonal[0], diagonal[1], diagonal[2]);
    return sideA && sideB ? 0 : 3 - (sideA + sideB + cornerBlock);
}

// A água fica numa malha separada porque é desenhada depois, com blending e sem escrever profundidade.
struct ChunkMesh {
    std::vector<Vertex> opaque;
    std::vector<Vertex> water;
};

inline ChunkMesh buildChunkMesh(int chunkX, int chunkZ) {
    static const float AO_BRIGHTNESS[4] = {0.45f, 0.65f, 0.83f, 1.0f};
    static const int TRIANGLES[6] = {0, 1, 2, 0, 2, 3};
    static const int FLIPPED_TRIANGLES[6] = {1, 2, 3, 1, 3, 0};
    ChunkMesh mesh;
    for (int x = chunkX * CHUNK_SIZE; x < (chunkX + 1) * CHUNK_SIZE; x++)
        for (int y = 0; y < WORLD_Y; y++)
            for (int z = chunkZ * CHUNK_SIZE; z < (chunkZ + 1) * CHUNK_SIZE; z++) {
                uint8_t block = world[x][y][z];
                if (block == AIR) continue;
                std::vector<Vertex>& vertices = block == WATER ? mesh.water : mesh.opaque;
                float topHeight = block == WATER && blockAt(x, y + 1, z) != WATER ? 0.88f : 1.0f;
                for (const Face& face : FACES) {
                    int outside[3] = {x + face.dx, y + face.dy, z + face.dz};
                    if (outside[1] < 0 || !faceVisible(block, blockAt(outside[0], outside[1], outside[2]))) continue;
                    int normalAxis = face.dx ? 0 : face.dy ? 1 : 2;
                    float layer = faceTexture(block, face);
                    Vertex quad[4];
                    int occlusion[4];
                    for (int i = 0; i < 4; i++) {
                        const float* c = face.corners[i];
                        occlusion[i] = cornerOcclusion(outside, normalAxis, c);
                        float u = normalAxis == 0 ? c[2] : c[0];
                        float v = normalAxis == 1 ? c[2] : 1 - c[1];
                        quad[i] = {{x + c[0], y + c[1] * topHeight, z + c[2]}, {u, v}, layer, face.shade * AO_BRIGHTNESS[occlusion[i]]};
                    }
                    // Escolhe a diagonal do quad que não cria um degrau na interpolação do AO.
                    const int* order = occlusion[0] + occlusion[2] < occlusion[1] + occlusion[3] ? FLIPPED_TRIANGLES : TRIANGLES;
                    for (int k = 0; k < 6; k++) vertices.push_back(quad[order[k]]);
                }
            }
    auto fogQuad = [&](float ax, float ay, float az, float bx, float by, float bz, float cx, float cy, float cz, float dx,
                       float dy, float dz, float density) {
        Vertex q[4] = {
            {{ax, ay, az}, {0, 0}, -8, density},
            {{bx, by, bz}, {0, 1}, -8, density},
            {{cx, cy, cz}, {1, 1}, -8, density},
            {{dx, dy, dz}, {1, 0}, -8, density},
        };
        static const int order[6] = {0, 1, 2, 0, 2, 3};
        for (int k = 0; k < 6; k++) mesh.water.push_back(q[order[k]]);
    };
    float y0 = (float)FLOOR_Y + 1, y1 = (float)FLOOR_Y + 5;
    int x0 = chunkX * CHUNK_SIZE, x1 = x0 + CHUNK_SIZE;
    int z0 = chunkZ * CHUNK_SIZE, z1 = z0 + CHUNK_SIZE;
    auto xPlane = [&](float x, float density) {
        if (x < (float)x0 || x >= (float)x1) return;
        fogQuad(x, y0, (float)z0, x, y1, (float)z0, x, y1, (float)z1, x, y0, (float)z1, density);
    };
    auto zPlane = [&](float z, float density) {
        if (z < (float)z0 || z >= (float)z1) return;
        fogQuad((float)x0, y0, z, (float)x1, y0, z, (float)x1, y1, z, (float)x0, y1, z, density);
    };
    for (int i = 1; i <= WALL_MARGIN; i++) {
        float density = (float)i / (float)WALL_MARGIN;
        xPlane((float)WALL_MIN - i + 0.5f, density);
        xPlane((float)WALL_MAX + i + 0.5f, density);
        zPlane((float)WALL_MIN - i + 0.5f, density);
        zPlane((float)WALL_MAX + i + 0.5f, density);
        if (i < 6) continue;
        xPlane((float)WALL_MIN - i + 0.25f, density);
        xPlane((float)WALL_MAX + i + 0.25f, density);
        zPlane((float)WALL_MIN - i + 0.25f, density);
        zPlane((float)WALL_MAX + i + 0.25f, density);
    }
    return mesh;
}

// ---------- Mira ----------

struct RayHit {
    int block[3];
    int previous[3];
    float distance = 0;
};

// DDA de Amanatides e Woo: percorre exatamente as células atravessadas pelo raio.
inline bool raycast(Vec3 origin, Vec3 direction, float maxDistance, RayHit& hit) {
    int cell[3] = {}, step[3] = {};
    float nextBoundary[3], boundaryStep[3];
    for (int axis = 0; axis < 3; axis++) {
        cell[axis] = (int)std::floor(origin[axis]);
        step[axis] = direction[axis] > 0 ? 1 : -1;
        boundaryStep[axis] = direction[axis] != 0 ? std::abs(1.0f / direction[axis]) : INFINITY;
        float distanceToEdge = direction[axis] > 0 ? cell[axis] + 1 - origin[axis] : origin[axis] - cell[axis];
        nextBoundary[axis] = direction[axis] != 0 ? distanceToEdge * boundaryStep[axis] : INFINITY;
    }
    int previous[3] = {cell[0], cell[1], cell[2]};
    float traveled = 0;
    while (traveled <= maxDistance) {
        if (isSolid(blockAt(cell[0], cell[1], cell[2]))) {
            for (int axis = 0; axis < 3; axis++) {
                hit.block[axis] = cell[axis];
                hit.previous[axis] = previous[axis];
            }
            hit.distance = traveled;
            return true;
        }
        for (int axis = 0; axis < 3; axis++) previous[axis] = cell[axis];
        int axis = nextBoundary[0] < nextBoundary[1] ? (nextBoundary[0] < nextBoundary[2] ? 0 : 2)
                                                     : (nextBoundary[1] < nextBoundary[2] ? 1 : 2);
        cell[axis] += step[axis];
        traveled = nextBoundary[axis];
        nextBoundary[axis] += boundaryStep[axis];
    }
    return false;
}
