#include "framebuffer.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

#ifdef __ORBIS__
#include <orbis/VideoOut.h>
#include <orbis/libkernel.h>
#endif

static inline uint32_t BlendPixel(uint32_t dst, uint32_t src, uint8_t alpha) {
    uint32_t inv = 255 - alpha;
    uint32_t sr = (src >> 16) & 0xFF, sg = (src >> 8) & 0xFF, sb = src & 0xFF;
    uint32_t dr = (dst >> 16) & 0xFF, dg = (dst >> 8) & 0xFF, db = dst & 0xFF;
    uint32_t r = (sr * alpha + dr * inv) >> 8;
    uint32_t g = (sg * alpha + dg * inv) >> 8;
    uint32_t b = (sb * alpha + db * inv) >> 8;
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

bool PS4Framebuffer::Init() {
#ifdef __ORBIS__
    m_videoHandle = sceVideoOutOpen(ORBIS_VIDEO_USER_MAIN, ORBIS_VIDEO_OUT_BUS_MAIN, 0, nullptr);
    if (m_videoHandle < 0) return false;

    OrbisKernelEqueue eq;
    sceKernelCreateEqueue(&eq, "GrannyFlipQueue");
    sceVideoOutAddFlipEvent(eq, m_videoHandle, nullptr);
    m_eq = (void*)eq;

    size_t bufSize = (size_t)SCREEN_W * SCREEN_H * 4;
    // Align to 2MB for direct GPU memory
    size_t allocSize = ((bufSize * 2) + 0x1FFFFF) & ~0x1FFFFFull;
    off_t physAddr = 0;
    void* mapped = nullptr;

    if (sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), allocSize, 0x200000, 3, &physAddr) < 0) {
        return false;
    }
    if (sceKernelMapDirectMemory(&mapped, allocSize, 0x33, 0, physAddr, 0x200000) < 0) {
        return false;
    }

    m_buffers[0] = (uint32_t*)mapped;
    m_buffers[1] = (uint32_t*)((uint8_t*)mapped + bufSize);

    OrbisVideoOutBufferAttribute attr;
    memset(&attr, 0, sizeof(attr));
    sceVideoOutSetBufferAttribute(&attr, 0x80000000, 1, 0, SCREEN_W, SCREEN_H, SCREEN_W);

    void* addrs[2] = { m_buffers[0], m_buffers[1] };
    if (sceVideoOutRegisterBuffers(m_videoHandle, 0, addrs, 2, &attr) < 0) {
        return false;
    }
    sceVideoOutSetFlipRate(m_videoHandle, 0); // 60Hz
    m_curBufferIdx = 0;
    m_curBuf = m_buffers[0];
    return true;
#else
    m_buffers[0] = (uint32_t*)calloc(SCREEN_W * SCREEN_H, sizeof(uint32_t));
    m_buffers[1] = (uint32_t*)calloc(SCREEN_W * SCREEN_H, sizeof(uint32_t));
    m_curBuf = m_buffers[0];
    return true;
#endif
}

void PS4Framebuffer::Shutdown() {
#ifdef __ORBIS__
    if (m_videoHandle >= 0) {
        sceVideoOutClose(m_videoHandle);
        m_videoHandle = -1;
    }
#else
    free(m_buffers[0]);
    free(m_buffers[1]);
#endif
}

uint32_t* PS4Framebuffer::BeginFrame() {
    m_curBuf = m_buffers[m_curBufferIdx];
    return m_curBuf;
}

void PS4Framebuffer::EndFrame() {
#ifdef __ORBIS__
    sceVideoOutSubmitFlip(m_videoHandle, m_curBufferIdx, ORBIS_VIDEO_OUT_FLIP_VSYNC, m_flipArg);
    OrbisKernelEvent ev;
    int num = 0;
    sceKernelWaitEqueue((OrbisKernelEqueue)m_eq, &ev, 1, &num, nullptr);
    m_flipArg++;
    m_curBufferIdx ^= 1;
#endif
}

void PS4Framebuffer::Clear(uint32_t color) {
    uint32_t* p = m_curBuf;
    int total = SCREEN_W * SCREEN_H;
    for (int i = 0; i < total; i++) p[i] = color;
}

