#include "enemy.h"
#include "config.h"
#include <algorithm>
#include <cmath>

void SpawnChaser(std::vector<Enemy>& enemies, Vector2 pos) {
    Enemy e;
    e.type = EnemyType::CHASER;
    e.pos = pos;
    e.radius = CHASER_RADIUS;
    e.speed = CHASER_SPEED;
    e.hp = CHASER_MAX_HP;
    e.maxHp = CHASER_MAX_HP;
    e.contactDamage = CHASER_CONTACT_DAMAGE;
    e.scoreValue = CHASER_SCORE;
    e.shootTimer = 0.0f;
    e.hitFlashTimer = 0.0f;
    e.active = true;
    enemies.push_back(e);
}

void SpawnChaserAtEdge(std::vector<Enemy>& enemies) {
    int side = GetRandomValue(0, 3);
    Vector2 pos = { 0.0f, 0.0f };
    const float offset = 25.0f;

    if (side == 0) {        // 上
        pos = { static_cast<float>(GetRandomValue(40, SCREEN_WIDTH - 40)), -offset };
    }
    else if (side == 1) { // 下
        pos = { static_cast<float>(GetRandomValue(40, SCREEN_WIDTH - 40)), SCREEN_HEIGHT + offset };
    }
    else if (side == 2) { // 左
        pos = { -offset, static_cast<float>(GetRandomValue(40, SCREEN_HEIGHT - 40)) };
    }
    else {                // 右
        pos = { SCREEN_WIDTH + offset, static_cast<float>(GetRandomValue(40, SCREEN_HEIGHT - 40)) };
    }

    SpawnChaser(enemies, pos);
}

void UpdateEnemies(std::vector<Enemy>& enemies, const Vector2& playerPos,
    std::vector<Bullet>& bullets, float dt) {
    (void)bullets; // Phase 2 的 Sniper / Boss 會用到

    for (auto& e : enemies) {
        if (!e.active) continue;

        if (e.hitFlashTimer > 0.0f) e.hitFlashTimer -= dt;

        if (e.type == EnemyType::CHASER) {
            Vector2 toPlayer = { playerPos.x - e.pos.x, playerPos.y - e.pos.y };
            float dist = std::sqrt(toPlayer.x * toPlayer.x + toPlayer.y * toPlayer.y);
            if (dist > 0.0001f) {
                e.pos.x += (toPlayer.x / dist) * e.speed * dt;
                e.pos.y += (toPlayer.y / dist) * e.speed * dt;
            }
        }
    }

    enemies.erase(
        std::remove_if(enemies.begin(), enemies.end(),
            [](const Enemy& e) { return !e.active; }),
        enemies.end()
    );
}

void DrawEnemies(const std::vector<Enemy>& enemies) {
    for (const auto& e : enemies) {
        if (!e.active) continue;

        Color color = (e.hitFlashTimer > 0.0f) ? WHITE : RED;
        DrawCircleV(e.pos, e.radius, color);
        DrawCircleLines(static_cast<int>(e.pos.x), static_cast<int>(e.pos.y), e.radius, MAROON);

        // 受傷後在頭頂顯示血條
        if (e.hp < e.maxHp) {
            float barW = e.radius * 2.2f;
            float barH = 5.0f;
            float ratio = static_cast<float>(e.hp) / static_cast<float>(e.maxHp);
            int bx = static_cast<int>(e.pos.x - barW * 0.5f);
            int by = static_cast<int>(e.pos.y - e.radius - 10.0f);
            DrawRectangle(bx, by, static_cast<int>(barW), static_cast<int>(barH), DARKGRAY);
            DrawRectangle(bx, by, static_cast<int>(barW * ratio), static_cast<int>(barH), RED);
        }
    }
}