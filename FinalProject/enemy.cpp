#include "enemy.h"
#include "config.h"
#include <algorithm>
#include <cmath>

static Vector2 NormalizeVec(Vector2 v) {
    float len = std::sqrt(v.x * v.x + v.y * v.y);
    if (len < 0.0001f) return { 0.0f, 1.0f };
    return { v.x / len, v.y / len };
}

static Vector2 RotateTowards(Vector2 current, Vector2 target, float maxDeltaAngle) {
    float curAngle = std::atan2(current.y, current.x);
    float tgtAngle = std::atan2(target.y, target.x);
    float diff = tgtAngle - curAngle;

    while (diff > PI) diff -= 2.0f * PI;
    while (diff < -PI) diff += 2.0f * PI;

    if (diff > maxDeltaAngle) diff = maxDeltaAngle;
    if (diff < -maxDeltaAngle) diff = -maxDeltaAngle;

    float nextAngle = curAngle + diff;
    return { std::cos(nextAngle), std::sin(nextAngle) };
}

static Enemy MakeBaseEnemy(EnemyType type, Vector2 pos) {
    Enemy e{};
    e.type = type;
    e.pos = pos;
    e.facingDir = { 0.0f, 1.0f };
    e.active = true;
    return e;
}

void SpawnChaser(std::vector<Enemy>& enemies, Vector2 pos) {
    Enemy e = MakeBaseEnemy(EnemyType::CHASER, pos);
    e.radius = CHASER_RADIUS;
    e.speed = CHASER_SPEED;
    e.hp = CHASER_MAX_HP;
    e.maxHp = CHASER_MAX_HP;
    e.contactDamage = CHASER_CONTACT_DAMAGE;
    e.scoreValue = CHASER_SCORE;
    enemies.push_back(e);
}

void SpawnSniper(std::vector<Enemy>& enemies, Vector2 pos) {
    Enemy e = MakeBaseEnemy(EnemyType::SNIPER, pos);
    e.radius = SNIPER_RADIUS;
    e.speed = SNIPER_SPEED;
    e.hp = SNIPER_MAX_HP;
    e.maxHp = SNIPER_MAX_HP;
    e.contactDamage = SNIPER_CONTACT_DAMAGE;
    e.scoreValue = SNIPER_SCORE;
    e.shootTimer = 1.6f;
    enemies.push_back(e);
}

void SpawnShieldedGuard(std::vector<Enemy>& enemies, Vector2 pos) {
    Enemy e = MakeBaseEnemy(EnemyType::SHIELDED_GUARD, pos);
    e.radius = GUARD_RADIUS;
    e.speed = GUARD_SPEED;
    e.hp = GUARD_MAX_HP;
    e.maxHp = GUARD_MAX_HP;
    e.contactDamage = GUARD_CONTACT_DAMAGE;
    e.scoreValue = GUARD_SCORE;
    enemies.push_back(e);
}

void SpawnBoss(std::vector<Enemy>& enemies) {
    Enemy e = MakeBaseEnemy(EnemyType::BOSS, { SCREEN_WIDTH * 0.5f, -BOSS_RADIUS - 20.0f });
    e.radius = BOSS_RADIUS;
    e.speed = BOSS_SPEED;
    e.hp = BOSS_MAX_HP;
    e.maxHp = BOSS_MAX_HP;
    e.contactDamage = BOSS_CONTACT_DAMAGE;
    e.scoreValue = BOSS_SCORE;
    e.shootTimer = 0.8f;
    e.bossPattern = 0;
    e.patternTimer = BOSS_PATTERN_DURATION;
    e.patternAngle = 0.0f;
    e.moveDirX = 1.0f;
    enemies.push_back(e);
}

void SpawnEnemyAtEdge(std::vector<Enemy>& enemies, EnemyType type) {
    if (type == EnemyType::BOSS) {
        SpawnBoss(enemies);
        return;
    }

    int side = GetRandomValue(0, 3);
    Vector2 pos = { 0.0f, 0.0f };
    const float offset = 28.0f;

    if (side == 0) {
        pos = { static_cast<float>(GetRandomValue(60, SCREEN_WIDTH - 60)), -offset };
    }
    else if (side == 1) {
        pos = { static_cast<float>(GetRandomValue(60, SCREEN_WIDTH - 60)), SCREEN_HEIGHT + offset };
    }
    else if (side == 2) {
        pos = { -offset, static_cast<float>(GetRandomValue(60, SCREEN_HEIGHT - 60)) };
    }
    else {
        pos = { SCREEN_WIDTH + offset, static_cast<float>(GetRandomValue(60, SCREEN_HEIGHT - 60)) };
    }

    if (type == EnemyType::CHASER) {
        SpawnChaser(enemies, pos);
    }
    else if (type == EnemyType::SNIPER) {
        SpawnSniper(enemies, pos);
    }
    else if (type == EnemyType::SHIELDED_GUARD) {
        SpawnShieldedGuard(enemies, pos);
    }
}