void PS4Framebuffer::FillRect(int x, int y, int w, int h, uint32_t color) {
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = (x + w) > SCREEN_W ? SCREEN_W : (x + w);
    int y1 = (y + h) > SCREEN_H ? SCREEN_H : (y + h);
    for (int yy = y0; yy < y1; yy++) {
        uint32_t* row = m_curBuf + yy * SCREEN_W;
        for (int xx = x0; xx < x1; xx++) row[xx] = color;
    }
}

void PS4Framebuffer::FillRectAlpha(int x, int y, int w, int h, uint32_t color, uint8_t alpha) {
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = (x + w) > SCREEN_W ? SCREEN_W : (x + w);
    int y1 = (y + h) > SCREEN_H ? SCREEN_H : (y + h);
    for (int yy = y0; yy < y1; yy++) {
        uint32_t* row = m_curBuf + yy * SCREEN_W;
        for (int xx = x0; xx < x1; xx++) row[xx] = BlendPixel(row[xx], color, alpha);
    }
}

void PS4Framebuffer::DrawRectBorder(int x, int y, int w, int h, int t, uint32_t color) {
    FillRect(x, y, w, t, color);
    FillRect(x, y + h - t, w, t, color);
    FillRect(x, y, t, h, color);
    FillRect(x + w - t, y, t, h, color);
}

void PS4Framebuffer::DrawBloodVignette(const Viewport& vp, float intensity) {
    if (intensity <= 0.01f) return;
    if (intensity > 1.0f) intensity = 1.0f;
    uint32_t bloodCol = MakeColor(165, 8, 12);
    int border = (int)(vp.h * 0.14f);
    uint8_t a = (uint8_t)(intensity * 155.0f);
    FillRectAlpha(vp.x, vp.y, vp.w, border, bloodCol, a);
    FillRectAlpha(vp.x, vp.y + vp.h - border, vp.w, border, bloodCol, a);
    FillRectAlpha(vp.x, vp.y + border, border, vp.h - border * 2, bloodCol, a);
    FillRectAlpha(vp.x + vp.w - border, vp.y + border, border, vp.h - border * 2, bloodCol, a);
}

