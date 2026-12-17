#include "pickup.h"
#include <algorithm>
#include <cmath>

namespace PhantomDash {

    static Vector2 ClampPickupPos(Vector2 pos) {
        if (pos.x < 36.0f) pos.x = 36.0f;
        if (pos.x > SCREEN_WIDTH - 36.0f) pos.x = SCREEN_WIDTH - 36.0f;
        if (pos.y < 235.0f) pos.y = 235.0f;
        if (pos.y > SCREEN_HEIGHT - 95.0f) pos.y = SCREEN_HEIGHT - 95.0f;
        return pos;
    }

    Pickup::Pickup(PickupType type, Vector2 pos)
        : Entity(ClampPickupPos(pos), PICKUP_RADIUS, true),
        type_(type),
        lifeTimer_(PICKUP_LIFETIME),
        animTime_(static_cast<float>(GetRandomValue(0, 628)) / 100.0f) {
    }

    bool Pickup::Update(Player& player, float dt, bool magnetAssist) {
        if (!active_ || dt <= 0.0f) return false;

        animTime_ += dt;
        lifeTimer_ -= dt;
        if (lifeTimer_ <= 0.0f) {
            active_ = false;
            return false;
        }

        if (magnetAssist) {
            Vector2 pPos = player.GetPos();
            float dx = pPos.x - pos_.x;
            float dy = pPos.y - pos_.y;
            float distSq = dx * dx + dy * dy;
            if (distSq > 0.001f && distSq <= PICKUP_MAGNET_RADIUS * PICKUP_MAGNET_RADIUS) {
                float dist = std::sqrt(distSq);
                pos_.x += (dx / dist) * PICKUP_MAGNET_SPEED * dt;
                pos_.y += (dy / dist) * PICKUP_MAGNET_SPEED * dt;
            }
        }

        if (CollidesWith(player, 6.0f)) {
            if (type_ == PickupType::HEAL) {
                player.Heal(PICKUP_HEAL_AMOUNT);
            }
            else if (type_ == PickupType::SHIELD) {
                player.AddShield(1);
            }
            else if (type_ == PickupType::RAPID_FIRE) {
                player.ApplyRapidFire(PICKUP_BUFF_DURATION);
            }
            else if (type_ == PickupType::TWIN_SHOT) {
                player.ApplyTwinShot(PICKUP_BUFF_DURATION);
            }
            active_ = false;
            return true;
        }

        return false;
    }

    void Pickup::Draw() const {
        if (!active_) return;

        if (lifeTimer_ < 3.0f && (static_cast<int>(lifeTimer_ * 10.0f) % 2 == 0)) {
            return;
        }

        float bob = 3.2f * std::sin(animTime_ * 4.5f);
        Vector2 drawPos = { pos_.x, pos_.y + bob };
        float pulse = 2.0f * std::sin(animTime_ * 6.0f);

        Color mainCol = GREEN;
        const char* tag = "HP";
        if (type_ == PickupType::SHIELD) {
            mainCol = SKYBLUE;
            tag = "S";
        }
        else if (type_ == PickupType::RAPID_FIRE) {
            mainCol = ORANGE;
            tag = "R";
        }
        else if (type_ == PickupType::TWIN_SHOT) {
            mainCol = GOLD;
            tag = "2X";
        }

        DrawCircleV(drawPos, radius_ + 6.0f + pulse, Fade(mainCol, 0.20f));
        DrawCircleLines(static_cast<int>(drawPos.x), static_cast<int>(drawPos.y),
            radius_ + 4.0f + pulse * 0.5f, Fade(mainCol, 0.75f));

        if (type_ == PickupType::HEAL) {
            DrawCircleV(drawPos, radius_, Fade(Color{ 16, 36, 26, 255 }, 0.92f));
            DrawCircleLines(static_cast<int>(drawPos.x), static_cast<int>(drawPos.y), radius_, GREEN);
            DrawRectangle(static_cast<int>(drawPos.x - 3), static_cast<int>(drawPos.y - 8), 6, 16, GREEN);
            DrawRectangle(static_cast<int>(drawPos.x - 8), static_cast<int>(drawPos.y - 3), 16, 6, GREEN);
        }
        else if (type_ == PickupType::SHIELD) {
            DrawPoly(drawPos, 6, radius_ + 1.0f, 30.0f, Fade(Color{ 14, 34, 52, 255 }, 0.92f));
            DrawPolyLinesEx(drawPos, 6, radius_ + 1.0f, 30.0f, 2.2f, SKYBLUE);
            int tw = MeasureGameText(tag, 14);
            DrawGameText(tag, static_cast<int>(drawPos.x) - tw / 2, static_cast<int>(drawPos.y) - 7, 14, WHITE);
        }
        else if (type_ == PickupType::RAPID_FIRE) {
            DrawPoly(drawPos, 4, radius_ + 2.0f, 0.0f, Fade(Color{ 52, 26, 12, 255 }, 0.92f));
            DrawPolyLinesEx(drawPos, 4, radius_ + 2.0f, 0.0f, 2.2f, ORANGE);
            int tw = MeasureGameText(tag, 14);
            DrawGameText(tag, static_cast<int>(drawPos.x) - tw / 2, static_cast<int>(drawPos.y) - 7, 14, YELLOW);
        }
        else {
            DrawPoly(drawPos, 8, radius_ + 1.0f, 22.5f, Fade(Color{ 52, 40, 12, 255 }, 0.92f));
            DrawPolyLinesEx(drawPos, 8, radius_ + 1.0f, 22.5f, 2.2f, GOLD);
            int tw = MeasureGameText(tag, 12);
            DrawGameText(tag, static_cast<int>(drawPos.x) - tw / 2, static_cast<int>(drawPos.y) - 6, 12, WHITE);
        }

        int labelW = MeasureGameText(tag, 11);
        DrawGameText(tag, static_cast<int>(drawPos.x) - labelW / 2,
            static_cast<int>(drawPos.y + radius_ + 6.0f), 11, mainCol);
    }

    void SpawnPickup(std::vector<Pickup>& pickups, PickupType type, Vector2 pos) {
        pickups.emplace_back(type, pos);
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
        float cx = center.x;
        if (cx < 300.0f) cx = 300.0f;
        if (cx > SCREEN_WIDTH - 300.0f) cx = SCREEN_WIDTH - 300.0f;

        float rowY = (center.y >= 420.0f) ? (center.y - 170.0f) : (center.y + 170.0f);
        if (rowY < 250.0f) rowY = 250.0f;
        if (rowY > SCREEN_HEIGHT - 110.0f) rowY = SCREEN_HEIGHT - 110.0f;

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

    int UpdatePickups(std::vector<Pickup>& pickups, Player& player, float dt, bool magnetAssist) {
        if (dt <= 0.0f) return 0;

        int collected = 0;
        for (auto& p : pickups) {
            if (p.Update(player, dt, magnetAssist)) {
                ++collected;
            }
        }

        pickups.erase(
            std::remove_if(pickups.begin(), pickups.end(),
                [](const Pickup& p) { return !p.IsActive(); }),
            pickups.end()
        );
        return collected;
    }

    void DrawPickups(const std::vector<Pickup>& pickups) {
        for (const auto& p : pickups) {
            p.Draw();
        }
    }

} // namespace PhantomDash