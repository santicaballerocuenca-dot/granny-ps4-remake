#include "game_world.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

static uint32_t s_rng = 0x13572468u;
static int FastRand(int maxVal) {
    s_rng = s_rng * 1664525u + 1013904223u;
    return maxVal > 0 ? (int)((s_rng >> 16) % (uint32_t)maxVal) : 0;
}

static float Dist2D(float ax, float ay, float bx, float by) {
    float dx = ax - bx, dy = ay - by;
    return sqrtf(dx * dx + dy * dy);
}

void GameWorld::BuildBaseHouseMap(uint8_t dst[MAP_H][MAP_W]) {
    // 24x24 Granny House Layout:
    // 1=Wood Wall, 2=Stone Basement Wall, 3=Door, 5=Front Exit Door, 7=Hiding Closet, 8=Sauna
    static const char* layout[MAP_H] = {
        "111111111115511111111111",
        "100000010000000100000071",
        "100000010000000300000001",
        "100000030000000100000001",
        "100000010000000100000001",
        "111311110011100111131111",
        "100000000010100000000001",
        "100000000000000000000001",
        "107000111310131110000701",
        "100000100000000010000001",
        "111311100000000011131111",
        "100000000000000000000001",
        "100000000000000000000001",
        "100000111000001110000001",
        "111311100000000011131111",
        "200000100000000010000002",
        "200000300000000030000002",
        "200000100000000010000002",
        "222822200022200022232222",
        "200000200020200020000002",
        "200000000000000000000002",
        "207000000000000000000702",
        "200000000000000000000002",
        "222222222222222222222222"
    };
    for (int y = 0; y < MAP_H; y++) {
        for (int x = 0; x < MAP_W; x++) {
            dst[y][x] = (uint8_t)(layout[y][x] - '0');
        }
    }
}

void GameWorld::InitMenu() {
    Screen = APP_MENU;
    MatchOver = false;
    MenuCursor = 0;
}

void GameWorld::ShowBanner(const char* msg, float sec) {
    snprintf(BannerMsg, sizeof(BannerMsg), "%s", msg);
    BannerTimer = sec;
}

void GameWorld::SetPlayerStatus(PlayerState& p, const char* msg, float sec) {
    snprintf(p.statusMsg, sizeof(p.statusMsg), "%s", msg);
    p.statusTimer = sec;
}

void GameWorld::SpawnItemsForWorld(int worldId, int& slot) {
    struct SpawnDef { ItemType type; float x; float y; };
    static const SpawnDef defs[4] = {
        { ITEM_PADLOCK_KEY, 20.5f, 3.5f },   // Bedroom east
        { ITEM_MASTER_KEY,  20.5f, 20.5f },  // Basement east
        { ITEM_SHOTGUN,     3.5f,  20.5f },  // Basement west / garage
        { ITEM_CROSSBOW,    3.5f,  12.5f }   // Living room west
    };
    for (int i = 0; i < 4 && slot < MAX_ITEMS; i++) {
        Items[slot].type = defs[i].type;
        Items[slot].x = defs[i].x;
        Items[slot].y = defs[i].y;
        Items[slot].collected = false;
        Items[slot].ownerWorld = worldId;
        slot++;
    }
}

void GameWorld::StartMatch() {
    Screen = APP_PLAYING;
    MatchOver = false;
    CurrentDay = 1;
    MatchTimer = 0.0f;
    SharedPadlockUnlocked = false;
    SharedMasterUnlocked = false;

    if ((Mode == MODE_INFECTION_PLAYER_GRANNY || Mode == MODE_PLAYER_GRANNY) && PlayerCount < 2) {
        PlayerCount = 2;
    }

    BuildBaseHouseMap(SharedMap);
    for (int p = 0; p < MAX_PLAYERS; p++) {
        BuildBaseHouseMap(SpeedrunMaps[p]);
    }

    memset(Items, 0, sizeof(Items));
    memset(Traps, 0, sizeof(Traps));
    memset(Grannys, 0, sizeof(Grannys));
    memset(Players, 0, sizeof(Players));

    int itemSlot = 0;
    if (Mode == MODE_SPEEDRUN) {
        for (int p = 0; p < PlayerCount; p++) {
            SpawnItemsForWorld(p, itemSlot);
        }
    } else {
        SpawnItemsForWorld(-1, itemSlot);
    }

    // Initialize players
    for (int p = 0; p < MAX_PLAYERS; p++) {
        Players[p].index = p;
        Players[p].active = (p < PlayerCount);
        Players[p].isGranny = false;
    }

    // Choose starting Player-Granny if mode requires it
    if (Mode == MODE_INFECTION_PLAYER_GRANNY || Mode == MODE_PLAYER_GRANNY) {
        int gIdx = StartingGrannyIdx;
        if (gIdx < 0 || gIdx >= PlayerCount) gIdx = FastRand(PlayerCount);
        Players[gIdx].isGranny = true;
    }

    // Initialize AI Grannys
    if (Mode == MODE_SPEEDRUN) {
        for (int p = 0; p < PlayerCount; p++) {
            Grannys[p].active = true;
            Grannys[p].assignedPlayer = p;
            Grannys[p].x = 12.0f;
            Grannys[p].y = 16.5f;
            Grannys[p].targetX = 12.0f;
            Grannys[p].targetY = 11.5f;
        }
    } else if (Mode == MODE_NORMAL || Mode == MODE_INFECTION) {
        Grannys[0].active = true;
        Grannys[0].assignedPlayer = -1;
        Grannys[0].x = 12.0f;
        Grannys[0].y = 16.5f;
        Grannys[0].targetX = 12.0f;
        Grannys[0].targetY = 11.5f;
    }

    ResetPlayersForDay();

    char buf[128];
    snprintf(buf, sizeof(buf), "%s  |  DIFICULTAD: %s", GetModeName(Mode), GetDifficultyName(Diff));
    ShowBanner(buf, 4.0f);
}