bool IsBlockedByShield(const Enemy& enemy, Vector2 bulletPos) {
    if (enemy.type != EnemyType::SHIELDED_GUARD) return false;

    Vector2 toBullet = NormalizeVec({ bulletPos.x - enemy.pos.x, bulletPos.y - enemy.pos.y });
    float dot = enemy.facingDir.x * toBullet.x + enemy.facingDir.y * toBullet.y;
    float threshold = std::cos(GUARD_SHIELD_HALF_ANGLE_DEG * DEG2RAD);
    return dot >= threshold;
}

const Enemy* FindActiveBoss(const std::vector<Enemy>& enemies) {
    for (const auto& e : enemies) {
        if (e.active && e.type == EnemyType::BOSS) {
            return &e;
        }
    }
    return nullptr;
}

static void UpdateSniper(Enemy& e, const Vector2& playerPos, std::vector<Bullet>& bullets, float dt) {
    Vector2 toPlayer = { playerPos.x - e.pos.x, playerPos.y - e.pos.y };
    float dist = std::sqrt(toPlayer.x * toPlayer.x + toPlayer.y * toPlayer.y);
    Vector2 dir = NormalizeVec(toPlayer);

    // 還沒進場先往內移動；進場後維持中遠距離，蓄力時停下瞄準
    bool insideArena = (e.pos.x > 45.0f && e.pos.x < SCREEN_WIDTH - 45.0f &&
        e.pos.y > 45.0f && e.pos.y < SCREEN_HEIGHT - 45.0f);

    if (!insideArena) {
        Vector2 toCenter = NormalizeVec({ SCREEN_WIDTH * 0.5f - e.pos.x, SCREEN_HEIGHT * 0.5f - e.pos.y });
        e.pos.x += toCenter.x * e.speed * 1.4f * dt;
        e.pos.y += toCenter.y * e.speed * 1.4f * dt;
        e.facingDir = dir;
        return;
    }

    e.shootTimer -= dt;
    e.isCharging = (e.shootTimer <= SNIPER_CHARGE_TIME);
    e.aimLocked = (e.shootTimer <= SNIPER_LOCK_TIME);

    if (!e.isCharging) {
        // 調整與玩家的距離
        if (dist > SNIPER_PREFERRED_DIST + 40.0f) {
            e.pos.x += dir.x * e.speed * dt;
            e.pos.y += dir.y * e.speed * dt;
        }
        else if (dist < SNIPER_PREFERRED_DIST - 80.0f) {
            e.pos.x -= dir.x * e.speed * 0.85f * dt;
            e.pos.y -= dir.y * e.speed * 0.85f * dt;
        }
        e.facingDir = dir;
    }
    else if (!e.aimLocked) {
        // 蓄力前段持續追蹤，最後 0.22 秒鎖定方向
        e.facingDir = dir;
    }

    // 限制在視窗範圍內
    if (e.pos.x < 35.0f) e.pos.x = 35.0f;
    if (e.pos.x > SCREEN_WIDTH - 35.0f) e.pos.x = SCREEN_WIDTH - 35.0f;
    if (e.pos.y < 35.0f) e.pos.y = 35.0f;
    if (e.pos.y > SCREEN_HEIGHT - 35.0f) e.pos.y = SCREEN_HEIGHT - 35.0f;

    if (e.shootTimer <= 0.0f) {
        Vector2 muzzle = {
            e.pos.x + e.facingDir.x * (e.radius + 6.0f),
            e.pos.y + e.facingDir.y * (e.radius + 6.0f)
        };
        SpawnBullet(bullets, muzzle, e.facingDir,
            SNIPER_BULLET_SPEED, SNIPER_BULLET_RADIUS,
            SNIPER_BULLET_DAMAGE, false, MAGENTA);
        e.shootTimer = SNIPER_FIRE_COOLDOWN;
        e.isCharging = false;
        e.aimLocked = false;
    }
}

