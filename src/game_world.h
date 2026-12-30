#pragma once
#include "types.h"
#include "input_ps4.h"

class GameWorld {
public:
    AppScreen Screen = APP_MENU;
    GameMode Mode = MODE_NORMAL;
    Difficulty Diff = DIFF_NORMAL;
    int PlayerCount = 2;
    int StartingGrannyIdx = -1; // -1 = Random, 0..3 = P1..P4
    int MenuCursor = 0;

    int CurrentDay = 1;
    float MatchTimer = 0.0f;
    bool MatchOver = false;
    char MatchTitle[96] = {};
    char MatchSubtitle[128] = {};
    uint32_t MatchColor = 0;

    char BannerMsg[128] = {};
    float BannerTimer = 0.0f;

    // Shared house map + per-player map copies for Speedrun isolated houses
    uint8_t SharedMap[MAP_H][MAP_W];
    uint8_t SpeedrunMaps[MAX_PLAYERS][MAP_H][MAP_W];

    bool SharedPadlockUnlocked = false;
    bool SharedMasterUnlocked = false;

    PlayerState Players[MAX_PLAYERS];
    AIGranny Grannys[MAX_GRANNYS];
    WorldItem Items[MAX_ITEMS];
    BearTrap Traps[MAX_TRAPS];

    void InitMenu();
    void StartMatch();
    void Update(const PS4InputManager& input, float dt);

    uint8_t GetTile(int worldId, int tx, int ty) const;
    void SetTile(int worldId, int tx, int ty, uint8_t tile);
    bool IsSolidForMove(int worldId, float x, float y, bool isGranny) const;

    Viewport GetPlayerViewport(int playerIndex) const;

private:
    void BuildBaseHouseMap(uint8_t dst[MAP_H][MAP_W]);
    void SpawnItemsForWorld(int worldId, int& slot);
    void ResetPlayersForDay();
    void UpdateMenu(const PS4InputManager& input);
    void UpdateGameplay(const PS4InputManager& input, float dt);
    void UpdatePlayer(int idx, const PadState& pad, float dt);
    void UpdateAIGranny(int gIdx, float dt);
    void OnSurvivorCaught(int playerIdx, const char* cause);
    void ConvertToGranny(int playerIdx);
    void AdvanceDayOrEnd();
    void ShowBanner(const char* msg, float sec = 3.5f);
    void SetPlayerStatus(PlayerState& p, const char* msg, float sec = 2.5f);
    void EndMatch(const char* title, const char* sub, uint32_t col);
    int CountAliveSurvivors() const;
    void FireWeaponStun(PlayerState& shooter, const char* weaponName);
};
