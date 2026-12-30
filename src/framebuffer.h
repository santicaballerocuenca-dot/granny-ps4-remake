#pragma once
#include <stdint.h>
#include "types.h"

enum PS4IconType : int {
    ICON_CROSS = 0,
    ICON_CIRCLE = 1,
    ICON_SQUARE = 2,
    ICON_TRIANGLE = 3,
    ICON_L1 = 4,
    ICON_R1 = 5,
    ICON_L2 = 6,
    ICON_R2 = 7,
    ICON_OPT = 8
};

class PS4Framebuffer {
public:
    bool Init();
    void Shutdown();
    uint32_t* BeginFrame();
    void EndFrame();

    void Clear(uint32_t color);
    void FillRect(int x, int y, int w, int h, uint32_t color);
    void FillRectAlpha(int x, int y, int w, int h, uint32_t color, uint8_t alpha);
    void DrawRectBorder(int x, int y, int w, int h, int thickness, uint32_t color);
    void DrawBloodVignette(const Viewport& vp, float intensity);
    void DrawText(int x, int y, const char* text, uint32_t color, int scale = 2);
    void DrawTextCentered(int cx, int y, const char* text, uint32_t color, int scale = 2);
    void DrawPS4Icon(int x, int y, int size, PS4IconType icon);
    void DrawPS4Prompt(int x, int y, int iconSize, PS4IconType icon, const char* label, uint32_t color);

    inline uint32_t* GetPixels() const { return m_curBuf; }

private:
    int m_videoHandle = -1;
    int m_curBufferIdx = 0;
    uint32_t* m_buffers[2] = { nullptr, nullptr };
    uint32_t* m_curBuf = nullptr;
    void* m_eq = nullptr;
    uint64_t m_flipArg = 0;
};