// Compact 5x7 uppercase bitmap font
static const uint8_t* GetGlyph5x7(char c) {
    static const uint8_t G_SPACE[7] = {0,0,0,0,0,0,0};
    static const uint8_t G_A[7] = {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11};
    static const uint8_t G_B[7] = {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E};
    static const uint8_t G_C[7] = {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E};
    static const uint8_t G_D[7] = {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E};
    static const uint8_t G_E[7] = {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F};
    static const uint8_t G_F[7] = {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10};
    static const uint8_t G_G[7] = {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F};
    static const uint8_t G_H[7] = {0x11,0x11,0x11,0x1F,0x11,0x11,0x11};
    static const uint8_t G_I[7] = {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E};
    static const uint8_t G_J[7] = {0x07,0x02,0x02,0x02,0x12,0x12,0x0C};
    static const uint8_t G_K[7] = {0x11,0x12,0x14,0x18,0x14,0x12,0x11};
    static const uint8_t G_L[7] = {0x10,0x10,0x10,0x10,0x10,0x10,0x1F};
    static const uint8_t G_M[7] = {0x11,0x1B,0x15,0x15,0x11,0x11,0x11};
    static const uint8_t G_N[7] = {0x11,0x19,0x15,0x13,0x11,0x11,0x11};
    static const uint8_t G_O[7] = {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E};
    static const uint8_t G_P[7] = {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10};
    static const uint8_t G_Q[7] = {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D};
    static const uint8_t G_R[7] = {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11};
    static const uint8_t G_S[7] = {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E};
    static const uint8_t G_T[7] = {0x1F,0x04,0x04,0x04,0x04,0x04,0x04};
    static const uint8_t G_U[7] = {0x11,0x11,0x11,0x11,0x11,0x11,0x0E};
    static const uint8_t G_V[7] = {0x11,0x11,0x11,0x11,0x11,0x0A,0x04};
    static const uint8_t G_W[7] = {0x11,0x11,0x11,0x15,0x15,0x1B,0x11};
    static const uint8_t G_X[7] = {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11};
    static const uint8_t G_Y[7] = {0x11,0x11,0x0A,0x04,0x04,0x04,0x04};
    static const uint8_t G_Z[7] = {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F};
    static const uint8_t G_0[7] = {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E};
    static const uint8_t G_1[7] = {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E};
    static const uint8_t G_2[7] = {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F};
    static const uint8_t G_3[7] = {0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E};
    static const uint8_t G_4[7] = {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02};
    static const uint8_t G_5[7] = {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E};
    static const uint8_t G_6[7] = {0x0E,0x10,0x10,0x1E,0x11,0x11,0x0E};
    static const uint8_t G_7[7] = {0x1F,0x01,0x02,0x04,0x08,0x08,0x08};
    static const uint8_t G_8[7] = {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E};
    static const uint8_t G_9[7] = {0x0E,0x11,0x11,0x0F,0x01,0x01,0x0E};
    static const uint8_t G_COLON[7] = {0x00,0x04,0x00,0x00,0x00,0x04,0x00};
    static const uint8_t G_DASH[7]  = {0x00,0x00,0x00,0x1F,0x00,0x00,0x00};
    static const uint8_t G_DOT[7]   = {0x00,0x00,0x00,0x00,0x00,0x04,0x04};
    static const uint8_t G_SLASH[7] = {0x01,0x02,0x02,0x04,0x08,0x08,0x10};
    static const uint8_t G_EXCL[7]  = {0x04,0x04,0x04,0x04,0x04,0x00,0x04};
    static const uint8_t G_PLUS[7]  = {0x00,0x04,0x04,0x1F,0x04,0x04,0x00};
    static const uint8_t G_LP[7]    = {0x02,0x04,0x08,0x08,0x08,0x04,0x02};
    static const uint8_t G_RP[7]    = {0x08,0x04,0x02,0x02,0x02,0x04,0x08};
    static const uint8_t G_PCT[7]   = {0x19,0x19,0x02,0x04,0x08,0x13,0x13};
    static const uint8_t G_BAR[7]   = {0x04,0x04,0x04,0x04,0x04,0x04,0x04};

    char u = (char)toupper((unsigned char)c);
    switch (u) {
        case 'A': return G_A; case 'B': return G_B; case 'C': return G_C; case 'D': return G_D;
        case 'E': return G_E; case 'F': return G_F; case 'G': return G_G; case 'H': return G_H;
        case 'I': return G_I; case 'J': return G_J; case 'K': return G_K; case 'L': return G_L;
        case 'M': return G_M; case 'N': return G_N; case 'O': return G_O; case 'P': return G_P;
        case 'Q': return G_Q; case 'R': return G_R; case 'S': return G_S; case 'T': return G_T;
        case 'U': return G_U; case 'V': return G_V; case 'W': return G_W; case 'X': return G_X;
        case 'Y': return G_Y; case 'Z': return G_Z;
        case '0': return G_0; case '1': return G_1; case '2': return G_2; case '3': return G_3;
        case '4': return G_4; case '5': return G_5; case '6': return G_6; case '7': return G_7;
        case '8': return G_8; case '9': return G_9;
        case ':': return G_COLON; case '-': return G_DASH; case '.': return G_DOT;
        case '/': return G_SLASH; case '!': return G_EXCL; case '+': return G_PLUS;
        case '(': return G_LP; case ')': return G_RP; case '%': return G_PCT; case '|': return G_BAR;
        default: return G_SPACE;
    }
}

void PS4Framebuffer::DrawText(int x, int y, const char* text, uint32_t color, int scale) {
    if (!text) return;
    int cx = x;
    for (const char* p = text; *p; p++) {
        const uint8_t* glyph = GetGlyph5x7(*p);
        for (int row = 0; row < 7; row++) {
            uint8_t bits = glyph[row];
            for (int col = 0; col < 5; col++) {
                if (bits & (1 << (4 - col))) {
                    FillRect(cx + col * scale + 1, y + row * scale + 1, scale, scale, MakeColor(0, 0, 0));
                    FillRect(cx + col * scale, y + row * scale, scale, scale, color);
                }
            }
        }
        cx += 6 * scale;
    }
}

