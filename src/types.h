#pragma once
#include <stdint.h>
#include <math.h>

static constexpr int SCREEN_W = 1920;
static constexpr int SCREEN_H = 1080;
static constexpr int MAX_PLAYERS = 4;
static constexpr int MAX_ITEMS = 16;
static constexpr int MAX_TRAPS = 16;
static constexpr int MAX_GRANNYS = 4;
static constexpr int MAP_W = 24;
static constexpr int MAP_H = 24;

enum GameMode : int {
    MODE_NORMAL = 0,
    MODE_SPEEDRUN = 1,
    MODE_INFECTION = 2,
    MODE_INFECTION_PLAYER_GRANNY = 3,
    MODE_PLAYER_GRANNY = 4,
    MODE_COUNT = 5
};

enum Difficulty : int {
    DIFF_EASY = 0,
    DIFF_NORMAL = 1,
    DIFF_HARD = 2,
    DIFF_EXTREME = 3,
    DIFF_COUNT = 4
};

enum AppScreen : int {
    APP_MENU = 0,
    APP_PLAYING = 1,
    APP_PAUSED = 2,
    APP_MATCH_OVER = 3
};

enum TileType : uint8_t {
    TILE_EMPTY = 0,
    TILE_WOOD_WALL = 1,
    TILE_STONE_WALL = 2,
    TILE_DOOR_CLOSED = 3,
    TILE_DOOR_OPEN = 4,
    TILE_EXIT_DOOR = 5,
    TILE_EXIT_OPEN = 6,
    TILE_HIDING_SPOT = 7,
    TILE_SAUNA_DOOR = 8
};

enum ItemType : int {
    ITEM_NONE = 0,
    ITEM_MASTER_KEY = 1,
    ITEM_PADLOCK_KEY = 2,
    ITEM_SHOTGUN = 3,
    ITEM_CROSSBOW = 4
};

struct Viewport {
    int x, y, w, h;
};

struct WorldItem {
    ItemType type;
    float x, y;
    bool collected;
    int ownerWorld; // -1 = shared, 0..3 = speedrun isolated world
};

struct BearTrap {
    float x, y;
    bool active;
    int ownerWorld; // -1 = shared, 0..3 = speedrun isolated world
};

struct PlayerState {
    int index;
    bool active;
    bool isGranny;
    bool isDowned;
    bool isCrouching;
    bool isHiding;
    bool inBearTrap;
    bool escaped;

    float x, y;
    float angle;      // yaw radians
    float pitch;      // vertical look offset pixels
    float bobPhase;

    ItemType heldItem;
    int weaponAmmo;

    float trapProgress;
    float bloodAlpha;
    float stunTimer;
    float attackCooldown;
    float trapCooldown;
    float statusTimer;
    char statusMsg[96];

    // Speedrun per-player house unlock flags
    bool hasUnlockedPadlock;
    bool hasUnlockedMaster;
};

struct AIGranny {
    bool active;
    int assignedPlayer; // -1 = hunts nearest survivor, 0..3 = Speedrun personal Granny
    float x, y;
    float angle;
    float stunTimer;
    float attackCooldown;
    float patrolTimer;
    float targetX, targetY;
    float walkPhase;
};

inline float GetDifficultyGrannySpeed(Difficulty d) {
    switch (d) {
        case DIFF_EASY:    return 2.2f;
        case DIFF_NORMAL:  return 3.1f;
        case DIFF_HARD:    return 3.9f;
        case DIFF_EXTREME: return 5.0f;
        default:           return 3.1f;
    }
}

inline float GetDifficultyStunSeconds(Difficulty d) {
    switch (d) {
        case DIFF_EASY:    return 120.0f;
        case DIFF_NORMAL:  return 60.0f;
        case DIFF_HARD:    return 30.0f;
        case DIFF_EXTREME: return 15.0f;
        default:           return 60.0f;
    }
}

inline const char* GetDifficultyName(Difficulty d) {
    switch (d) {
        case DIFF_EASY:    return "EASY";
        case DIFF_NORMAL:  return "NORMAL";
        case DIFF_HARD:    return "HARD";
        case DIFF_EXTREME: return "EXTREME";
        default:           return "NORMAL";
    }
}

inline const char* GetModeName(GameMode m) {
    switch (m) {
        case MODE_NORMAL:                  return "MODO NORMAL (CO-OP 5 DIAS)";
        case MODE_SPEEDRUN:                return "MODO SPEEDRUN (CASA SOLA 1-4P)";
        case MODE_INFECTION:               return "MODO INFECCION (1 DIA + IA)";
        case MODE_INFECTION_PLAYER_GRANNY: return "INFECCION CON JUGADOR (1 DIA)";
        case MODE_PLAYER_GRANNY:           return "MODO JUGADOR (1 GRANNY VS 3)";
        default:                           return "MODO NORMAL";
    }
}

inline const char* GetModeDesc(GameMode m) {
    switch (m) {
        case MODE_NORMAL:
            return "1-4 jugadores cooperan contra Granny IA (5 dias). Reanima con X.";
        case MODE_SPEEDRUN:
            return "Cada jugador en su propia casa con su propia Granny. El primero en escapar gana!";
        case MODE_INFECTION:
            return "1 solo dia. Si mueres te vuelves otra Granny. Stuns y velocidad por dificultad.";
        case MODE_INFECTION_PLAYER_GRANNY:
            return "1 solo dia. 1 jugador empieza como Granny; cada victima se vuelve Granny.";
        case MODE_PLAYER_GRANNY:
            return "1 jugador controla a Granny (bate + trampas) contra 3 supervivientes (5 dias).";
        default:
            return "";
    }
}

inline uint32_t MakeColor(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    // PS4 VideoOut BGRA8888 (little endian 0xAARRGGBB)
    return ((uint32_t)a << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

inline uint32_t GetPlayerColorU32(int idx) {
    switch (idx) {
        case 0: return MakeColor(70, 150, 255);  // P1 Blue
        case 1: return MakeColor(255, 75, 75);   // P2 Red
        case 2: return MakeColor(70, 230, 95);   // P3 Green
        default: return MakeColor(240, 100, 230);// P4 Pink
    }
}
