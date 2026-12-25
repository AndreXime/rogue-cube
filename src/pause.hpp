#pragma once

constexpr int PAUSE_CONTINUE = 0;
constexpr int PAUSE_QUIT = 1;

inline float pauseBtnLeft() { return -0.36f; }
inline float pauseBtnRight() { return 0.36f; }
inline float pauseBtnTop(int row) { return -0.10f + (float)row * 0.20f; }
inline float pauseBtnBottom(int row) { return pauseBtnTop(row) + 0.16f; }

inline int pauseButtonAt(float ndcX, float ndcY) {
    if (ndcX < pauseBtnLeft() || ndcX > pauseBtnRight()) return -1;
    for (int i = 0; i < 2; i++)
        if (ndcY >= pauseBtnTop(i) && ndcY <= pauseBtnBottom(i)) return i;
    return -1;
}

inline int pauseCursorWrap(int cursor, int delta) { return (cursor + delta % 2 + 2) % 2; }

inline float pauseNdcX(int px, uint32_t width) { return 2.0f * (float)px / (float)width - 1.0f; }
inline float pauseNdcY(int py, uint32_t height) { return 2.0f * (float)py / (float)height - 1.0f; }
