#include "pickup.h"
#include "config.h"
#include <algorithm>
#include <cmath>

void SpawnPickup(std::vector<Pickup>& pickups, PickupType type, Vector2 pos) {
    Pickup p{};
    p.type = type;
    p.pos = pos;
    float angle = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
    float speed = static_cast<float>(GetRandomValue(45, 95));
    p.vel = { std::cos(angle) * speed, std::sin(angle) * speed };
    p.radius = PICKUP_RADIUS;
    p.lifeTimer = PICKUP_LIFETIME;
    p.bobPhase = static_cast<float>(GetRandomValue(0, 628)) / 100.0f;
    p.active = true;
    pickups.push_back(p);
}

void SpawnRandomPickup(std::vector<Pickup>& pickups, Vector2 pos) {
    // 權重分配：補血 20%、護盾 20%、射速 30%、雙管 30%（避免補品氾濫）
    int roll = GetRandomValue(0, 99);
    PickupType type;
    if (roll < 20) {
        type = PickupType::HEAL;
    }
    else if (roll < 40) {
        type = PickupType::SHIELD;
    }
    else if (roll < 70) {
        type = PickupType::RAPID_FIRE;
    }
    else {
        type = PickupType::TWIN_SHOT;
    }
    SpawnPickup(pickups, type, pos);
}

void MaybeSpawnEnemyDrop(std::vector<Pickup>& pickups, Vector2 pos, bool isElite) {
    int chance = isElite ? PICKUP_DROP_CHANCE_GUARD : PICKUP_DROP_CHANCE_NORMAL;
    if (GetRandomValue(0, 99) < chance) {
        SpawnRandomPickup(pickups, pos);
    }
}

void SpawnAllPickupsForTest(std::vector<Pickup>& pickups, Vector2 center) {
    float y = center.y - 90.0f;
    if (y < 230.0f) y = center.y + 90.0f;
    SpawnPickup(pickups, PickupType::HEAL, { center.x - 105.0f, y });
    SpawnPickup(pickups, PickupType::SHIELD, { center.x - 35.0f,  y });
    SpawnPickup(pickups, PickupType::RAPID_FIRE, { center.x + 35.0f,  y });
    SpawnPickup(pickups, PickupType::TWIN_SHOT, { center.x + 105.0f, y });
}

void UpdatePickups(std::vector<Pickup>& pickups, Player& player, float dt, bool magnetEnabled) {
    for (auto& p : pickups) {
        if (!p.active) continue;

        p.lifeTimer -= dt;
        if (p.lifeTimer <= 0.0f) {
            p.active = false;
            continue;
        }

        p.bobPhase += 4.5f * dt;

        // 彈出初速衰減
        p.pos.x += p.vel.x * dt;
        p.pos.y += p.vel.y * dt;
        float damp = std::exp(-5.0f * dt);
        p.vel.x *= damp;
        p.vel.y *= damp;

        // 僅在開啟「磁吸輔助（Easy）」時吸引道具
        if (magnetEnabled) {
            Vector2 toPlayer = { player.pos.x - p.pos.x, player.pos.y - p.pos.y };
            float dist = std::sqrt(toPlayer.x * toPlayer.x + toPlayer.y * toPlayer.y);
            if (dist < PICKUP_MAGNET_RADIUS && dist > 0.001f) {
                p.pos.x += (toPlayer.x / dist) * PICKUP_MAGNET_SPEED * dt;
                p.pos.y += (toPlayer.y / dist) * PICKUP_MAGNET_SPEED * dt;
            }
        }

        // 限制留在畫面內
        if (p.pos.x < 30.0f) p.pos.x = 30.0f;
        if (p.pos.x > SCREEN_WIDTH - 30.0f) p.pos.x = SCREEN_WIDTH - 30.0f;
        if (p.pos.y < 190.0f) p.pos.y = 190.0f;
        if (p.pos.y > SCREEN_HEIGHT - 30.0f) p.pos.y = SCREEN_HEIGHT - 30.0f;

        // 撿取判定
        if (CheckCollisionCircles(p.pos, p.radius, player.pos, player.radius + 4.0f)) {
            if (p.type == PickupType::HEAL) {
                HealPlayer(player, PICKUP_HEAL_AMOUNT);
            }
            else if (p.type == PickupType::SHIELD) {
                AddPlayerShield(player, PICKUP_SHIELD_AMOUNT);
            }
            else if (p.type == PickupType::RAPID_FIRE) {
                ApplyRapidFireBuff(player, PICKUP_BUFF_DURATION);
            }
            else if (p.type == PickupType::TWIN_SHOT) {
                ApplyTwinShotBuff(player, PICKUP_BUFF_DURATION);
            }
            p.active = false;
        }
    }

    pickups.erase(
        std::remove_if(pickups.begin(), pickups.end(),
            [](const Pickup& p) { return !p.active; }),
        pickups.end()
    );
}

void DrawPickups(const std::vector<Pickup>& pickups) {
    for (const auto& p : pickups) {
        if (!p.active) continue;

        if (p.lifeTimer < 3.0f && static_cast<int>(p.lifeTimer * 12.0f) % 2 == 0) {
            continue;
        }

        Vector2 drawPos = { p.pos.x, p.pos.y + std::sin(p.bobPhase) * 3.5f };

        if (p.type == PickupType::HEAL) {
            DrawCircleV(drawPos, p.radius, Color{ 35, 195, 95, 255 });
            DrawCircleLines(static_cast<int>(drawPos.x), static_cast<int>(drawPos.y), p.radius, WHITE);
            DrawRectangle(static_cast<int>(drawPos.x - 2), static_cast<int>(drawPos.y - 7), 4, 14, WHITE);
            DrawRectangle(static_cast<int>(drawPos.x - 7), static_cast<int>(drawPos.y - 2), 14, 4, WHITE);
        }
        else if (p.type == PickupType::SHIELD) {
            DrawPoly(drawPos, 6, p.radius + 1.0f, 30.0f, Color{ 45, 170, 245, 255 });
            DrawPolyLinesEx(drawPos, 6, p.radius + 1.0f, 30.0f, 2.0f, WHITE);
            DrawText("S", static_cast<int>(drawPos.x - 4), static_cast<int>(drawPos.y - 7), 14, WHITE);
        }
        else if (p.type == PickupType::RAPID_FIRE) {
            DrawPoly(drawPos, 4, p.radius + 2.0f, 0.0f, ORANGE);
            DrawPolyLinesEx(drawPos, 4, p.radius + 2.0f, 0.0f, 2.0f, YELLOW);
            DrawText("R", static_cast<int>(drawPos.x - 4), static_cast<int>(drawPos.y - 7), 14, WHITE);
        }
        else if (p.type == PickupType::TWIN_SHOT) {
            DrawCircleV(drawPos, p.radius, Color{ 215, 50, 50, 255 });
            DrawCircleLines(static_cast<int>(drawPos.x), static_cast<int>(drawPos.y), p.radius, GOLD);
            DrawText("2X", static_cast<int>(drawPos.x - 8), static_cast<int>(drawPos.y - 6), 13, GOLD);
        }
    }
}