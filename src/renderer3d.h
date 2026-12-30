#pragma once
#include "types.h"
#include "framebuffer.h"
#include "game_world.h"

class Renderer3D {
public:
    void RenderFrame(PS4Framebuffer& fb, const GameWorld& world, int connectedPads);

private:
    void RenderMenu(PS4Framebuffer& fb, const GameWorld& world, int connectedPads);
    void RenderPlayerViewport(PS4Framebuffer& fb, const GameWorld& world, int playerIdx, const Viewport& vp);
    void RenderSprite3D(PS4Framebuffer& fb, const Viewport& vp, const float* zBuf,
                        const PlayerState& viewer, float sx, float sy,
                        uint32_t primaryCol, uint32_t accentCol, float scale, bool isGrannySprite, bool isStunned);
    void RenderPlayerHUD(PS4Framebuffer& fb, const GameWorld& world, const PlayerState& p, const Viewport& vp);
    void RenderSplitBorders(PS4Framebuffer& fb, int playerCount);
    uint32_t SampleWallColor(uint8_t tile, float u, float v, float dist, bool side);
};