void GameWorld::ResetPlayersForDay() {
    static const float spawnOffsets[4][2] = {
        { 3.5f, 2.5f }, { 4.8f, 2.5f }, { 3.5f, 3.8f }, { 4.8f, 3.8f }
    };
    for (int p = 0; p < PlayerCount; p++) {
        PlayerState& pl = Players[p];
        pl.isDowned = false;
        pl.isCrouching = false;
        pl.isHiding = false;
        pl.inBearTrap = false;
        pl.trapProgress = 0.0f;
        pl.stunTimer = 0.0f;
        pl.bloodAlpha = 0.0f;
        pl.attackCooldown = 0.0f;
        pl.trapCooldown = 0.0f;
        pl.pitch = 0.0f;

        if (pl.isGranny) {
            pl.x = 11.5f + p * 0.6f;
            pl.y = 16.5f;
            pl.angle = -1.57f;
            SetPlayerStatus(pl, "ERES GRANNY! R2: ATACAR  TRIANGULO: TRAMPA", 4.0f);
        } else {
            pl.x = spawnOffsets[p][0];
            pl.y = spawnOffsets[p][1];
            pl.angle = 0.7f;
            if (CurrentDay == 1) {
                SetPlayerStatus(pl, "ENCUENTRA LAS 2 LLAVES Y ESCAPA POR LA PUERTA NORTE", 4.0f);
            } else {
                char msg[64];
                snprintf(msg, sizeof(msg), "DIA %d DE 5 - TODOS DE PIE!", CurrentDay);
                SetPlayerStatus(pl, msg, 3.0f);
            }
        }
    }

    for (int g = 0; g < MAX_GRANNYS; g++) {
        if (Grannys[g].active) {
            Grannys[g].x = 12.0f;
            Grannys[g].y = 16.5f;
            Grannys[g].stunTimer = 0.0f;
            Grannys[g].attackCooldown = 0.0f;
        }
    }
}

uint8_t GameWorld::GetTile(int worldId, int tx, int ty) const {
    if (tx < 0 || ty < 0 || tx >= MAP_W || ty >= MAP_H) return TILE_WOOD_WALL;
    if (Mode == MODE_SPEEDRUN && worldId >= 0 && worldId < MAX_PLAYERS) {
        return SpeedrunMaps[worldId][ty][tx];
    }
    return SharedMap[ty][tx];
}

void GameWorld::SetTile(int worldId, int tx, int ty, uint8_t tile) {
    if (tx < 0 || ty < 0 || tx >= MAP_W || ty >= MAP_H) return;
    if (Mode == MODE_SPEEDRUN && worldId >= 0 && worldId < MAX_PLAYERS) {
        SpeedrunMaps[worldId][ty][tx] = tile;
    } else {
        SharedMap[ty][tx] = tile;
    }
}

bool GameWorld::IsSolidForMove(int worldId, float x, float y, bool isGranny) const {
    const float r = 0.28f;
    float pts[4][2] = { {x - r, y - r}, {x + r, y - r}, {x - r, y + r}, {x + r, y + r} };
    for (int i = 0; i < 4; i++) {
        uint8_t t = GetTile(worldId, (int)pts[i][0], (int)pts[i][1]);
        if (t == TILE_WOOD_WALL || t == TILE_STONE_WALL || t == TILE_EXIT_DOOR || t == TILE_HIDING_SPOT) return true;
        if ((t == TILE_DOOR_CLOSED || t == TILE_SAUNA_DOOR) && !isGranny) return true;
    }
    return false;
}

