#include "bullet.h"
#include "config.h"
#include <algorithm>
#include <cmath>

void SpawnBullet(std::vector<Bullet>& bullets, Vector2 pos, Vector2 dir,
    float speed, float radius, float length, int damage, bool fromPlayer, Color color) {
    float len = std::sqrt(dir.x * dir.x + dir.y * dir.y);
    if (len < 0.0001f) return;

    Bullet b;
    b.pos = pos;
    b.vel = { (dir.x / len) * speed, (dir.y / len) * speed };
    b.radius = radius;
    b.length = length;
    b.damage = damage;
    b.fromPlayer = fromPlayer;
    b.active = true;
    b.color = color;
    bullets.push_back(b);
}

void UpdateBullets(std::vector<Bullet>& bullets, float dt, float enemyTimeScale) {
    const float margin = 60.0f;
    for (auto& b : bullets) {
        if (!b.active) continue;

        float stepDt = b.fromPlayer ? dt : (dt * enemyTimeScale);
        b.pos.x += b.vel.x * stepDt;
        b.pos.y += b.vel.y * stepDt;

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

        float speedLen = std::sqrt(b.vel.x * b.vel.x + b.vel.y * b.vel.y);
        if (b.length > 0.1f && speedLen > 0.0001f) {
            Vector2 dir = { b.vel.x / speedLen, b.vel.y / speedLen };
            float halfLen = b.length * 0.5f;
            Vector2 tail = { b.pos.x - dir.x * halfLen, b.pos.y - dir.y * halfLen };
            Vector2 head = { b.pos.x + dir.x * halfLen, b.pos.y + dir.y * halfLen };

            DrawLineEx(tail, head, b.radius * 2.0f, b.color);
            DrawCircleV(tail, b.radius, b.color);
            DrawCircleV(head, b.radius, b.color);
            DrawLineEx(tail, head, b.radius * 0.85f, WHITE);
        }
        else {
            DrawCircleV(b.pos, b.radius, b.color);
            DrawCircleV(b.pos, b.radius * 0.45f, WHITE);
        }
    }
}