static void UpdateBoss(Enemy& e, const Vector2& playerPos, std::vector<Bullet>& bullets, float dt) {
    bool enraged = (e.hp <= e.maxHp / 2);

    // 1. 進場滑落至頂部定位
    if (e.pos.y < BOSS_TARGET_Y) {
        e.pos.y += 180.0f * dt;
        if (e.pos.y > BOSS_TARGET_Y) e.pos.y = BOSS_TARGET_Y;
        return;
    }

    // 2. 頂部左右巡弋
    float moveSpeed = enraged ? e.speed * 1.3f : e.speed;
    e.pos.x += e.moveDirX * moveSpeed * dt;
    if (e.pos.x < 170.0f) {
        e.pos.x = 170.0f;
        e.moveDirX = 1.0f;
    }
    else if (e.pos.x > SCREEN_WIDTH - 170.0f) {
        e.pos.x = SCREEN_WIDTH - 170.0f;
        e.moveDirX = -1.0f;
    }

    // 3. 切換彈幕模式（0: 瞄準扇形散彈, 1: 360° 環形彈幕, 2: 旋轉螺旋彈幕）
    e.patternTimer -= dt;
    if (e.patternTimer <= 0.0f) {
        e.bossPattern = (e.bossPattern + 1) % 3;
        e.patternTimer = BOSS_PATTERN_DURATION;
        e.shootTimer = 0.35f;
    }

    e.shootTimer -= dt;
    if (e.shootTimer > 0.0f) return;

    if (e.bossPattern == 0) {
        // 模式 0：瞄準玩家的扇形散彈
        Vector2 toPlayer = NormalizeVec({ playerPos.x - e.pos.x, playerPos.y - e.pos.y });
        float baseAngle = std::atan2(toPlayer.y, toPlayer.x);
        int count = enraged ? 7 : 5;
        float spreadStep = 13.0f * DEG2RAD;
        int half = count / 2;

        for (int i = -half; i <= half; ++i) {
            float a = baseAngle + i * spreadStep;
            Vector2 dir = { std::cos(a), std::sin(a) };
            SpawnBullet(bullets, e.pos, dir,
                BOSS_BULLET_SPEED * 1.15f, BOSS_BULLET_RADIUS,
                BOSS_BULLET_DAMAGE, false, ORANGE);
        }
        e.shootTimer = enraged ? 0.58f : 0.78f;
    }
    else if (e.bossPattern == 1) {
        // 模式 1：360° 交錯環形彈幕
        int count = enraged ? 22 : 16;
        float step = (2.0f * PI) / static_cast<float>(count);
        for (int i = 0; i < count; ++i) {
            float a = e.patternAngle + i * step;
            Vector2 dir = { std::cos(a), std::sin(a) };
            SpawnBullet(bullets, e.pos, dir,
                BOSS_BULLET_SPEED * 0.9f, BOSS_BULLET_RADIUS,
                BOSS_BULLET_DAMAGE, false, Color{ 255, 70, 120, 255 });
        }
        e.patternAngle += step * 0.5f;
        e.shootTimer = enraged ? 0.72f : 0.95f;
    }
    else {
        // 模式 2：多臂旋轉螺旋彈幕
        int arms = enraged ? 4 : 3;
        float armStep = (2.0f * PI) / static_cast<float>(arms);
        for (int i = 0; i < arms; ++i) {
            float a = e.patternAngle + i * armStep;
            Vector2 dir = { std::cos(a), std::sin(a) };
            SpawnBullet(bullets, e.pos, dir,
                BOSS_BULLET_SPEED, BOSS_BULLET_RADIUS,
                BOSS_BULLET_DAMAGE, false, VIOLET);
        }
        e.patternAngle += enraged ? 0.24f : 0.20f;
        e.shootTimer = enraged ? 0.10f : 0.13f;
    }
}

void UpdateEnemies(std::vector<Enemy>& enemies, const Vector2& playerPos,
    std::vector<Bullet>& bullets, float dt) {
    for (auto& e : enemies) {
        if (!e.active) continue;

        if (e.hitFlashTimer > 0.0f) e.hitFlashTimer -= dt;
        if (e.shieldFlashTimer > 0.0f) e.shieldFlashTimer -= dt;

        if (e.type == EnemyType::CHASER) {
            Vector2 dir = NormalizeVec({ playerPos.x - e.pos.x, playerPos.y - e.pos.y });
            e.facingDir = dir;
            e.pos.x += dir.x * e.speed * dt;
            e.pos.y += dir.y * e.speed * dt;
        }
        else if (e.type == EnemyType::SNIPER) {
            UpdateSniper(e, playerPos, bullets, dt);
        }
        else if (e.type == EnemyType::SHIELDED_GUARD) {
            Vector2 dir = NormalizeVec({ playerPos.x - e.pos.x, playerPos.y - e.pos.y });
            e.facingDir = RotateTowards(e.facingDir, dir, GUARD_TURN_SPEED * dt);
            e.pos.x += dir.x * e.speed * dt;
            e.pos.y += dir.y * e.speed * dt;
        }
        else if (e.type == EnemyType::BOSS) {
            UpdateBoss(e, playerPos, bullets, dt);
        }
    }

    enemies.erase(
        std::remove_if(enemies.begin(), enemies.end(),
            [](const Enemy& e) { return !e.active; }),
        enemies.end()
    );
}