Viewport GameWorld::GetPlayerViewport(int idx) const {
    if (PlayerCount <= 1) return { 0, 0, SCREEN_W, SCREEN_H };
    if (PlayerCount == 2) {
        return idx == 0 ? Viewport{ 0, 0, SCREEN_W, SCREEN_H / 2 } : Viewport{ 0, SCREEN_H / 2, SCREEN_W, SCREEN_H / 2 };
    }
    if (PlayerCount == 3) {
        if (idx == 0) return { 0, 0, SCREEN_W / 2, SCREEN_H / 2 };
        if (idx == 1) return { SCREEN_W / 2, 0, SCREEN_W / 2, SCREEN_H / 2 };
        return { 0, SCREEN_H / 2, SCREEN_W, SCREEN_H / 2 };
    }
    // 4P 2x2 grid
    int col = idx % 2;
    int row = idx / 2;
    return { col * (SCREEN_W / 2), row * (SCREEN_H / 2), SCREEN_W / 2, SCREEN_H / 2 };
}

void GameWorld::Update(const PS4InputManager& input, float dt) {
    if (BannerTimer > 0.0f) {
        BannerTimer -= dt;
        if (BannerTimer <= 0.0f) BannerMsg[0] = '\0';
    }

    if (Screen == APP_MENU) {
        UpdateMenu(input);
    } else if (Screen == APP_PAUSED) {
        const PadState& p0 = input.GetPad(0);
        if (p0.Down(BTN_OPTIONS) || p0.Down(BTN_CIRCLE)) Screen = APP_PLAYING;
        if (p0.Down(BTN_CROSS)) Screen = APP_MENU;
    } else if (Screen == APP_MATCH_OVER) {
        const PadState& p0 = input.GetPad(0);
        if (p0.Down(BTN_CROSS) || p0.Down(BTN_OPTIONS)) {
            Screen = APP_MENU;
        }
    } else {
        UpdateGameplay(input, dt);
    }
}

void GameWorld::UpdateMenu(const PS4InputManager& input) {
    const PadState& p = input.GetPad(0);
    if (p.Down(BTN_DOWN)) MenuCursor = (MenuCursor + 1) % 5;
    if (p.Down(BTN_UP))   MenuCursor = (MenuCursor + 4) % 5;

    // Quick shoulder shortcuts matching PS4 HUD
    if (p.Down(BTN_L1)) PlayerCount = PlayerCount > 1 ? PlayerCount - 1 : 1;
    if (p.Down(BTN_R1)) PlayerCount = PlayerCount < MAX_PLAYERS ? PlayerCount + 1 : MAX_PLAYERS;
    if (p.Down(BTN_TRIANGLE)) Mode = (GameMode)(((int)Mode + 1) % MODE_COUNT);

    bool left = p.Down(BTN_LEFT);
    bool right = p.Down(BTN_RIGHT);

    if (MenuCursor == 0 && (left || right)) {
        PlayerCount += right ? 1 : -1;
        if (PlayerCount < 1) PlayerCount = 4;
        if (PlayerCount > 4) PlayerCount = 1;
    } else if (MenuCursor == 1 && (left || right)) {
        int m = ((int)Mode + (right ? 1 : MODE_COUNT - 1)) % MODE_COUNT;
        Mode = (GameMode)m;
    } else if (MenuCursor == 2 && (left || right)) {
        int d = ((int)Diff + (right ? 1 : DIFF_COUNT - 1)) % DIFF_COUNT;
        Diff = (Difficulty)d;
    } else if (MenuCursor == 3 && (left || right)) {
        StartingGrannyIdx += right ? 1 : -1;
        if (StartingGrannyIdx < -1) StartingGrannyIdx = PlayerCount - 1;
        if (StartingGrannyIdx >= PlayerCount) StartingGrannyIdx = -1;
    }

    if (p.Down(BTN_CROSS) || p.Down(BTN_OPTIONS)) {
        if (MenuCursor == 4 || p.Down(BTN_OPTIONS)) {
            StartMatch();
        } else {
            MenuCursor = 4;
        }
    }
}

