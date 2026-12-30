#pragma once
#include <stdint.h>
#include "types.h"

struct PadState {
    bool connected;
    float moveX, moveY; // Left stick (-1..1)
    float lookX, lookY; // Right stick (-1..1)
    float l2, r2;       // Triggers (0..1)
    uint32_t buttons;
    uint32_t prevButtons;

    bool Held(uint32_t mask) const { return (buttons & mask) != 0; }
    bool Down(uint32_t mask) const { return ((buttons & mask) != 0) && ((prevButtons & mask) == 0); }
};

// Standard DualShock 4 button bitmasks (matches OrbisPadButton)
static constexpr uint32_t BTN_L3       = 0x00000002;
static constexpr uint32_t BTN_R3       = 0x00000004;
static constexpr uint32_t BTN_OPTIONS  = 0x00000008;
static constexpr uint32_t BTN_UP       = 0x00000010;
static constexpr uint32_t BTN_RIGHT    = 0x00000020;
static constexpr uint32_t BTN_DOWN     = 0x00000040;
static constexpr uint32_t BTN_LEFT     = 0x00000080;
static constexpr uint32_t BTN_L2       = 0x00000100;
static constexpr uint32_t BTN_R2       = 0x00000200;
static constexpr uint32_t BTN_L1       = 0x00000400;
static constexpr uint32_t BTN_R1       = 0x00000800;
static constexpr uint32_t BTN_TRIANGLE = 0x00001000;
static constexpr uint32_t BTN_CIRCLE   = 0x00002000;
static constexpr uint32_t BTN_CROSS    = 0x00004000;
static constexpr uint32_t BTN_SQUARE   = 0x00008000;

class PS4InputManager {
public:
    bool Init();
    void Poll();
    const PadState& GetPad(int idx) const { return m_pads[idx < 0 ? 0 : (idx >= MAX_PLAYERS ? MAX_PLAYERS - 1 : idx)]; }
    int GetConnectedCount() const;

private:
    int m_padHandles[MAX_PLAYERS] = { -1, -1, -1, -1 };
    int m_userIds[MAX_PLAYERS] = { -1, -1, -1, -1 };
    PadState m_pads[MAX_PLAYERS] = {};
};
