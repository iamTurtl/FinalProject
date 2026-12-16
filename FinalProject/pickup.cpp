#include "pickup.h"
#include <algorithm>
#include <cmath>

static Vector2 ClampPickupPos(Vector2 pos) {
    if (pos.x < 36.0f) pos.x = 36.0f;
    if (pos.x > SCREEN_WIDTH - 36.0f) pos.x = SCREEN_WIDTH - 36.0f;
    if (pos.y < 235.0f) pos.y = 235.0f;
    if (pos.y > SCREEN_HEIGHT - 95.0f) pos.y = SCREEN_HEIGHT - 95.0f;
    return pos;
}

void SpawnPickup(std::vector<Pickup>& pickups, PickupType type, Vector2 pos) {
    Pickup p{};
    p.type = type;
    p.pos = ClampPickupPos(pos);
    p.radius = PICKUP_RADIUS;
    p.lifeTimer = PICKUP_LIFETIME;
    p.animTime = static_cast<float>(GetRandomValue(0, 628)) / 100.0f;
    p.active = true;
    pickups.push_back(p);
}

void SpawnRandomPickup(std::vector<Pickup>& pickups, Vector2 pos) {
    PickupType type = static_cast<PickupType>(GetRandomValue(0, 3));
    SpawnPickup(pickups, type, pos);
}

void MaybeSpawnEnemyDrop(std::vector<Pickup>& pickups, Vector2 pos, bool isGuard) {
    int chance = isGuard ? PICKUP_DROP_CHANCE_GUARD : PICKUP_DROP_CHANCE_NORMAL;
    if (GetRandomValue(0, 99) < chance) {
        SpawnRandomPickup(pickups, pos);
    }
}

void SpawnAllPickupsForTest(std::vector<Pickup>& pickups, Vector2 center) {
    // 將橫排中心限制在畫面內，避免靠邊時道具擠在一起
    float cx = center.x;
    if (cx < 300.0f) cx = 300.0f;
    if (cx > SCREEN_WIDTH - 300.0f) cx = SCREEN_WIDTH - 300.0f;

    // 與玩家拉開 170px 垂直距離（大於磁吸半徑 140px），避免剛按 F7 就直接吸走
    float rowY = (center.y >= 420.0f) ? (center.y - 170.0f) : (center.y + 170.0f);
    if (rowY < 250.0f) rowY = 250.0f;
    if (rowY > SCREEN_HEIGHT - 110.0f) rowY = SCREEN_HEIGHT - 110.0f;

    // 4 個道具橫向間距 170px（大於磁吸半徑 140px），可明確挑選單一道具撿取
    const float spacing = 170.0f;
    const PickupType types[4] = {
        PickupType::HEAL,
        PickupType::SHIELD,
        PickupType::RAPID_FIRE,
        PickupType::TWIN_SHOT
    };

    for (int i = 0; i < 4; ++i) {
        float offsetX = (static_cast<float>(i) - 1.5f) * spacing;
        SpawnPickup(pickups, types[i], { cx + offsetX, rowY });
    }
}