void GameWorld::UpdateGameplay(const PS4InputManager& input, float dt) {
    MatchTimer += dt;

    // Pause check from any active player
    for (int p = 0; p < PlayerCount; p++) {
        if (input.GetPad(p).Down(BTN_OPTIONS)) {
            Screen = APP_PAUSED;
            return;
        }
    }

    // Hot-join for controllers 2..4 in non-speedrun modes
    if (Mode != MODE_SPEEDRUN) {
        for (int p = PlayerCount; p < MAX_PLAYERS; p++) {
            if (input.GetPad(p).Down(BTN_CROSS) || input.GetPad(p).Down(BTN_OPTIONS)) {
                PlayerCount = p + 1;
                Players[p].active = true;
                Players[p].isGranny = false;
                Players[p].x = 4.0f + p * 0.4f;
                Players[p].y = 3.0f;
                char msg[64];
                snprintf(msg, sizeof(msg), "JUGADOR P%d SE UNIO A LA PARTIDA!", p + 1);
                ShowBanner(msg, 3.0f);
            }
        }
    }

    for (int p = 0; p < PlayerCount; p++) {
        UpdatePlayer(p, input.GetPad(p), dt);
    }

    for (int g = 0; g < MAX_GRANNYS; g++) {
        if (Grannys[g].active) {
            UpdateAIGranny(g, dt);
        }
    }
}