void PS4Framebuffer::DrawTextCentered(int cx, int y, const char* text, uint32_t color, int scale) {
    if (!text) return;
    int w = (int)strlen(text) * 6 * scale;
    DrawText(cx - w / 2, y, text, color, scale);
}

void PS4Framebuffer::DrawPS4Icon(int x, int y, int size, PS4IconType icon) {
    uint32_t bg = MakeColor(24, 26, 34);
    uint32_t rim = MakeColor(90, 95, 110);

    if (icon >= ICON_L1) {
        int w = (int)(size * 1.6f);
        FillRect(x, y, w, size, bg);
        DrawRectBorder(x, y, w, size, 2, rim);
        const char* lbl = "OPT";
        switch (icon) {
            case ICON_L1: lbl = "L1"; break;
            case ICON_R1: lbl = "R1"; break;
            case ICON_L2: lbl = "L2"; break;
            case ICON_R2: lbl = "R2"; break;
            default:      lbl = "OPT"; break;
        }
        int sc = size >= 28 ? 2 : 1;
        DrawTextCentered(x + w / 2, y + (size - 7 * sc) / 2, lbl, MakeColor(245, 245, 250), sc);
        return;
    }

    // Face buttons: circle badge with official PS4 symbol colors
    float r = size * 0.5f;
    float cx = x + r;
    float cy = y + r;
    uint32_t symCol = MakeColor(255, 255, 255);
    switch (icon) {
        case ICON_CROSS:    symCol = MakeColor(115, 175, 255); break; // PS4 Blue
        case ICON_CIRCLE:   symCol = MakeColor(255, 92, 92);   break; // PS4 Red
        case ICON_SQUARE:   symCol = MakeColor(235, 120, 220); break; // PS4 Pink
        case ICON_TRIANGLE: symCol = MakeColor(70, 225, 160);  break; // PS4 Green
        default: break;
    }

    for (int py = y; py < y + size; py++) {
        if (py < 0 || py >= SCREEN_H) continue;
        uint32_t* row = m_curBuf + py * SCREEN_W;
        for (int px = x; px < x + size; px++) {
            if (px < 0 || px >= SCREEN_W) continue;
            float dx = (px - cx) / r;
            float dy = (py - cy) / r;
            float d = sqrtf(dx * dx + dy * dy);
            if (d > 1.0f) continue;

            uint32_t col = (d > 0.86f) ? rim : bg;
            bool isSym = false;
            if (icon == ICON_CROSS) {
                if (fabsf(dx) < 0.48f && fabsf(dy) < 0.48f && (fabsf(dx - dy) < 0.16f || fabsf(dx + dy) < 0.16f))
                    isSym = true;
            } else if (icon == ICON_CIRCLE) {
                if (fabsf(d - 0.50f) < 0.12f) isSym = true;
            } else if (icon == ICON_SQUARE) {
                float m = fmaxf(fabsf(dx), fabsf(dy));
                if (fabsf(m - 0.45f) < 0.11f) isSym = true;
            } else if (icon == ICON_TRIANGLE) {
                // Simple triangle outline
                float topY = -0.48f, botY = 0.38f;
                if (dy >= topY && dy <= botY) {
                    float halfW = ((dy - topY) / (botY - topY)) * 0.52f;
                    if (fabsf(fabsf(dx) - halfW) < 0.12f || (fabsf(dy - botY) < 0.11f && fabsf(dx) <= 0.54f))
                        isSym = true;
                }
            }
            row[px] = isSym ? symCol : col;
        }
    }
}

void PS4Framebuffer::DrawPS4Prompt(int x, int y, int iconSize, PS4IconType icon, const char* label, uint32_t color) {
    DrawPS4Icon(x, y, iconSize, icon);
    int w = (icon >= ICON_L1) ? (int)(iconSize * 1.6f) : iconSize;
    int sc = iconSize >= 26 ? 2 : 1;
    DrawText(x + w + 8, y + (iconSize - 7 * sc) / 2, label, color, sc);
}
