#include "bullet.h"
#include "config.h"
#include <algorithm>
#include <cmath>

void SpawnBullet(std::vector<Bullet>& bullets, Vector2 pos, Vector2 dir,
    float speed, float radius, int damage, bool fromPlayer, Color color) {
    float len = std::sqrt(dir.x * dir.x + dir.y * dir.y);
    if (len < 0.0001f) return;

    Bullet b;
    b.pos = pos;
    b.vel = { (dir.x / len) * speed, (dir.y / len) * speed };
    b.radius = radius;
    b.damage = damage;
    b.fromPlayer = fromPlayer;
    b.active = true;
    b.color = color;
    bullets.push_back(b);
}

void UpdateBullets(std::vector<Bullet>& bullets, float dt) {
    const float margin = 50.0f;
    for (auto& b : bullets) {
        if (!b.active) continue;
        b.pos.x += b.vel.x * dt;
        b.pos.y += b.vel.y * dt;

        if (b.pos.x < -margin || b.pos.x > SCREEN_WIDTH + margin ||
            b.pos.y < -margin || b.pos.y > SCREEN_HEIGHT + margin) {
            b.active = false;
        }
    }

    bullets.erase(
        std::remove_if(bullets.begin(), bullets.end(),
            [](const Bullet& b) { return !b.active; }),
        bullets.end()
    );
}

void DrawBullets(const std::vector<Bullet>& bullets) {
    for (const auto& b : bullets) {
        if (!b.active) continue;
        DrawCircleV(b.pos, b.radius, b.color);
    }
}