void GameWorld::UpdatePlayer(int idx, const PadState& pad, float dt) {
    PlayerState& p = Players[idx];
    if (!p.active) return;

    int worldId = (Mode == MODE_SPEEDRUN) ? idx : -1;

    if (p.bloodAlpha > 0.0f) p.bloodAlpha = fmaxf(0.0f, p.bloodAlpha - dt * 0.55f);
    if (p.statusTimer > 0.0f) { p.statusTimer -= dt; if (p.statusTimer <= 0.0f) p.statusMsg[0] = '\0'; }
    if (p.attackCooldown > 0.0f) p.attackCooldown -= dt;
    if (p.trapCooldown > 0.0f) p.trapCooldown -= dt;

    // Stunned Player-Granny
    if (p.isGranny && p.stunTimer > 0.0f) {
        p.stunTimer -= dt;
        if (p.stunTimer <= 0.0f) {
            p.stunTimer = 0.0f;
            SetPlayerStatus(p, "RECUPERADA DEL STUN!", 2.0f);
        }
        return;
    }

    if (p.isDowned) return;

    // Look (Right Stick)
    p.angle += pad.lookX * 2.4f * dt;
    p.pitch += pad.lookY * 180.0f * dt;
    if (p.pitch < -110.0f) p.pitch = -110.0f;
    if (p.pitch > 110.0f) p.pitch = 110.0f;

    // Bear Trap struggle (Hold L1)
    if (p.inBearTrap) {
        if (pad.Held(BTN_L1)) {
            p.trapProgress += dt;
            if (p.trapProgress >= 2.2f) {
                p.inBearTrap = false;
                p.trapProgress = 0.0f;
                SetPlayerStatus(p, "LIBERADO DE LA TRAMPA!", 2.0f);
            }
        } else {
            p.trapProgress = fmaxf(0.0f, p.trapProgress - dt * 0.4f);
        }
        return;
    }

    // Crouch (Circle) for Survivors
    if (!p.isGranny && pad.Down(BTN_CIRCLE)) {
        p.isCrouching = !p.isCrouching;
    }

    // Movement (Left Stick)
    float speed = p.isGranny
        ? GetDifficultyGrannySpeed(Diff)
        : (p.isCrouching ? 1.8f : ((pad.Held(BTN_L3) || pad.Held(BTN_L2)) ? 4.4f : 3.2f));

    if (!p.isHiding) {
        float cosA = cosf(p.angle), sinA = sinf(p.angle);
        float vx = (cosA * pad.moveY - sinA * pad.moveX) * speed * dt;
        float vy = (sinA * pad.moveY + cosA * pad.moveX) * speed * dt;

        if (!IsSolidForMove(worldId, p.x + vx, p.y, p.isGranny)) p.x += vx;
        if (!IsSolidForMove(worldId, p.x, p.y + vy, p.isGranny)) p.y += vy;

        if (fabsf(pad.moveX) > 0.1f || fabsf(pad.moveY) > 0.1f) {
            p.bobPhase += dt * (p.isCrouching ? 5.0f : 9.0f);
        }
    }

    // Granny-specific actions
    if (p.isGranny) {
        // Attack (R2 / R1 / Cross)
        if (p.attackCooldown <= 0.0f && (pad.Down(BTN_R2) || pad.Down(BTN_R1) || pad.Down(BTN_CROSS))) {
            p.attackCooldown = 1.0f;
            for (int t = 0; t < PlayerCount; t++) {
                if (t == idx || !Players[t].active || Players[t].isGranny || Players[t].isDowned || Players[t].isHiding) continue;
                if (Dist2D(p.x, p.y, Players[t].x, Players[t].y) <= 1.65f) {
                    char cause[48];
                    snprintf(cause, sizeof(cause), "GRANNY P%d", idx + 1);
                    OnSurvivorCaught(t, cause);
                    SetPlayerStatus(p, "GOLPE A SUPERVIVIENTE!", 1.8f);
                    break;
                }
            }
        }
        // Place Bear Trap (Triangle)
        if (p.trapCooldown <= 0.0f && pad.Down(BTN_TRIANGLE)) {
            int slot = -1;
            for (int i = 0; i < MAX_TRAPS; i++) {
                if (!Traps[i].active) { slot = i; break; }
            }
            if (slot < 0) slot = 0;
            Traps[slot].active = true;
            Traps[slot].x = p.x + cosf(p.angle) * 0.8f;
            Traps[slot].y = p.y + sinf(p.angle) * 0.8f;
            Traps[slot].ownerWorld = worldId;
            p.trapCooldown = 12.0f;
            SetPlayerStatus(p, "TRAMPA DE OSO COLOCADA!", 2.0f);
        }
        return;
    }

    // Survivor: Check Bear Traps
    for (int i = 0; i < MAX_TRAPS; i++) {
        if (!Traps[i].active) continue;
        if (Traps[i].ownerWorld != -1 && Traps[i].ownerWorld != worldId) continue;
        if (Dist2D(p.x, p.y, Traps[i].x, Traps[i].y) < 0.55f) {
            Traps[i].active = false;
            p.inBearTrap = true;
            p.trapProgress = 0.0f;
            p.bloodAlpha = 0.9f;
            SetPlayerStatus(p, "TRAMPA DE OSO! MANTEN L1 PARA SOLTAR", 3.5f);
            return;
        }
    }

    // Hide in Closet (Triangle)
    if (pad.Down(BTN_TRIANGLE)) {
        if (p.isHiding) {
            p.isHiding = false;
            SetPlayerStatus(p, "SALISTE DEL ESCONDITE", 1.5f);
        } else {
            int fx = (int)(p.x + cosf(p.angle) * 1.1f);
            int fy = (int)(p.y + sinf(p.angle) * 1.1f);
            if (GetTile(worldId, fx, fy) == TILE_HIDING_SPOT) {
                p.isHiding = true;
                SetPlayerStatus(p, "ESCONDIDO (TRIANGULO PARA SALIR)", 2.0f);
            }
        }
    }

    // Drop Item (Square)
    if (p.heldItem != ITEM_NONE && pad.Down(BTN_SQUARE)) {
        for (int i = 0; i < MAX_ITEMS; i++) {
            if (Items[i].collected && Items[i].type == p.heldItem && (Items[i].ownerWorld == -1 || Items[i].ownerWorld == worldId)) {
                Items[i].collected = false;
                Items[i].x = p.x + cosf(p.angle) * 0.6f;
                Items[i].y = p.y + sinf(p.angle) * 0.6f;
                break;
            }
        }
        p.heldItem = ITEM_NONE;
        p.weaponAmmo = 0;
        SetPlayerStatus(p, "OBJETO SOLTADO", 1.5f);
    }

    // Fire Weapon to Stun ANY Granny (R2 / R1)
    if ((p.heldItem == ITEM_SHOTGUN || p.heldItem == ITEM_CROSSBOW) && p.weaponAmmo > 0 &&
        (pad.Down(BTN_R2) || pad.Down(BTN_R1))) {
        p.weaponAmmo--;
        FireWeaponStun(p, p.heldItem == ITEM_SHOTGUN ? "ESCOPETA" : "BALLESTA");
    }

    // Interact / Open Door / Unlock Exit / Pick Up / Revive (Cross)
    if (pad.Down(BTN_CROSS)) {
        // 1. Revive downed teammate
        if (Mode == MODE_NORMAL || Mode == MODE_PLAYER_GRANNY) {
            for (int t = 0; t < PlayerCount; t++) {
                if (t != idx && Players[t].active && Players[t].isDowned && Dist2D(p.x, p.y, Players[t].x, Players[t].y) < 1.8f) {
                    Players[t].isDowned = false;
                    Players[t].bloodAlpha = 0.0f;
                    SetPlayerStatus(p, "REANIMASTE A TU COMPANERO!", 2.2f);
                    SetPlayerStatus(Players[t], "TE HAN REANIMADO!", 2.2f);
                    return;
                }
            }
        }

        // 2. Doors / Exit Door / Sauna Trap
        int fx = (int)(p.x + cosf(p.angle) * 1.15f);
        int fy = (int)(p.y + sinf(p.angle) * 1.15f);
        uint8_t frontTile = GetTile(worldId, fx, fy);
        if (frontTile == TILE_DOOR_CLOSED) {
            SetTile(worldId, fx, fy, TILE_DOOR_OPEN);
            SetPlayerStatus(p, "PUERTA ABIERTA", 1.5f);
            return;
        } else if (frontTile == TILE_DOOR_OPEN) {
            SetTile(worldId, fx, fy, TILE_DOOR_CLOSED);
            SetPlayerStatus(p, "PUERTA CERRADA", 1.5f);
            return;
        } else if (frontTile == TILE_SAUNA_DOOR) {
            // Sauna stuns any Granny inside the basement sauna room (x:1..5, y:19..22)
            float stunSec = GetDifficultyStunSeconds(Diff);
            for (int g = 0; g < MAX_GRANNYS; g++) {
                if (Grannys[g].active && Grannys[g].x < 6.0f && Grannys[g].y > 18.0f) {
                    Grannys[g].stunTimer = stunSec;
                }
            }
            for (int t = 0; t < PlayerCount; t++) {
                if (Players[t].active && Players[t].isGranny && Players[t].x < 6.0f && Players[t].y > 18.0f) {
                    Players[t].stunTimer = stunSec;
                    SetPlayerStatus(Players[t], "ATURDIDA EN LA SAUNA!", 3.0f);
                }
            }
            SetPlayerStatus(p, "SAUNA ACTIVADA!", 2.0f);
            return;
        } else if (frontTile == TILE_EXIT_DOOR) {
            bool& padLock = (Mode == MODE_SPEEDRUN) ? p.hasUnlockedPadlock : SharedPadlockUnlocked;
            bool& mastLock = (Mode == MODE_SPEEDRUN) ? p.hasUnlockedMaster : SharedMasterUnlocked;
            if (p.heldItem == ITEM_PADLOCK_KEY && !padLock) {
                padLock = true;
                p.heldItem = ITEM_NONE;
                SetPlayerStatus(p, "CANDADO ABIERTO!", 2.5f);
            } else if (p.heldItem == ITEM_MASTER_KEY && !mastLock) {
                mastLock = true;
                p.heldItem = ITEM_NONE;
                SetPlayerStatus(p, "CERRADURA MAESTRA ABIERTA!", 2.5f);
            } else {
                SetPlayerStatus(p, "NECESITAS LLAVE DE CANDADO Y LLAVE MAESTRA", 2.5f);
            }
            if (padLock && mastLock) {
                SetTile(worldId, 11, 0, TILE_EXIT_OPEN);
                SetTile(worldId, 12, 0, TILE_EXIT_OPEN);
                ShowBanner("PUERTA DE SALIDA ABIERTA! ESCAPA AHORA!", 4.0f);
            }
            return;
        }

        // 3. Pick up nearby item
        if (p.heldItem == ITEM_NONE) {
            for (int i = 0; i < MAX_ITEMS; i++) {
                if (Items[i].collected || Items[i].type == ITEM_NONE) continue;
                if (Items[i].ownerWorld != -1 && Items[i].ownerWorld != worldId) continue;
                if (Dist2D(p.x, p.y, Items[i].x, Items[i].y) < 1.35f) {
                    Items[i].collected = true;
                    p.heldItem = Items[i].type;
                    p.weaponAmmo = (p.heldItem == ITEM_SHOTGUN) ? 2 : (p.heldItem == ITEM_CROSSBOW ? 3 : 0);
                    const char* iName = "OBJETO";
                    if (p.heldItem == ITEM_PADLOCK_KEY) iName = "LLAVE DE CANDADO";
                    else if (p.heldItem == ITEM_MASTER_KEY) iName = "LLAVE MAESTRA";
                    else if (p.heldItem == ITEM_SHOTGUN) iName = "ESCOPETA (R2: STUN)";
                    else if (p.heldItem == ITEM_CROSSBOW) iName = "BALLESTA (R2: STUN)";
                    SetPlayerStatus(p, iName, 2.5f);
                    return;
                }
            }
        }
    }

    // Check Escape Win Condition (stepping through open north exit door)
    if (p.y < 1.1f && p.x > 10.5f && p.x < 13.5f && GetTile(worldId, 11, 0) == TILE_EXIT_OPEN) {
        if (Mode == MODE_SPEEDRUN) {
            int mins = (int)(MatchTimer / 60.0f);
            float secs = MatchTimer - mins * 60.0f;
            char title[96], sub[128];
            snprintf(title, sizeof(title), "GANADOR SPEEDRUN: P%d!", idx + 1);
            snprintf(sub, sizeof(sub), "TIEMPO: %02d:%05.2f  |  DIFICULTAD: %s", mins, secs, GetDifficultyName(Diff));
            EndMatch(title, sub, GetPlayerColorU32(idx));
        } else {
            char title[96], sub[128];
            snprintf(title, sizeof(title), "ESCAPARON DE GRANNY!");
            snprintf(sub, sizeof(sub), "P%d ABRIO LA SALIDA EN EL DIA %d", idx + 1, CurrentDay);
            EndMatch(title, sub, MakeColor(70, 235, 110));
        }
    }
}

