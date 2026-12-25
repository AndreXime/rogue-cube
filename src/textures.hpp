#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

enum TextureLayer : uint8_t {
    TEX_GRASS_TOP, TEX_GRASS_SIDE, TEX_DIRT, TEX_STONE, TEX_SAND,
    TEX_LOG_SIDE, TEX_LOG_TOP, TEX_LEAVES, TEX_PLANKS, TEX_GLASS, TEX_WATER,
    TEX_CAMPFIRE_SIDE, TEX_CAMPFIRE_TOP,
    TEX_SWORD, TEX_SWORD_ICON, TEX_GUN, TEX_GUN_ICON,
    TEX_ZOMBIE_FACE, TEX_ZOMBIE_SKIN, TEX_ZOMBIE_SHIRT, TEX_ZOMBIE_PANTS,
    TEX_HEART, TEX_HEART_EMPTY,
    TEX_FONT
};

constexpr int FONT_FIRST = 32;
constexpr int FONT_GLYPHS = 96;
constexpr int TEXTURE_COUNT = TEX_FONT + FONT_GLYPHS;

constexpr int TEXTURE_SIZE = 16;

inline float texelNoise(int layer, int x, int y, int salt = 0) {
    uint32_t h = (uint32_t)layer * 374761393u + (uint32_t)x * 668265263u +
                 (uint32_t)y * 2246822519u + (uint32_t)salt * 3266489917u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (float)(h & 0xFFFF) / 65535.0f;
}

struct Rgba {
    float r, g, b, a;
};

inline Rgba tint(float r, float g, float b, float brightness) {
    return {r * brightness, g * brightness, b * brightness, 1.0f};
}

inline uint64_t packGlyph(uint8_t r0, uint8_t r1, uint8_t r2, uint8_t r3, uint8_t r4, uint8_t r5, uint8_t r6) {
    uint8_t rows[7] = {r0, r1, r2, r3, r4, r5, r6};
    uint64_t bits = 0;
    for (int i = 0; i < 7; i++) bits |= (uint64_t)(rows[i] & 31u) << (i * 5);
    return bits;
}

inline uint64_t fontGlyph(char ch) {
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    switch (ch) {
        case '0': return packGlyph(0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E);
        case '1': return packGlyph(0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E);
        case '2': return packGlyph(0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F);
        case '3': return packGlyph(0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E);
        case '4': return packGlyph(0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02);
        case '5': return packGlyph(0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E);
        case '6': return packGlyph(0x0E, 0x10, 0x10, 0x1E, 0x11, 0x11, 0x0E);
        case '7': return packGlyph(0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08);
        case '8': return packGlyph(0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E);
        case '9': return packGlyph(0x0E, 0x11, 0x11, 0x0F, 0x01, 0x01, 0x0E);
        case 'A': return packGlyph(0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11);
        case 'B': return packGlyph(0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E);
        case 'C': return packGlyph(0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E);
        case 'D': return packGlyph(0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C);
        case 'E': return packGlyph(0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F);
        case 'F': return packGlyph(0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10);
        case 'G': return packGlyph(0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F);
        case 'H': return packGlyph(0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11);
        case 'I': return packGlyph(0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E);
        case 'J': return packGlyph(0x01, 0x01, 0x01, 0x01, 0x11, 0x11, 0x0E);
        case 'K': return packGlyph(0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11);
        case 'L': return packGlyph(0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F);
        case 'M': return packGlyph(0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11);
        case 'N': return packGlyph(0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11);
        case 'O': return packGlyph(0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E);
        case 'P': return packGlyph(0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10);
        case 'Q': return packGlyph(0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D);
        case 'R': return packGlyph(0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11);
        case 'S': return packGlyph(0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E);
        case 'T': return packGlyph(0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04);
        case 'U': return packGlyph(0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E);
        case 'V': return packGlyph(0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04);
        case 'W': return packGlyph(0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11);
        case 'X': return packGlyph(0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11);
        case 'Y': return packGlyph(0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04);
        case 'Z': return packGlyph(0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F);
        case '.': return packGlyph(0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C);
        case ':': return packGlyph(0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00);
        case '-': return packGlyph(0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00);
        case '+': return packGlyph(0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00);
        case '/': return packGlyph(0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10);
        default: return 0;
    }
}

