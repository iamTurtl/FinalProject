#include "bullet.h"
#include <algorithm>
#include <cmath>

namespace PhantomDash {

    Bullet::Bullet(Vector2 origin, Vector2 dir, float speed, float radius,
        float length, int damage, bool fromPlayer, Color color)
        : Entity(origin, radius, true),
        vel_{ dir.x * speed, dir.y * speed },
        length_(length),
        damage_(damage),
        fromPlayer_(fromPlayer),
        color_(color) {
    }

    void Bullet::Update(float dt) {
        if (!active_ || dt <= 0.0f) return;

        pos_.x += vel_.x * dt;
        pos_.y += vel_.y * dt;

        const float margin = 64.0f;
        if (pos_.x < -margin || pos_.x > SCREEN_WIDTH + margin ||
            pos_.y < -margin || pos_.y > SCREEN_HEIGHT + margin) {
            active_ = false;
        }
    }

    void Bullet::Draw() const {
        if (!active_) return;

        float speed = std::sqrt(vel_.x * vel_.x + vel_.y * vel_.y);
        if (length_ > 0.0f && speed > 0.001f) {
            Vector2 dir = { vel_.x / speed, vel_.y / speed };

            // 長度與寬度控制（要再短改小 segLen 係數，要再寬調大 bodyThick 係數）
            float segLen = fromPlayer_
                ? std::max(length_ * 0.75f, radius_ * 1.0f)   // 玩家子彈
                : std::max(length_ * 0.85f, radius_ * 0.5f);  // 敵人與 Boss 彈幕
            float auraThick = radius_ * 2.85f;
            float bodyThick = radius_ * 1.95f;
            float coreThick = radius_ * 0.95f;

            Vector2 head = { pos_.x + dir.x * (segLen * 0.25f), pos_.y + dir.y * (segLen * 0.25f) };
            Vector2 tail = { pos_.x - dir.x * (segLen * 0.75f), pos_.y - dir.y * (segLen * 0.75f) };

            // 1. 外層寬輝光
            DrawLineEx(tail, head, auraThick, Fade(color_, 0.24f));
            DrawCircleV(pos_, auraThick * 0.55f, Fade(color_, 0.20f));

            // 2. 飽滿實心電漿主光束（圓頭膠囊外型）
            DrawLineEx(tail, head, bodyThick, color_);
            DrawCircleV(head, bodyThick * 0.5f, color_);
            DrawCircleV(tail, bodyThick * 0.5f, color_);

            // 3. 加粗亮白雷射光芯
            DrawLineEx(tail, head, coreThick, WHITE);
            DrawCircleV(head, coreThick * 0.5f, WHITE);
            DrawCircleV(tail, coreThick * 0.5f, WHITE);
        }
        else {
            DrawCircleV(pos_, radius_ * 1.65f, Fade(color_, 0.26f));
            DrawCircleV(pos_, radius_, color_);
            DrawCircleV(pos_, radius_ * 0.48f, WHITE);
        }
    }

    void SpawnBullet(std::vector<Bullet>& bullets, Vector2 origin, Vector2 dir,
        float speed, float radius, float length, int damage,
        bool fromPlayer, Color color) {
        bullets.emplace_back(origin, dir, speed, radius, length, damage, fromPlayer, color);
    }

    void UpdateBullets(std::vector<Bullet>& bullets, float dt) {
        if (dt <= 0.0f) return;
        for (auto& b : bullets) {
            b.Update(dt);
        }
        bullets.erase(
            std::remove_if(bullets.begin(), bullets.end(),
                [](const Bullet& b) { return !b.IsActive(); }),
            bullets.end()
        );
    }

    void DrawBullets(const std::vector<Bullet>& bullets) {
        for (const auto& b : bullets) {
            b.Draw();
        }
    }

} // namespace PhantomDash