void GameWorld::FireWeaponStun(PlayerState& shooter, const char* weaponName) {
    float cosA = cosf(shooter.angle), sinA = sinf(shooter.angle);
    float stunSec = GetDifficultyStunSeconds(Diff);
    bool hitAny = false;

    // 1. Check all AI Grannys (supports both shared AI and personal Speedrun Granny)
    for (int g = 0; g < MAX_GRANNYS; g++) {
        if (!Grannys[g].active) continue;
        if (Mode == MODE_SPEEDRUN && Grannys[g].assignedPlayer != shooter.index) continue;
        float dx = Grannys[g].x - shooter.x;
        float dy = Grannys[g].y - shooter.y;
        float dist = sqrtf(dx * dx + dy * dy);
        if (dist < 10.0f && dist > 0.1f) {
            float dot = (dx * cosA + dy * sinA) / dist;
            if (dot > 0.88f) {
                Grannys[g].stunTimer = stunSec;
                hitAny = true;
            }
        }
    }

    // 2. Check all Player-Controlled Grannys (Infection / InfectionPlayerGranny / PlayerGranny)
    for (int t = 0; t < PlayerCount; t++) {
        if (t == shooter.index || !Players[t].active || !Players[t].isGranny) continue;
        float dx = Players[t].x - shooter.x;
        float dy = Players[t].y - shooter.y;
        float dist = sqrtf(dx * dx + dy * dy);
        if (dist < 10.0f && dist > 0.1f) {
            float dot = (dx * cosA + dy * sinA) / dist;
            if (dot > 0.88f) {
                Players[t].stunTimer = stunSec;
                Players[t].bloodAlpha = 0.85f;
                char gMsg[96];
                snprintf(gMsg, sizeof(gMsg), "ATURDIDA POR %s (%ds)!", weaponName, (int)stunSec);
                SetPlayerStatus(Players[t], gMsg, 3.5f);
                hitAny = true;
            }
        }
    }

    if (hitAny) {
        char msg[96];
        snprintf(msg, sizeof(msg), "GRANNY ATURDIDA (%ds)!", (int)stunSec);
        SetPlayerStatus(shooter, msg, 2.5f);
    } else {
        SetPlayerStatus(shooter, "DISPARO FALLADO", 1.5f);
    }
}