void UpdatePickups(std::vector<Pickup>& pickups, Player& player, float dt, bool magnetAssist) {
    if (dt <= 0.0f) return;

    for (auto& p : pickups) {
        if (!p.active) continue;

        p.animTime += dt;
        p.lifeTimer -= dt;
        if (p.lifeTimer <= 0.0f) {
            p.active = false;
            continue;
        }

        // 磁吸輔助模式（Easy Mode）
        if (magnetAssist) {
            float dx = player.pos.x - p.pos.x;
            float dy = player.pos.y - p.pos.y;
            float distSq = dx * dx + dy * dy;
            if (distSq > 0.001f && distSq <= PICKUP_MAGNET_RADIUS * PICKUP_MAGNET_RADIUS) {
                float dist = std::sqrt(distSq);
                p.pos.x += (dx / dist) * PICKUP_MAGNET_SPEED * dt;
                p.pos.y += (dy / dist) * PICKUP_MAGNET_SPEED * dt;
            }
        }

        // 玩家撿取判定
        if (CheckCollisionCircles(p.pos, p.radius, player.pos, player.radius + 6.0f)) {
            if (p.type == PickupType::HEAL) {
                HealPlayer(player, PICKUP_HEAL_AMOUNT);
            }
            else if (p.type == PickupType::SHIELD) {
                AddPlayerShield(player, 1);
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

        // 剩餘不到 3 秒時閃爍提示即將消失
        if (p.lifeTimer < 3.0f && (static_cast<int>(p.lifeTimer * 10.0f) % 2 == 0)) {
            continue;
        }

        float bob = 3.2f * std::sin(p.animTime * 4.5f);
        Vector2 drawPos = { p.pos.x, p.pos.y + bob };
        float pulse = 2.0f * std::sin(p.animTime * 6.0f);

        Color mainCol = GREEN;
        const char* tag = "HP";
        if (p.type == PickupType::SHIELD) {
            mainCol = SKYBLUE;
            tag = "S";
        }
        else if (p.type == PickupType::RAPID_FIRE) {
            mainCol = ORANGE;
            tag = "R";
        }
        else if (p.type == PickupType::TWIN_SHOT) {
            mainCol = GOLD;
            tag = "2X";
        }

        // 外圈微光
        DrawCircleV(drawPos, p.radius + 6.0f + pulse, Fade(mainCol, 0.20f));
        DrawCircleLines(static_cast<int>(drawPos.x), static_cast<int>(drawPos.y),
            p.radius + 4.0f + pulse * 0.5f, Fade(mainCol, 0.75f));

        // 依道具類型繪製外型
        if (p.type == PickupType::HEAL) {
            DrawCircleV(drawPos, p.radius, Fade(Color{ 16, 36, 26, 255 }, 0.92f));
            DrawCircleLines(static_cast<int>(drawPos.x), static_cast<int>(drawPos.y), p.radius, GREEN);
            DrawRectangle(static_cast<int>(drawPos.x - 3), static_cast<int>(drawPos.y - 8), 6, 16, GREEN);
            DrawRectangle(static_cast<int>(drawPos.x - 8), static_cast<int>(drawPos.y - 3), 16, 6, GREEN);
        }
        else if (p.type == PickupType::SHIELD) {
            DrawPoly(drawPos, 6, p.radius + 1.0f, 30.0f, Fade(Color{ 14, 34, 52, 255 }, 0.92f));
            DrawPolyLinesEx(drawPos, 6, p.radius + 1.0f, 30.0f, 2.2f, SKYBLUE);
            int tw = MeasureText(tag, 14);
            DrawText(tag, static_cast<int>(drawPos.x) - tw / 2, static_cast<int>(drawPos.y) - 7, 14, WHITE);
        }
        else if (p.type == PickupType::RAPID_FIRE) {
            DrawPoly(drawPos, 4, p.radius + 2.0f, 0.0f, Fade(Color{ 52, 26, 12, 255 }, 0.92f));
            DrawPolyLinesEx(drawPos, 4, p.radius + 2.0f, 0.0f, 2.2f, ORANGE);
            int tw = MeasureText(tag, 14);
            DrawText(tag, static_cast<int>(drawPos.x) - tw / 2, static_cast<int>(drawPos.y) - 7, 14, YELLOW);
        }
        else {
            DrawPoly(drawPos, 8, p.radius + 1.0f, 22.5f, Fade(Color{ 52, 40, 12, 255 }, 0.92f));
            DrawPolyLinesEx(drawPos, 8, p.radius + 1.0f, 22.5f, 2.2f, GOLD);
            int tw = MeasureText(tag, 12);
            DrawText(tag, static_cast<int>(drawPos.x) - tw / 2, static_cast<int>(drawPos.y) - 6, 12, WHITE);
        }

        // 下方小標籤方便辨識
        int labelW = MeasureText(tag, 11);
        DrawText(tag, static_cast<int>(drawPos.x) - labelW / 2,
            static_cast<int>(drawPos.y + p.radius + 6.0f), 11, mainCol);
    }
}