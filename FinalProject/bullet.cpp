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
        if (length_ > radius_ * 2.2f && speed > 0.001f) {
            Vector2 dir = { vel_.x / speed, vel_.y / speed };
            Vector2 tail = { pos_.x - dir.x * length_, pos_.y - dir.y * length_ };
            Vector2 head = { pos_.x + dir.x * (radius_ * 0.45f), pos_.y + dir.y * (radius_ * 0.45f) };

            DrawLineEx(tail, head, radius_ * 2.6f, Fade(color_, 0.28f));
            DrawLineEx(tail, head, radius_ * 1.45f, color_);
            DrawLineEx({ pos_.x - dir.x * (length_ * 0.55f), pos_.y - dir.y * (length_ * 0.55f) },
                head, radius_ * 0.65f, WHITE);
            DrawCircleV(pos_, radius_ * 0.72f, WHITE);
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