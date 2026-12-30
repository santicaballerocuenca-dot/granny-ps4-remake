#include "renderer3d.h"
#include <math.h>
#include <stdio.h>

static inline uint32_t ApplyFog(uint32_t col, float dist) {
    float fog = 1.0f - (dist / 13.5f);
    if (fog < 0.08f) fog = 0.08f;
    if (fog > 1.0f) fog = 1.0f;
    uint32_t r = (uint32_t)(((col >> 16) & 0xFF) * fog);
    uint32_t g = (uint32_t)(((col >> 8) & 0xFF) * fog);
    uint32_t b = (uint32_t)((col & 0xFF) * fog);
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

uint32_t Renderer3D::SampleWallColor(uint8_t tile, float u, float v, float dist, bool side) {
    int iu = (int)(u * 16.0f) & 15;
    int iv = (int)(v * 16.0f) & 15;
    uint32_t base = MakeColor(115, 78, 52);

    if (tile == TILE_WOOD_WALL) {
        // Aged dark wooden planks
        bool plankSeam = (iu == 0 || iu == 8 || (iv == 0 && (iu & 4)));
        base = plankSeam ? MakeColor(48, 30, 20) : MakeColor(118, 82, 54);
    } else if (tile == TILE_STONE_WALL) {
        // Basement stone bricks
        bool mortar = (iv == 0 || iv == 8 || ((iu + (iv / 8) * 6) % 8 == 0));
        base = mortar ? MakeColor(36, 38, 42) : MakeColor(86, 90, 96);
    } else if (tile == TILE_DOOR_CLOSED) {
        bool frame = (iu < 2 || iu > 13 || iv < 2);
        bool knob = (iu == 12 && iv == 8);
        base = knob ? MakeColor(220, 190, 70) : (frame ? MakeColor(55, 32, 18) : MakeColor(138, 86, 44));
    } else if (tile == TILE_EXIT_DOOR) {
        // Heavy front exit door with steel bars & locks
        bool bar = (iv == 5 || iv == 10);
        base = bar ? MakeColor(170, 175, 185) : MakeColor(150, 42, 34);
    } else if (tile == TILE_HIDING_SPOT) {
        bool slats = (iv % 2 == 0 && iu > 2 && iu < 13);
        base = slats ? MakeColor(32, 22, 16) : MakeColor(92, 62, 38);
    } else if (tile == TILE_SAUNA_DOOR) {
        base = (iu > 4 && iu < 11 && iv > 3 && iv < 10) ? MakeColor(180, 130, 70) : MakeColor(125, 76, 36);
    }

    if (side) {
        base = ApplyFog(base, dist + 2.2f);
    } else {
        base = ApplyFog(base, dist);
    }
    return base;
}

void Renderer3D::RenderFrame(PS4Framebuffer& fb, const GameWorld& world, int connectedPads) {
    if (world.Screen == APP_MENU) {
        RenderMenu(fb, world, connectedPads);
        return;
    }

    fb.Clear(MakeColor(10, 8, 10));

    for (int p = 0; p < world.PlayerCount; p++) {
        Viewport vp = world.GetPlayerViewport(p);
        RenderPlayerViewport(fb, world, p, vp);
    }

    RenderSplitBorders(fb, world.PlayerCount);

    // Top-center Speedrun timer
    if (world.Mode == MODE_SPEEDRUN) {
        int mins = (int)(world.MatchTimer / 60.0f);
        float secs = world.MatchTimer - mins * 60.0f;
        char tBuf[48];
        snprintf(tBuf, sizeof(tBuf), "SPEEDRUN %02d:%05.2f", mins, secs);
        fb.FillRectAlpha(SCREEN_W / 2 - 170, 12, 340, 42, MakeColor(10, 10, 14), 210);
        fb.DrawRectBorder(SCREEN_W / 2 - 170, 12, 340, 42, 2, MakeColor(220, 190, 60));
        fb.DrawTextCentered(SCREEN_W / 2, 22, tBuf, MakeColor(255, 230, 90), 3);
    }

    // Global banner
    if (world.BannerMsg[0] != '\0') {
        fb.FillRectAlpha(SCREEN_W / 2 - 420, 66, 840, 44, MakeColor(20, 6, 8), 215);
        fb.DrawRectBorder(SCREEN_W / 2 - 420, 66, 840, 44, 2, MakeColor(180, 35, 40));
        fb.DrawTextCentered(SCREEN_W / 2, 79, world.BannerMsg, MakeColor(255, 240, 210), 2);
    }

    // Pause Overlay
    if (world.Screen == APP_PAUSED) {
        fb.FillRectAlpha(0, 0, SCREEN_W, SCREEN_H, MakeColor(0, 0, 0), 175);
        fb.FillRect(SCREEN_W / 2 - 300, SCREEN_H / 2 - 140, 600, 280, MakeColor(22, 12, 16));
        fb.DrawRectBorder(SCREEN_W / 2 - 300, SCREEN_H / 2 - 140, 600, 280, 4, MakeColor(185, 30, 36));
        fb.DrawTextCentered(SCREEN_W / 2, SCREEN_H / 2 - 105, "PAUSA - GRANNY: PS4 REMAKE", MakeColor(255, 240, 240), 3);
        fb.DrawPS4Prompt(SCREEN_W / 2 - 180, SCREEN_H / 2 - 20, 32, ICON_CIRCLE, "CONTINUAR", MakeColor(240, 240, 240));
        fb.DrawPS4Prompt(SCREEN_W / 2 - 180, SCREEN_H / 2 + 45, 32, ICON_CROSS, "VOLVER AL MENU", MakeColor(255, 220, 90));
    }

    // Match Over Overlay
    if (world.Screen == APP_MATCH_OVER) {
        fb.FillRectAlpha(0, 0, SCREEN_W, SCREEN_H, MakeColor(0, 0, 0), 190);
        fb.FillRect(SCREEN_W / 2 - 420, SCREEN_H / 2 - 150, 840, 300, MakeColor(20, 10, 14));
        fb.DrawRectBorder(SCREEN_W / 2 - 420, SCREEN_H / 2 - 150, 840, 300, 4, world.MatchColor);
        fb.DrawTextCentered(SCREEN_W / 2, SCREEN_H / 2 - 105, world.MatchTitle, world.MatchColor, 4);
        fb.DrawTextCentered(SCREEN_W / 2, SCREEN_H / 2 - 25, world.MatchSubtitle, MakeColor(240, 240, 240), 2);
        fb.DrawPS4Prompt(SCREEN_W / 2 - 175, SCREEN_H / 2 + 55, 34, ICON_CROSS, "VOLVER AL MENU", MakeColor(255, 230, 90));
    }
}

void Renderer3D::RenderMenu(PS4Framebuffer& fb, const GameWorld& world, int connectedPads) {
    fb.Clear(MakeColor(18, 6, 8));
    fb.DrawRectBorder(28, 28, SCREEN_W - 56, SCREEN_H - 56, 4, MakeColor(140, 20, 26));

    fb.DrawTextCentered(SCREEN_W / 2, 75, "GRANNY: PS4 REMAKE", MakeColor(235, 38, 42), 7);
    fb.DrawTextCentered(SCREEN_W / 2, 150, "OPENORBIS NATIVO PS4  |  PANTALLA DIVIDIDA 1-4P  |  5 MODOS", MakeColor(215, 195, 195), 2);

    int panelX = SCREEN_W / 2 - 480;
    int panelY = 230;
    int panelW = 960;
    fb.FillRect(panelX, panelY, panelW, 560, MakeColor(26, 14, 18));
    fb.DrawRectBorder(panelX, panelY, panelW, 560, 3, MakeColor(120, 26, 32));

    char rowText[5][128];
    snprintf(rowText[0], sizeof(rowText[0]), "JUGADORES:  < %dP >   (MANDOS CONECTADOS: %d)", world.PlayerCount, connectedPads);
    snprintf(rowText[1], sizeof(rowText[1]), "MODO:  < %s >", GetModeName(world.Mode));
    snprintf(rowText[2], sizeof(rowText[2]), "DIFICULTAD:  < %s >   (VEL: %.1f  STUN: %ds)",
             GetDifficultyName(world.Diff), GetDifficultyGrannySpeed(world.Diff), (int)GetDifficultyStunSeconds(world.Diff));
    if (world.StartingGrannyIdx < 0)
        snprintf(rowText[3], sizeof(rowText[3]), "GRANNY INICIAL:  < ALEATORIO >");
    else
        snprintf(rowText[3], sizeof(rowText[3]), "GRANNY INICIAL:  < JUGADOR P%d >", world.StartingGrannyIdx + 1);
    snprintf(rowText[4], sizeof(rowText[4]), ">>>   JUGAR PARTIDA   <<<");

    for (int i = 0; i < 5; i++) {
        int ry = panelY + 36 + i * 86;
        bool sel = (world.MenuCursor == i);
        if (sel) {
            fb.FillRect(panelX + 24, ry - 12, panelW - 48, 62, MakeColor(78, 18, 24));
            fb.DrawRectBorder(panelX + 24, ry - 12, panelW - 48, 62, 2, MakeColor(255, 210, 75));
        }
        uint32_t col = sel ? MakeColor(255, 235, 110) : MakeColor(225, 225, 230);
        if (i == 4) {
            fb.DrawTextCentered(SCREEN_W / 2, ry + 6, rowText[i], sel ? MakeColor(90, 255, 130) : col, 3);
        } else {
            fb.DrawText(panelX + 46, ry + 8, rowText[i], col, 2);
        }
    }

    // Mode description box
    fb.FillRect(panelX + 24, panelY + 478, panelW - 48, 62, MakeColor(16, 10, 14));
    fb.DrawTextCentered(SCREEN_W / 2, panelY + 500, GetModeDesc(world.Mode), MakeColor(210, 200, 185), 2);

    // PS4 DualShock 4 Graphical Icon Legend at bottom
    int fy = 850;
    fb.DrawPS4Prompt(250, fy, 34, ICON_CROSS, "SELECCIONAR / JUGAR", MakeColor(235, 235, 240));
    fb.DrawPS4Prompt(680, fy, 34, ICON_L1, "/R1: JUGADORES", MakeColor(235, 235, 240));
    fb.DrawPS4Prompt(1060, fy, 34, ICON_TRIANGLE, "CAMBIAR MODO", MakeColor(235, 235, 240));
    fb.DrawPS4Prompt(1420, fy, 34, ICON_OPT, "INICIO RAPIDO", MakeColor(255, 225, 100));
}

void Renderer3D::RenderPlayerViewport(PS4Framebuffer& fb, const GameWorld& world, int playerIdx, const Viewport& vp) {
    const PlayerState& p = world.Players[playerIdx];
    int worldId = (world.Mode == MODE_SPEEDRUN) ? playerIdx : -1;

    uint32_t* pixels = fb.GetPixels();
    static float zBuf[SCREEN_W];

    // Horizon offset (crouch / downed / pitch / head-bob)
    float bobOffset = sinf(p.bobPhase) * 6.0f;
    float crouchOffset = p.isCrouching ? -42.0f : (p.isDowned ? -95.0f : 0.0f);
    int horizon = vp.y + vp.h / 2 + (int)(p.pitch + crouchOffset + bobOffset);

    // Ceiling & floor dark horror gradient
    for (int y = vp.y; y < vp.y + vp.h; y++) {
        uint32_t col;
        if (y < horizon) {
            float t = (float)(horizon - y) / (float)(vp.h / 2 + 1);
            uint8_t c = (uint8_t)(12 + t * 20);
            col = MakeColor(c, c - 2, c - 2);
        } else {
            float t = (float)(y - horizon) / (float)(vp.h / 2 + 1);
            uint8_t r = (uint8_t)(18 + t * 38);
            uint8_t g = (uint8_t)(14 + t * 26);
            uint8_t b = (uint8_t)(12 + t * 20);
            col = MakeColor(r, g, b);
        }
        uint32_t* row = pixels + y * SCREEN_W;
        for (int x = vp.x; x < vp.x + vp.w; x++) row[x] = col;
    }

    // Raycast columns (step 2 pixels horizontally for locked 60 FPS even in 4P split-screen)
    const float fov = 1.12f;
    const int step = (world.PlayerCount >= 3) ? 2 : 2;
    for (int sx = 0; sx < vp.w; sx += step) {
        float camX = ((float)sx / (float)vp.w) * 2.0f - 1.0f;
        float rayAngle = p.angle + camX * (fov * 0.5f);
        float dirX = cosf(rayAngle);
        float dirY = sinf(rayAngle);

        int mapX = (int)p.x;
        int mapY = (int)p.y;
        float deltaX = (fabsf(dirX) < 1e-6f) ? 1e6f : fabsf(1.0f / dirX);
        float deltaY = (fabsf(dirY) < 1e-6f) ? 1e6f : fabsf(1.0f / dirY);

        int stepX, stepY;
        float sideX, sideY;
        if (dirX < 0) { stepX = -1; sideX = (p.x - mapX) * deltaX; }
        else          { stepX =  1; sideX = (mapX + 1.0f - p.x) * deltaX; }
        if (dirY < 0) { stepY = -1; sideY = (p.y - mapY) * deltaY; }
        else          { stepY =  1; sideY = (mapY + 1.0f - p.y) * deltaY; }

        uint8_t hitTile = TILE_EMPTY;
        bool side = false;
        for (int iter = 0; iter < 36; iter++) {
            if (sideX < sideY) { sideX += deltaX; mapX += stepX; side = false; }
            else               { sideY += deltaY; mapY += stepY; side = true; }
            hitTile = world.GetTile(worldId, mapX, mapY);
            if (hitTile != TILE_EMPTY && hitTile != TILE_DOOR_OPEN && hitTile != TILE_EXIT_OPEN) break;
        }

        float perpDist = side ? (sideY - deltaY) : (sideX - deltaX);
        perpDist *= cosf(rayAngle - p.angle);
        if (perpDist < 0.1f) perpDist = 0.1f;

        for (int k = 0; k < step && (sx + k) < vp.w; k++) {
            zBuf[sx + k] = perpDist;
        }

        int lineH = (int)((float)vp.h / perpDist);
        int drawStart = horizon - lineH / 2;
        int drawEnd = horizon + lineH / 2;
        int y0 = drawStart < vp.y ? vp.y : drawStart;
        int y1 = drawEnd > (vp.y + vp.h) ? (vp.y + vp.h) : drawEnd;

        float wallX = side ? (p.x + (sideY - deltaY) * dirX) : (p.y + (sideX - deltaX) * dirY);
        wallX -= floorf(wallX);

        for (int y = y0; y < y1; y++) {
            float v = (float)(y - drawStart) / (float)(lineH > 0 ? lineH : 1);
            uint32_t col = SampleWallColor(hitTile, wallX, v, perpDist, side);
            uint32_t* row = pixels + y * SCREEN_W;
            for (int k = 0; k < step && (sx + k) < vp.w; k++) {
                row[vp.x + sx + k] = col;
            }
        }
    }

    // 3D Sprites: Items
    for (int i = 0; i < MAX_ITEMS; i++) {
        const WorldItem& it = world.Items[i];
        if (it.collected || it.type == ITEM_NONE) continue;
        if (it.ownerWorld != -1 && it.ownerWorld != worldId) continue;
        uint32_t c1 = MakeColor(255, 220, 60);
        uint32_t c2 = MakeColor(180, 140, 20);
        if (it.type == ITEM_MASTER_KEY) { c1 = MakeColor(255, 90, 90); c2 = MakeColor(255, 220, 120); }
        else if (it.type == ITEM_SHOTGUN) { c1 = MakeColor(140, 145, 155); c2 = MakeColor(110, 65, 35); }
        else if (it.type == ITEM_CROSSBOW) { c1 = MakeColor(90, 220, 140); c2 = MakeColor(120, 80, 40); }
        RenderSprite3D(fb, vp, zBuf, p, it.x, it.y, c1, c2, 0.35f, false, false);
    }

    // 3D Sprites: Bear Traps
    for (int i = 0; i < MAX_TRAPS; i++) {
        if (!world.Traps[i].active) continue;
        if (world.Traps[i].ownerWorld != -1 && world.Traps[i].ownerWorld != worldId) continue;
        RenderSprite3D(fb, vp, zBuf, p, world.Traps[i].x, world.Traps[i].y, MakeColor(75, 75, 82), MakeColor(185, 35, 35), 0.25f, false, false);
    }

    // 3D Sprites: Other Players (hidden in Speedrun mode!)
    if (world.Mode != MODE_SPEEDRUN) {
        for (int o = 0; o < world.PlayerCount; o++) {
            if (o == playerIdx || !world.Players[o].active || world.Players[o].isHiding) continue;
            const PlayerState& op = world.Players[o];
            if (op.isGranny) {
                RenderSprite3D(fb, vp, zBuf, p, op.x, op.y, MakeColor(210, 200, 195), MakeColor(165, 20, 24), 0.88f, true, op.stunTimer > 0.0f);
            } else {
                RenderSprite3D(fb, vp, zBuf, p, op.x, op.y, GetPlayerColorU32(o), MakeColor(230, 210, 185), op.isDowned ? 0.35f : 0.78f, false, false);
            }
        }
    }

    // 3D Sprites: AI Grannys (in Speedrun, ONLY render player's own personal Granny!)
    for (int g = 0; g < MAX_GRANNYS; g++) {
        if (!world.Grannys[g].active) continue;
        if (world.Mode == MODE_SPEEDRUN && world.Grannys[g].assignedPlayer != playerIdx) continue;
        RenderSprite3D(fb, vp, zBuf, p, world.Grannys[g].x, world.Grannys[g].y, MakeColor(215, 205, 200), MakeColor(150, 18, 22), 0.90f, true, world.Grannys[g].stunTimer > 0.0f);
    }

    // Blood vignette & HUD
    float blood = p.isDowned ? 0.85f : (p.isGranny ? 0.28f : p.bloodAlpha);
    fb.DrawBloodVignette(vp, blood);
    RenderPlayerHUD(fb, world, p, vp);
}

void Renderer3D::RenderSprite3D(PS4Framebuffer& fb, const Viewport& vp, const float* zBuf,
                                const PlayerState& viewer, float sx, float sy,
                                uint32_t primaryCol, uint32_t accentCol, float scale, bool isGrannySprite, bool isStunned) {
    float dx = sx - viewer.x;
    float dy = sy - viewer.y;
    float dist = sqrtf(dx * dx + dy * dy);
    if (dist < 0.35f || dist > 14.0f) return;

    float ang = atan2f(dy, dx) - viewer.angle;
    while (ang > 3.14159f) ang -= 6.28318f;
    while (ang < -3.14159f) ang += 6.28318f;
    if (fabsf(ang) > 0.72f) return;

    int screenX = (int)((0.5f + ang / 1.12f) * vp.w);
    int h = (int)(((float)vp.h / dist) * scale);
    int w = (int)(h * (isGrannySprite ? 0.58f : 0.48f));
    int horizon = vp.y + vp.h / 2 + (int)viewer.pitch;
    int yTop = isStunned ? (horizon + h / 6) : (horizon - h / 2);
    int yBot = yTop + h;

    uint32_t* pixels = fb.GetPixels();
    for (int x = screenX - w / 2; x < screenX + w / 2; x++) {
        if (x < 0 || x >= vp.w) continue;
        if (dist >= zBuf[x]) continue;
        float u = (float)(x - (screenX - w / 2)) / (float)(w > 0 ? w : 1);
        for (int y = yTop; y < yBot; y++) {
            if (y < vp.y || y >= vp.y + vp.h) continue;
            float v = (float)(y - yTop) / (float)(h > 0 ? h : 1);
            uint32_t col = primaryCol;
            if (isGrannySprite) {
                // Creepy head + glowing red eyes + bloodstained dress + wooden bat
                if (v < 0.24f) {
                    bool eye = (v > 0.09f && v < 0.14f && ((u > 0.30f && u < 0.42f) || (u > 0.58f && u < 0.70f)));
                    col = eye ? MakeColor(255, 25, 25) : MakeColor(210, 205, 195);
                } else if (u > 0.78f && v > 0.25f && v < 0.78f) {
                    col = MakeColor(135, 82, 38); // Bat
                } else {
                    col = (v > 0.55f) ? accentCol : primaryCol;
                }
            } else {
                col = (v < 0.28f) ? accentCol : primaryCol;
            }
            pixels[y * SCREEN_W + vp.x + x] = ApplyFog(col, dist);
        }
    }
}

void Renderer3D::RenderPlayerHUD(PS4Framebuffer& fb, const GameWorld& world, const PlayerState& p, const Viewport& vp) {
    int sc = (world.PlayerCount >= 3) ? 1 : 2;
    int iconSz = (world.PlayerCount >= 3) ? 20 : 28;

    // Top-left Player Badge
    char header[96];
    if (p.isGranny) {
        snprintf(header, sizeof(header), "GRANNY (P%d)  |  %s", p.index + 1, GetDifficultyName(world.Diff));
        fb.DrawText(vp.x + 14, vp.y + 12, header, MakeColor(255, 70, 70), sc);
    } else {
        const char* dayLbl = (world.Mode == MODE_INFECTION || world.Mode == MODE_INFECTION_PLAYER_GRANNY) ? "1 DIA" : "5 DIAS";
        snprintf(header, sizeof(header), "P%d  |  DIA %d (%s)%s",
                 p.index + 1, world.CurrentDay, dayLbl, p.isCrouching ? " [AGACHADO]" : "");
        fb.DrawText(vp.x + 14, vp.y + 12, header, GetPlayerColorU32(p.index), sc);
    }

    // Held item badge (top-right)
    if (!p.isGranny && p.heldItem != ITEM_NONE) {
        const char* itemTxt = "";
        if (p.heldItem == ITEM_PADLOCK_KEY) itemTxt = "LLAVE CANDADO";
        else if (p.heldItem == ITEM_MASTER_KEY) itemTxt = "LLAVE MAESTRA";
        else if (p.heldItem == ITEM_SHOTGUN) itemTxt = "ESCOPETA";
        else if (p.heldItem == ITEM_CROSSBOW) itemTxt = "BALLESTA";
        fb.DrawText(vp.x + vp.w - 210, vp.y + 12, itemTxt, MakeColor(255, 230, 80), sc);
    }

    // Center crosshair or state alert
    int cx = vp.x + vp.w / 2;
    int cy = vp.y + vp.h / 2;
    if (p.isGranny && p.stunTimer > 0.0f) {
        char stBuf[64];
        snprintf(stBuf, sizeof(stBuf), "ATURDIDA: %ds", (int)ceilf(p.stunTimer));
        fb.DrawTextCentered(cx, cy - 14, stBuf, MakeColor(255, 230, 60), sc + 1);
    } else if (p.isDowned) {
        fb.DrawTextCentered(cx, cy - 14, "ABATIDO POR GRANNY", MakeColor(255, 65, 65), sc + 1);
    } else if (p.inBearTrap) {
        int pct = (int)((p.trapProgress / 2.2f) * 100.0f);
        char trBuf[64];
        snprintf(trBuf, sizeof(trBuf), "SOLTAR TRAMPA %d%%", pct);
        fb.DrawPS4Prompt(cx - 110, cy - 14, iconSz, ICON_L1, trBuf, MakeColor(255, 230, 70));
    } else {
        fb.FillRect(cx - 2, cy - 9, 4, 18, MakeColor(255, 255, 255));
        fb.FillRect(cx - 9, cy - 2, 18, 4, MakeColor(255, 255, 255));
    }

    // Status message
    if (p.statusMsg[0] != '\0') {
        fb.DrawTextCentered(cx, vp.y + vp.h - iconSz - 36, p.statusMsg, MakeColor(255, 235, 110), sc);
    }

    // Bottom PS4 DualShock 4 Graphical Icon Bar
    int by = vp.y + vp.h - iconSz - 10;
    if (p.isGranny) {
        fb.DrawPS4Prompt(vp.x + 14, by, iconSz, ICON_R2, "ATACAR", MakeColor(255, 235, 235));
        char trp[32];
        if (p.trapCooldown > 0.0f) snprintf(trp, sizeof(trp), "TRAMPA %ds", (int)ceilf(p.trapCooldown));
        else snprintf(trp, sizeof(trp), "TRAMPA");
        fb.DrawPS4Prompt(vp.x + 175, by, iconSz, ICON_TRIANGLE, trp, p.trapCooldown > 0.0f ? MakeColor(140, 140, 140) : MakeColor(255, 235, 235));
    } else {
        fb.DrawPS4Prompt(vp.x + 14, by, iconSz, ICON_CROSS, "USAR", MakeColor(240, 240, 240));
        fb.DrawPS4Prompt(vp.x + 135, by, iconSz, ICON_CIRCLE, "AGACHAR", MakeColor(240, 240, 240));
        fb.DrawPS4Prompt(vp.x + 285, by, iconSz, ICON_TRIANGLE, "ESCONDER", MakeColor(240, 240, 240));
        if (p.heldItem != ITEM_NONE) {
            fb.DrawPS4Prompt(vp.x + 445, by, iconSz, ICON_SQUARE, "SOLTAR", MakeColor(240, 240, 240));
        }
    }
}

void Renderer3D::RenderSplitBorders(PS4Framebuffer& fb, int playerCount) {
    if (playerCount <= 1) return;
    uint32_t col = MakeColor(0, 0, 0);
    fb.FillRect(0, SCREEN_H / 2 - 3, SCREEN_W, 6, col);
    if (playerCount == 3) {
        fb.FillRect(SCREEN_W / 2 - 3, 0, 6, SCREEN_H / 2, col);
    } else if (playerCount >= 4) {
        fb.FillRect(SCREEN_W / 2 - 3, 0, 6, SCREEN_H, col);
    }
}