void GameWorld::UpdateAIGranny(int gIdx, float dt) {
    AIGranny& g = Grannys[gIdx];
    if (g.attackCooldown > 0.0f) g.attackCooldown -= dt;
    if (g.stunTimer > 0.0f) {
        g.stunTimer -= dt;
        return;
    }

    // Pick target Survivor
    int targetIdx = -1;
    float bestDist = 9999.0f;

    if (g.assignedPlayer >= 0) {
        int p = g.assignedPlayer;
        if (Players[p].active && !Players[p].isDowned && !Players[p].isHiding) {
            targetIdx = p;
            bestDist = Dist2D(g.x, g.y, Players[p].x, Players[p].y);
        }
    } else {
        for (int p = 0; p < PlayerCount; p++) {
            if (!Players[p].active || Players[p].isGranny || Players[p].isDowned || Players[p].isHiding) continue;
            float d = Dist2D(g.x, g.y, Players[p].x, Players[p].y);
            if (d < bestDist) {
                bestDist = d;
                targetIdx = p;
            }
        }
    }

    float tx = g.targetX, ty = g.targetY;
    if (targetIdx >= 0 && bestDist < 12.0f) {
        tx = Players[targetIdx].x;
        ty = Players[targetIdx].y;
    } else {
        g.patrolTimer -= dt;
        if (g.patrolTimer <= 0.0f || Dist2D(g.x, g.y, g.targetX, g.targetY) < 0.8f) {
            static const float waypoints[6][2] = {
                {11.5f, 3.5f}, {4.5f, 7.5f}, {19.5f, 7.5f}, {11.5f, 11.5f}, {11.5f, 16.5f}, {19.5f, 20.5f}
            };
            int wp = FastRand(6);
            g.targetX = waypoints[wp][0];
            g.targetY = waypoints[wp][1];
            g.patrolTimer = 5.0f;
        }
        tx = g.targetX;
        ty = g.targetY;
    }

    // Move Granny at difficulty-scaled speed
    float dx = tx - g.x, dy = ty - g.y;
    float d = sqrtf(dx * dx + dy * dy);
    if (d > 0.1f) {
        float spd = GetDifficultyGrannySpeed(Diff) * dt;
        float vx = (dx / d) * spd;
        float vy = (dy / d) * spd;
        int wId = g.assignedPlayer;
        if (!IsSolidForMove(wId, g.x + vx, g.y, true)) g.x += vx;
        if (!IsSolidForMove(wId, g.x, g.y + vy, true)) g.y += vy;
        g.angle = atan2f(dy, dx);
        g.walkPhase += dt * 7.0f;
    }

    // Catch Survivor if close
    if (targetIdx >= 0 && g.attackCooldown <= 0.0f && Dist2D(g.x, g.y, Players[targetIdx].x, Players[targetIdx].y) < 1.15f) {
        g.attackCooldown = 1.6f;
        OnSurvivorCaught(targetIdx, "GRANNY IA");
    }
}