inline bool fontPixel(char ch, int x, int y) {
    if (x < 0 || x > 4 || y < 0 || y > 6) return false;
    return (fontGlyph(ch) & (1ull << (y * 5 + (4 - x)))) != 0;
}

// Linha 0 é o topo da textura.
inline Rgba texel(int layer, int x, int y) {
    float n = texelNoise(layer, x, y);
    Rgba grass = tint(0.36f, 0.62f, 0.22f, 0.8f + 0.35f * n);
    Rgba dirt = tint(0.53f, 0.37f, 0.24f, 0.8f + 0.4f * n);
    Rgba bark = tint(0.40f, 0.29f, 0.17f, 0.7f + 0.3f * texelNoise(layer, x, 0, 1) + 0.1f * n);
    switch (layer) {
        case TEX_GRASS_TOP: return grass;
        case TEX_GRASS_SIDE: return y < 3 + (int)(texelNoise(layer, x, 0, 1) * 2.0f) ? grass : dirt;
        case TEX_DIRT: return dirt;
        case TEX_STONE: return tint(0.5f, 0.5f, 0.5f, 0.7f + 0.2f * n + 0.2f * texelNoise(layer, x / 3, y / 2, 2));
        case TEX_SAND: return tint(0.86f, 0.80f, 0.58f, 0.9f + 0.15f * n);
        case TEX_LOG_SIDE: return bark;
        case TEX_LOG_TOP: {
            float ring = std::max(std::abs(x - 7.5f), std::abs(y - 7.5f));
            if (ring > 6.5f) return bark;
            return tint(0.70f, 0.55f, 0.33f, ((int)ring % 2 ? 0.85f : 1.0f) * (0.9f + 0.1f * n));
        }
        case TEX_LEAVES:
            if (texelNoise(layer, x, y, 4) < 0.22f) return {0, 0, 0, 0};
            return tint(0.22f, 0.50f, 0.15f, 0.65f + 0.5f * n);
        case TEX_PLANKS: {
            int board = y / 4;
            bool seam = y % 4 == 3 || x == (board % 2 ? 4 : 12);
            return tint(0.70f, 0.55f, 0.33f, (seam ? 0.65f : 0.9f) + 0.12f * n);
        }
        case TEX_GLASS: {
            bool frame = x == 0 || y == 0 || x == 15 || y == 15;
            bool glare = (x - y == 3 || x - y == 4) && x > 5 && x < 12;
            return frame || glare ? Rgba{0.85f, 0.93f, 0.97f, 1.0f} : Rgba{0, 0, 0, 0};
        }
        case TEX_WATER: {
            Rgba water = tint(0.22f, 0.42f, 0.86f, 0.85f + 0.15f * n);
            water.a = 0.7f;
            return water;
        }
        case TEX_CAMPFIRE_TOP: {
            float dx = (float)x - 7.5f, dy = (float)y - 7.5f;
            float r = std::sqrt(dx * dx + dy * dy);
            bool logA = std::abs(x - y) <= 1 && x >= 2 && x <= 13;
            bool logB = std::abs(x + y - 15) <= 1 && x >= 2 && x <= 13;
            if (r > 7.3f) return tint(0.22f, 0.18f, 0.14f, 0.75f + 0.1f * n);
            if (logA || logB) return tint(0.38f, 0.22f, 0.10f, 0.7f + 0.2f * n);
            if (r < 2.0f) return tint(1.0f, 0.92f, 0.45f, 1.05f);
            if (r < 4.2f) return tint(0.95f, 0.45f, 0.08f, 0.9f + 0.2f * n);
            return tint(0.12f, 0.10f, 0.08f, 0.7f + 0.15f * n);
        }
        case TEX_CAMPFIRE_SIDE: {
            if (y >= 12) return tint(0.36f, 0.22f, 0.10f, 0.65f + 0.2f * texelNoise(layer, x, 0, 1));
            bool core = x >= 6 && x <= 9 && y >= 5 && y <= 11;
            bool wick = (x == 4 || x == 11) && y >= 3 && y <= 10 && n > 0.35f;
            if (core) return tint(1.0f, 0.88f, 0.35f, 1.0f);
            if (wick) return tint(0.98f, 0.55f, 0.12f, 0.95f);
            float rise = 1.0f - (float)y / 12.0f;
            return tint(0.92f, 0.28f + 0.35f * rise, 0.05f, 0.75f + 0.35f * n * rise);
        }
        case TEX_SWORD: {
            bool edge = x <= 1 || x >= 14;
            return tint(0.72f, 0.80f, 0.86f, (edge ? 0.7f : 1.0f) * (0.9f + 0.1f * n));
        }
        case TEX_SWORD_ICON: {
            int d = x - (15 - y);
            bool blade = std::abs(d) <= 1 && y <= 11 && x >= 3;
            bool tip = y + x == 15 && y <= 4;
            bool guard = y >= 10 && y <= 11 && x >= 4 && x <= 11;
            bool handle = y >= 12 && x >= 6 && x <= 8;
            if (tip || blade) return tint(0.78f, 0.84f, 0.90f, 0.9f + 0.1f * n);
            if (guard) return tint(0.45f, 0.45f, 0.48f, 1);
            if (handle) return tint(0.40f, 0.29f, 0.17f, 1);
            return {0, 0, 0, 0};
        }
        case TEX_GUN: return tint(0.22f, 0.22f, 0.24f, 0.85f + 0.15f * n);
        case TEX_GUN_ICON: {
            bool barrel = y >= 5 && y <= 7 && x >= 2 && x <= 13;
            bool body = y >= 6 && y <= 10 && x >= 6 && x <= 12;
            bool handle = y >= 10 && y <= 14 && x >= 8 && x <= 11;
            if (barrel || body) return tint(0.28f, 0.28f, 0.30f, 1);
            if (handle) return tint(0.40f, 0.29f, 0.17f, 1);
            return {0, 0, 0, 0};
        }
        case TEX_ZOMBIE_SKIN: {
            float blotch = texelNoise(layer, x / 2, y / 2, 3);
            if (n < 0.07f) return tint(0.22f, 0.16f, 0.10f, 0.85f);
            if (blotch > 0.82f) return tint(0.30f, 0.38f, 0.18f, 0.7f + 0.15f * n);
            return tint(0.30f, 0.46f, 0.22f, 0.78f + 0.22f * n);
        }
        case TEX_ZOMBIE_FACE: {
            Rgba flesh = tint(0.30f, 0.46f, 0.22f, 0.82f + 0.18f * n);
            bool hair = y <= 2 || (y == 3 && ((x + y) % 3 != 1));
            bool brow = y == 4 && x >= 2 && x <= 13;
            bool leftSocket = x >= 2 && x <= 6 && y >= 5 && y <= 8;
            bool rightSocket = x >= 9 && x <= 13 && y >= 6 && y <= 9;
            bool leftEye = x >= 3 && x <= 5 && y >= 6 && y <= 7;
            bool rightEye = x >= 10 && x <= 12 && y >= 7 && y <= 8;
            bool pupil = (x == 4 && y == 6) || (x == 11 && y == 8);
            bool scar = x >= 12 && y >= 9 && y <= 13 && x - 12 == y - 9;
            bool nose = (x == 7 || x == 8) && y == 10;
            bool lip = y == 11 && x >= 4 && x <= 11;
            bool mouth = y >= 12 && y <= 13 && x >= 5 && x <= 10;
            bool tooth = y == 12 && (x == 6 || x == 8 || x == 10);
            if (pupil) return {0.04f, 0.02f, 0.02f, 1};
            if (leftEye || rightEye) return tint(0.62f, 0.14f, 0.10f, 1);
            if (leftSocket || rightSocket) return tint(0.08f, 0.10f, 0.06f, 0.9f);
            if (tooth) return tint(0.82f, 0.76f, 0.52f, 1);
            if (mouth) return tint(0.16f, 0.06f, 0.06f, 1);
            if (lip || nose) return tint(0.22f, 0.32f, 0.16f, 0.75f);
            if (scar) return tint(0.38f, 0.16f, 0.12f, 0.9f);
            if (brow) return tint(0.18f, 0.28f, 0.12f, 0.8f);
            if (hair) return tint(0.14f, 0.22f, 0.10f, 0.72f + 0.18f * n);
            if (texelNoise(layer, x, y, 9) < 0.08f) return tint(0.22f, 0.16f, 0.10f, 0.85f);
            return flesh;
        }
        case TEX_ZOMBIE_SHIRT: {
            bool collar = y <= 1;
            bool stitch = y == 7 && x % 2 == 0;
            bool button = x == 8 && (y == 4 || y == 9);
            bool rip = ((x == 3 || x == 12) && y >= 3 && y <= 13 && n > 0.28f) ||
                       (x >= 6 && x <= 8 && y >= 11 && y <= 14 && n > 0.45f);
            bool dirt = y >= 14;
            if (rip) return tint(0.28f, 0.42f, 0.20f, 0.8f + 0.15f * n);
            if (button) return tint(0.45f, 0.38f, 0.22f, 1);
            if (stitch) return tint(0.12f, 0.16f, 0.14f, 1);
            if (collar) return tint(0.18f, 0.28f, 0.26f, 0.7f);
            if (dirt) return tint(0.20f, 0.28f, 0.22f, 0.65f + 0.15f * n);
            return tint(0.22f, 0.42f, 0.40f, 0.78f + 0.18f * n);
        }
        case TEX_ZOMBIE_PANTS: {
            bool belt = y <= 1;
            bool buckle = y <= 1 && x >= 6 && x <= 9;
            bool seam = x == 7 || x == 8;
            bool knee = y >= 8 && y <= 10 && n > 0.55f;
            bool cuff = y >= 14;
            bool rip = x >= 10 && x <= 12 && y >= 4 && y <= 7 && n > 0.4f;
            if (buckle) return tint(0.42f, 0.36f, 0.18f, 1);
            if (belt) return tint(0.14f, 0.10f, 0.08f, 1);
            if (rip) return tint(0.28f, 0.42f, 0.20f, 0.8f);
            if (cuff || knee) return tint(0.16f, 0.14f, 0.12f, 0.7f + 0.15f * n);
            if (seam) return tint(0.12f, 0.12f, 0.16f, 0.75f);
            return tint(0.22f, 0.20f, 0.16f, 0.75f + 0.2f * n);
        }
        case TEX_HEART:
        case TEX_HEART_EMPTY: {
            // Coração em pixel art: duas lóbulos em cima e ponta embaixo.
            int dx = x - 8, dy = y - 6;
            bool pixel = (dy < 0 && ((dx + 4) * (dx + 4) + (dy + 2) * (dy + 2) < 18 ||
                                     (dx - 4) * (dx - 4) + (dy + 2) * (dy + 2) < 18)) ||
                         (dy >= 0 && std::abs(dx) + dy < 8);
            if (!pixel) return {0, 0, 0, 0};
            if (layer == TEX_HEART_EMPTY) return tint(0.15f, 0.12f, 0.12f, 0.9f);
            return tint(0.82f, 0.16f, 0.16f, 0.9f + 0.1f * n);
        }
        default: {
            if (layer >= TEX_FONT && layer < TEXTURE_COUNT) {
                char ch = (char)(FONT_FIRST + (layer - TEX_FONT));
                int col = (x - 2) * 5 / (TEXTURE_SIZE - 4);
                int row = (y - 1) * 7 / (TEXTURE_SIZE - 2);
                if (fontPixel(ch, col, row)) return {0.95f, 0.92f, 0.82f, 1};
                return {0, 0, 0, 0};
            }
            return {1, 0, 1, 1};
        }
    }
}

inline std::vector<uint8_t> generateTextures() {
    std::vector<uint8_t> pixels;
    pixels.reserve(TEXTURE_COUNT * TEXTURE_SIZE * TEXTURE_SIZE * 4);
    auto toByte = [](float v) { return (uint8_t)(std::clamp(v, 0.0f, 1.0f) * 255.0f); };
    for (int layer = 0; layer < TEXTURE_COUNT; layer++)
        for (int y = 0; y < TEXTURE_SIZE; y++)
            for (int x = 0; x < TEXTURE_SIZE; x++) {
                Rgba c = texel(layer, x, y);
                pixels.insert(pixels.end(), {toByte(c.r), toByte(c.g), toByte(c.b), toByte(c.a)});
            }
    return pixels;
}
