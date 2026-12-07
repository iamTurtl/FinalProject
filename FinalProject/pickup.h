#pragma once
#include "raylib.h"
#include "player.h"
#include <vector>

enum class PickupType {
    HEAL,        // 補血
    SHIELD,      // 補護盾
    RAPID_FIRE,  // 限時射速＋彈速強化
    TWIN_SHOT    // 限時雙管增傷強化
};

struct Pickup {
    PickupType type;
    Vector2 pos;
    Vector2 vel;
    float radius;
    float lifeTimer;
    float bobPhase;
    bool active;
};

void SpawnPickup(std::vector<Pickup>& pickups, PickupType type, Vector2 pos);
void SpawnRandomPickup(std::vector<Pickup>& pickups, Vector2 pos);
void MaybeSpawnEnemyDrop(std::vector<Pickup>& pickups, Vector2 pos, bool isElite);
void SpawnAllPickupsForTest(std::vector<Pickup>& pickups, Vector2 center);

void UpdatePickups(std::vector<Pickup>& pickups, Player& player, float dt, bool magnetEnabled = false);
void DrawPickups(const std::vector<Pickup>& pickups);