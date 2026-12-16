#pragma once
#include "raylib.h"
#include "config.h"
#include "player.h"
#include <vector>

enum class PickupType {
    HEAL = 0,
    SHIELD = 1,
    RAPID_FIRE = 2,
    TWIN_SHOT = 3
};

struct Pickup {
    PickupType type = PickupType::HEAL;
    Vector2 pos{};
    float radius = PICKUP_RADIUS;
    float lifeTimer = PICKUP_LIFETIME;
    float animTime = 0.0f;
    bool active = false;
};

void SpawnPickup(std::vector<Pickup>& pickups, PickupType type, Vector2 pos);
void SpawnRandomPickup(std::vector<Pickup>& pickups, Vector2 pos);
void MaybeSpawnEnemyDrop(std::vector<Pickup>& pickups, Vector2 pos, bool isGuard = false);
void SpawnAllPickupsForTest(std::vector<Pickup>& pickups, Vector2 center);

void UpdatePickups(std::vector<Pickup>& pickups, Player& player, float dt, bool magnetAssist);
void DrawPickups(const std::vector<Pickup>& pickups);