void GameWorld::OnSurvivorCaught(int playerIdx, const char* cause) {
    PlayerState& p = Players[playerIdx];
    if (!p.active || p.isGranny || p.isDowned) return;
    p.bloodAlpha = 1.0f;

    // 1. Infection modes: 1 single day, death = become Granny
    if (Mode == MODE_INFECTION || Mode == MODE_INFECTION_PLAYER_GRANNY) {
        ConvertToGranny(playerIdx);
        int alive = CountAliveSurvivors();
        if (alive <= 0) {
            EndMatch("INFECCION COMPLETA!", "TODOS LOS JUGADORES SON GRANNY", MakeColor(255, 65, 65));
        } else {
            char msg[96];
            snprintf(msg, sizeof(msg), "P%d INFECTADO POR %s! QUEDAN %d SUPERVIVIENTES", playerIdx + 1, cause, alive);
            ShowBanner(msg, 3.5f);
        }
        return;
    }

    // 2. Speedrun mode: reset that player back to bedroom
    if (Mode == MODE_SPEEDRUN) {
        p.x = 3.5f;
        p.y = 2.5f;
        SetPlayerStatus(p, "ATRAPADO! REINICIADO EN DORMITORIO", 3.0f);
        return;
    }

    // 3. Normal & PlayerGranny modes: 5-day system + teammate revive
    p.isDowned = true;
    p.inBearTrap = false;
    SetPlayerStatus(p, "ABATIDO! ESPERA REANIMACION (X) O NUEVO DIA", 5.0f);

    if (CountAliveSurvivors() <= 0) {
        AdvanceDayOrEnd();
    }
}

void GameWorld::ConvertToGranny(int playerIdx) {
    PlayerState& p = Players[playerIdx];
    p.isGranny = true;
    p.isDowned = false;
    p.isCrouching = false;
    p.isHiding = false;
    p.inBearTrap = false;
    p.heldItem = ITEM_NONE;
    p.x = 12.0f;
    p.y = 16.5f;
    SetPlayerStatus(p, "AHORA ERES GRANNY! CAZA A LOS SUPERVIVIENTES!", 4.0f);
}

void GameWorld::AdvanceDayOrEnd() {
    CurrentDay++;
    if (CurrentDay > 5) {
        const char* title = (Mode == MODE_PLAYER_GRANNY) ? "GRANNY GANA (DIA 5)!" : "GAME OVER - DIA 5";
        EndMatch(title, "NINGUN SUPERVIVIENTE LOGRO ESCAPAR", MakeColor(255, 60, 60));
        return;
    }
    char msg[96];
    snprintf(msg, sizeof(msg), "DIA %d DE 5 - TODOS LOS SUPERVIVIENTES REAPARECEN", CurrentDay);
    ShowBanner(msg, 4.0f);
    ResetPlayersForDay();
}

int GameWorld::CountAliveSurvivors() const {
    int c = 0;
    for (int p = 0; p < PlayerCount; p++) {
        if (Players[p].active && !Players[p].isGranny && !Players[p].isDowned) c++;
    }
    return c;
}

void GameWorld::EndMatch(const char* title, const char* sub, uint32_t col) {
    MatchOver = true;
    Screen = APP_MATCH_OVER;
    snprintf(MatchTitle, sizeof(MatchTitle), "%s", title);
    snprintf(MatchSubtitle, sizeof(MatchSubtitle), "%s", sub);
    MatchColor = col;
}
