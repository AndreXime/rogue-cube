#pragma once

#include "world.hpp"

#include <cstring>

struct PathCell {
    int x, y, z;
};

inline bool zombieFits(int x, int y, int z) {
    return y >= 0 && y + 1 < WORLD_Y && insideWorld(x, y, z) &&
           !isSolid(blockAt(x, y, z)) && !isSolid(blockAt(x, y + 1, z));
}

inline bool zombieCanStand(int x, int y, int z) {
    return zombieFits(x, y, z) && isSolid(blockAt(x, y - 1, z));
}

// BFS na grade: anda, sobe 1 bloco e desce até 3. Devolve o próximo cell, não o caminho inteiro.
inline bool findZombieStep(PathCell start, PathCell goal, PathCell& next) {
    if (!zombieCanStand(start.x, start.y, start.z)) return false;
    if (start.x == goal.x && start.z == goal.z && std::abs(start.y - goal.y) <= 1) {
        next = start;
        return true;
    }

    static uint16_t seen[WORLD_X][WORLD_Y][WORLD_Z];
    static uint8_t parentX[WORLD_X][WORLD_Y][WORLD_Z];
    static uint8_t parentY[WORLD_X][WORLD_Y][WORLD_Z];
    static uint8_t parentZ[WORLD_X][WORLD_Y][WORLD_Z];
    static uint16_t stamp = 1;
    if (++stamp == 0) {
        std::memset(seen, 0, sizeof seen);
        stamp = 1;
    }

    PathCell queue[4096];
    int head = 0, tail = 0;
    queue[tail++] = start;
    seen[start.x][start.y][start.z] = stamp;

    const int dx[8] = {1, -1, 0, 0, 1, 1, -1, -1};
    const int dz[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    const int drops[5] = {0, 1, -1, -2, -3};
    PathCell best = start;
    int bestScore = std::abs(start.x - goal.x) + std::abs(start.z - goal.z) + std::abs(start.y - goal.y) * 2;
    bool reached = false;
    PathCell reachedCell = start;

    while (head < tail && tail < 4000) {
        PathCell at = queue[head++];
        int score = std::abs(at.x - goal.x) + std::abs(at.z - goal.z) + std::abs(at.y - goal.y) * 2;
        if (score < bestScore) {
            bestScore = score;
            best = at;
        }
        if (at.x == goal.x && at.z == goal.z && std::abs(at.y - goal.y) <= 1) {
            reached = true;
            reachedCell = at;
            break;
        }
        for (int dir = 0; dir < 8; dir++)
            for (int drop : drops) {
                int nx = at.x + dx[dir], ny = at.y + drop, nz = at.z + dz[dir];
                if (!insideWorld(nx, ny, nz) || seen[nx][ny][nz] == stamp) continue;
                if (!zombieCanStand(nx, ny, nz)) continue;
                if (drop == 1 && isSolid(blockAt(at.x, at.y + 1, at.z))) continue;
                // Diagonal não corta o canto de uma parede.
                if (dx[dir] != 0 && dz[dir] != 0) {
                    if (!zombieFits(at.x + dx[dir], at.y, at.z) || !zombieFits(at.x, at.y, at.z + dz[dir])) continue;
                }
                seen[nx][ny][nz] = stamp;
                parentX[nx][ny][nz] = (uint8_t)at.x;
                parentY[nx][ny][nz] = (uint8_t)at.y;
                parentZ[nx][ny][nz] = (uint8_t)at.z;
                queue[tail++] = {nx, ny, nz};
                if (tail >= 4096) break;
            }
    }

    PathCell at = reached ? reachedCell : best;
    if (at.x == start.x && at.y == start.y && at.z == start.z) return false;
    // Volta até o passo logo depois da origem.
    for (int guard = 0; guard < 512; guard++) {
        PathCell parent{parentX[at.x][at.y][at.z], parentY[at.x][at.y][at.z], parentZ[at.x][at.y][at.z]};
        if (parent.x == start.x && parent.y == start.y && parent.z == start.z) {
            next = at;
            return true;
        }
        if (seen[parent.x][parent.y][parent.z] != stamp) break;
        at = parent;
    }
    next = at;
    return true;
}