static void DrawShieldArc(const Enemy& e) {
    float centerAngle = std::atan2(e.facingDir.y, e.facingDir.x);
    float halfRad = GUARD_SHIELD_HALF_ANGLE_DEG * DEG2RAD;
    float shieldRadius = e.radius + 8.0f;
    const int segments = 12;

    Color shieldColor = (e.shieldFlashTimer > 0.0f) ? WHITE : SKYBLUE;
    float thickness = (e.shieldFlashTimer > 0.0f) ? 6.5f : 4.5f;

    Vector2 prev{};
    for (int i = 0; i <= segments; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(segments);
        float a = (centerAngle - halfRad) + t * (2.0f * halfRad);
        Vector2 pt = { e.pos.x + std::cos(a) * shieldRadius, e.pos.y + std::sin(a) * shieldRadius };
        if (i > 0) {
            DrawLineEx(prev, pt, thickness, shieldColor);
        }
        prev = pt;
    }
}

void DrawEnemies(const std::vector<Enemy>& enemies) {
    for (const auto& e : enemies) {
        if (!e.active) continue;

        if (e.type == EnemyType::CHASER) {
            Color color = (e.hitFlashTimer > 0.0f) ? WHITE : RED;
            DrawCircleV(e.pos, e.radius, color);
            DrawCircleLines(static_cast<int>(e.pos.x), static_cast<int>(e.pos.y), e.radius, MAROON);
        }
        else if (e.type == EnemyType::SNIPER) {
            // 蓄力時畫瞄準雷射預警線
            if (e.isCharging) {
                Vector2 laserEnd = {
                    e.pos.x + e.facingDir.x * 1400.0f,
                    e.pos.y + e.facingDir.y * 1400.0f
                };
                Color laserColor = e.aimLocked ? Fade(RED, 0.85f) : Fade(YELLOW, 0.45f);
                float laserWidth = e.aimLocked ? 3.0f : 1.8f;
                DrawLineEx(e.pos, laserEnd, laserWidth, laserColor);
            }

            Color color = (e.hitFlashTimer > 0.0f) ? WHITE : PURPLE;
            DrawPoly(e.pos, 4, e.radius + 3.0f, 0.0f, color);
            DrawPolyLinesEx(e.pos, 4, e.radius + 3.0f, 0.0f, 2.0f, VIOLET);
        }
        else if (e.type == EnemyType::SHIELDED_GUARD) {
            Color color = (e.hitFlashTimer > 0.0f) ? WHITE : ORANGE;
            DrawPoly(e.pos, 6, e.radius, 0.0f, color);
            DrawPolyLinesEx(e.pos, 6, e.radius, 0.0f, 2.0f, GOLD);
            DrawShieldArc(e);
        }
        else if (e.type == EnemyType::BOSS) {
            bool enraged = (e.hp <= e.maxHp / 2);
            Color bodyColor = (e.hitFlashTimer > 0.0f) ? WHITE : (enraged ? Color{ 210, 25, 65, 255 } : Color{ 140, 35, 130, 255 });
            Color rimColor = enraged ? GOLD : MAGENTA;

            DrawPoly(e.pos, 8, e.radius, e.patternAngle * RAD2DEG * 0.5f, bodyColor);
            DrawPolyLinesEx(e.pos, 8, e.radius, e.patternAngle * RAD2DEG * 0.5f, 3.5f, rimColor);
            DrawCircleV(e.pos, e.radius * 0.42f, enraged ? RED : VIOLET);
            DrawCircleLines(static_cast<int>(e.pos.x), static_cast<int>(e.pos.y), e.radius * 0.42f, WHITE);
        }

        // 一般小怪受傷後在頭頂顯示血條（Boss 改在畫面上方顯示大血條）
        if (e.type != EnemyType::BOSS && e.hp < e.maxHp) {
            float barW = e.radius * 2.2f;
            float barH = 5.0f;
            float ratio = static_cast<float>(e.hp) / static_cast<float>(e.maxHp);
            int bx = static_cast<int>(e.pos.x - barW * 0.5f);
            int by = static_cast<int>(e.pos.y - e.radius - 12.0f);
            DrawRectangle(bx, by, static_cast<int>(barW), static_cast<int>(barH), DARKGRAY);
            DrawRectangle(bx, by, static_cast<int>(barW * ratio), static_cast<int>(barH), RED);
        }
    }
}