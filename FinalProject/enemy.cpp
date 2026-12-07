#include "enemy.h"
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

void SpawnBossGuard(std::vector<Enemy>& enemies) {
    int existingGuards = 0;
    for (const auto& existing : enemies) {
        if (existing.active && existing.type == EnemyType::SHIELDED_GUARD) {
            ++existingGuards;
        }
    }

    float startAngle = (existingGuards % 2 == 0) ? (PI * 0.5f - 0.55f) : (PI * 0.5f + 0.55f);
    float startRadius = BOSS_RADIUS + 14.0f;
    Vector2 startPos = {
        BOSS_POS_X + std::cos(startAngle) * startRadius,
        BOSS_POS_Y + std::sin(startAngle) * startRadius
    };

    Enemy e = MakeBaseEnemy(EnemyType::SHIELDED_GUARD, startPos);
    e.radius = GUARD_RADIUS;
    e.speed = 0.0f;
    e.hp = GUARD_MAX_HP;
    e.maxHp = GUARD_MAX_HP;
    e.shieldHp = GUARD_SHIELD_MAX_HP;
    e.maxShieldHp = GUARD_SHIELD_MAX_HP;
    e.shieldRegenTimer = 0.0f;
    e.guardOrbitAngle = startAngle;
    e.guardCurrentRadius = startRadius;
    e.facingDir = { std::cos(startAngle), std::sin(startAngle) };
    e.contactDamage = GUARD_CONTACT_DAMAGE;
    e.scoreValue = GUARD_SCORE;
    enemies.push_back(e);
}

void SpawnBoss(std::vector<Enemy>& enemies) {
    Enemy e = MakeBaseEnemy(EnemyType::BOSS, { BOSS_POS_X, BOSS_POS_Y });
    e.radius = BOSS_RADIUS;
    e.speed = 0.0f;
    e.hp = BOSS_MAX_HP;
    e.maxHp = BOSS_MAX_HP;
    e.contactDamage = BOSS_CONTACT_DAMAGE;
    e.scoreValue = BOSS_SCORE;
    e.bossPhase = 1;
    e.bossPattern = 0;
    e.shootTimer = 1.2f;
    e.patternTimer = BOSS_PATTERN_DURATION;
    e.patternAngle = 0.0f;
    e.visualAngle = 0.0f;
    enemies.push_back(e);
}

void SpawnEnemyAtEdge(std::vector<Enemy>& enemies, EnemyType type) {
    if (type == EnemyType::BOSS) {
        SpawnBoss(enemies);
        return;
    }
    if (type == EnemyType::SHIELDED_GUARD) {
        SpawnBossGuard(enemies);
        return;
    }

    int side = GetRandomValue(0, 2);
    Vector2 pos = { 0.0f, 0.0f };
    const float offset = 28.0f;

    if (side == 0) {
        pos = { -offset, static_cast<float>(GetRandomValue(220, SCREEN_HEIGHT - 80)) };
    }
    else if (side == 1) {
        pos = { SCREEN_WIDTH + offset, static_cast<float>(GetRandomValue(220, SCREEN_HEIGHT - 80)) };
    }
    else {
        pos = { static_cast<float>(GetRandomValue(80, SCREEN_WIDTH - 80)), SCREEN_HEIGHT + offset };
    }

    if (type == EnemyType::CHASER) {
        SpawnChaser(enemies, pos);
    }
    else if (type == EnemyType::SNIPER) {
        SpawnSniper(enemies, pos);
    }
}

void ApplyEnemyKnockback(Enemy& enemy, Vector2 fromPos, float speed, float duration) {
    if (enemy.type != EnemyType::CHASER && enemy.type != EnemyType::SNIPER) return;

    Vector2 away = NormalizeVec({ enemy.pos.x - fromPos.x, enemy.pos.y - fromPos.y });
    enemy.knockbackVel = { away.x * speed, away.y * speed };
    enemy.knockbackTimer = duration;

    // 狙擊怪被彈開時會中斷蓄力瞄準
    if (enemy.type == EnemyType::SNIPER && enemy.isCharging) {
        enemy.isCharging = false;
        enemy.aimLocked = false;
        enemy.shootTimer = 1.2f;
    }
}

bool TryBlockWithShield(Enemy& enemy, Vector2 bulletPos, int damage) {
    if (enemy.type != EnemyType::SHIELDED_GUARD || enemy.shieldHp <= 0) return false;

    Vector2 toBullet = NormalizeVec({ bulletPos.x - enemy.pos.x, bulletPos.y - enemy.pos.y });
    float dot = enemy.facingDir.x * toBullet.x + enemy.facingDir.y * toBullet.y;
    float threshold = std::cos(GUARD_SHIELD_HALF_ANGLE_DEG * DEG2RAD);
    if (dot < threshold) return false;

    enemy.shieldHp -= damage;
    enemy.shieldFlashTimer = 0.12f;
    if (enemy.shieldHp <= 0) {
        enemy.shieldHp = 0;
        enemy.shieldRegenTimer = GUARD_SHIELD_REGEN_TIME;
    }
    return true;
}

Enemy* FindActiveBoss(std::vector<Enemy>& enemies) {
    for (auto& e : enemies) {
        if (e.active && e.type == EnemyType::BOSS) return &e;
    }
    return nullptr;
}

const Enemy* FindActiveBoss(const std::vector<Enemy>& enemies) {
    for (const auto& e : enemies) {
        if (e.active && e.type == EnemyType::BOSS) return &e;
    }
    return nullptr;
}

static void StepKnockback(Enemy& e, float dt) {
    e.knockbackTimer -= dt;
    e.pos.x += e.knockbackVel.x * dt;
    e.pos.y += e.knockbackVel.y * dt;

    float damp = std::exp(-6.5f * dt);
    e.knockbackVel.x *= damp;
    e.knockbackVel.y *= damp;

    if (e.pos.x < e.radius) e.pos.x = e.radius;
    if (e.pos.x > SCREEN_WIDTH - e.radius) e.pos.x = SCREEN_WIDTH - e.radius;
    if (e.pos.y < e.radius) e.pos.y = e.radius;
    if (e.pos.y > SCREEN_HEIGHT - e.radius) e.pos.y = SCREEN_HEIGHT - e.radius;
}

static void UpdateSniper(Enemy& e, const Vector2& playerPos, std::vector<Bullet>& bullets, float dt) {
    if (e.knockbackTimer > 0.0f) {
        StepKnockback(e, dt);
        return;
    }

    Vector2 toPlayer = { playerPos.x - e.pos.x, playerPos.y - e.pos.y };
    float dist = std::sqrt(toPlayer.x * toPlayer.x + toPlayer.y * toPlayer.y);
    Vector2 dir = NormalizeVec(toPlayer);

    bool insideArena = (e.pos.x > 45.0f && e.pos.x < SCREEN_WIDTH - 45.0f &&
        e.pos.y > 210.0f && e.pos.y < SCREEN_HEIGHT - 45.0f);

    if (!insideArena) {
        Vector2 toCenter = NormalizeVec({ SCREEN_WIDTH * 0.5f - e.pos.x, SCREEN_HEIGHT * 0.6f - e.pos.y });
        e.pos.x += toCenter.x * e.speed * 1.4f * dt;
        e.pos.y += toCenter.y * e.speed * 1.4f * dt;
        e.facingDir = dir;
        return;
    }

    e.shootTimer -= dt;
    e.isCharging = (e.shootTimer <= SNIPER_CHARGE_TIME);
    e.aimLocked = (e.shootTimer <= SNIPER_LOCK_TIME);

    if (!e.isCharging) {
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
        e.facingDir = dir;
    }

    if (e.pos.x < 35.0f) e.pos.x = 35.0f;
    if (e.pos.x > SCREEN_WIDTH - 35.0f) e.pos.x = SCREEN_WIDTH - 35.0f;
    if (e.pos.y < 210.0f) e.pos.y = 210.0f;
    if (e.pos.y > SCREEN_HEIGHT - 35.0f) e.pos.y = SCREEN_HEIGHT - 35.0f;

    if (e.shootTimer <= 0.0f) {
        Vector2 muzzle = {
            e.pos.x + e.facingDir.x * (e.radius + 8.0f),
            e.pos.y + e.facingDir.y * (e.radius + 8.0f)
        };
        SpawnBullet(bullets, muzzle, e.facingDir,
            SNIPER_BULLET_SPEED, SNIPER_BULLET_RADIUS, SNIPER_BULLET_LENGTH,
            SNIPER_BULLET_DAMAGE, false, MAGENTA);
        e.shootTimer = SNIPER_FIRE_COOLDOWN;
        e.isCharging = false;
        e.aimLocked = false;
    }
}

static void UpdateBoss(Enemy& e, const Vector2& playerPos, std::vector<Bullet>& bullets, float dt) {
    bool phase2 = (e.hp <= e.maxHp / 2);
    if (phase2 && e.bossPhase == 1) {
        e.bossPhase = 2;
        e.shootTimer = 0.7f;
    }

    e.visualAngle += (phase2 ? 42.0f : 22.0f) * dt;

    e.patternTimer -= dt;
    if (e.patternTimer <= 0.0f) {
        e.bossPattern = (e.bossPattern + 1) % 3;
        e.patternTimer = BOSS_PATTERN_DURATION;
        e.shootTimer = 0.45f;
    }

    e.shootTimer -= dt;
    if (e.shootTimer > 0.0f) return;

    float spawnDist = e.radius - 6.0f;

    if (e.bossPattern == 0) {
        Vector2 toPlayer = NormalizeVec({ playerPos.x - e.pos.x, playerPos.y - e.pos.y });
        float baseAngle = std::atan2(toPlayer.y, toPlayer.x);
        int count = phase2 ? 7 : 5;
        float spreadStep = (phase2 ? 15.0f : 17.0f) * DEG2RAD;
        int half = count / 2;

        float bRadius = phase2 ? 13.5f : 12.0f;
        float bLength = phase2 ? 28.0f : 24.0f;
        float bSpeed = phase2 ? 195.0f : 170.0f;
        Color bColor = phase2 ? RED : ORANGE;

        for (int i = -half; i <= half; ++i) {
            float a = baseAngle + i * spreadStep;
            Vector2 dir = { std::cos(a), std::sin(a) };
            Vector2 origin = { e.pos.x + dir.x * spawnDist, e.pos.y + dir.y * spawnDist };
            SpawnBullet(bullets, origin, dir, bSpeed, bRadius, bLength, BOSS_BULLET_DAMAGE, false, bColor);
        }
        e.shootTimer = phase2 ? 1.05f : 1.25f;
    }
    else if (e.bossPattern == 1) {
        int count = phase2 ? 18 : 14;
        float step = (2.0f * PI) / static_cast<float>(count);
        for (int i = 0; i < count; ++i) {
            float a = e.patternAngle + i * step;
            Vector2 dir = { std::cos(a), std::sin(a) };
            Vector2 origin = { e.pos.x + dir.x * spawnDist, e.pos.y + dir.y * spawnDist };

            if (phase2 && (i % 2 == 0)) {
                SpawnBullet(bullets, origin, dir, 185.0f, 11.0f, 22.0f,
                    BOSS_BULLET_DAMAGE, false, GOLD);
            }
            else if (phase2) {
                SpawnBullet(bullets, origin, dir, 215.0f, 4.5f, 16.0f,
                    BOSS_BULLET_DAMAGE, false, MAGENTA);
            }
            else {
                SpawnBullet(bullets, origin, dir, 190.0f, 7.0f, 18.0f,
                    BOSS_BULLET_DAMAGE, false, Color{ 255, 75, 130, 255 });
            }
        }
        e.patternAngle += step * 0.5f;
        e.shootTimer = phase2 ? 1.15f : 1.35f;
    }
    else {
        int arms = phase2 ? 5 : 3;
        float armStep = (2.0f * PI) / static_cast<float>(arms);
        float bSpeed = phase2 ? 220.0f : 200.0f;
        Color bColor = phase2 ? Color{ 255, 60, 210, 255 } : VIOLET;

        for (int i = 0; i < arms; ++i) {
            float a = e.patternAngle + i * armStep;
            Vector2 dir = { std::cos(a), std::sin(a) };
            Vector2 origin = { e.pos.x + dir.x * spawnDist, e.pos.y + dir.y * spawnDist };
            SpawnBullet(bullets, origin, dir, bSpeed, 4.0f, 17.0f,
                BOSS_BULLET_DAMAGE, false, bColor);
        }
        e.patternAngle += phase2 ? 0.22f : 0.19f;
        e.shootTimer = phase2 ? 0.16f : 0.20f;
    }
}

void UpdateEnemies(std::vector<Enemy>& enemies, const Vector2& playerPos,
    std::vector<Bullet>& bullets, float dt) {
    if (dt <= 0.0f) return;

    int totalGuards = 0;
    for (const auto& e : enemies) {
        if (e.active && e.type == EnemyType::SHIELDED_GUARD) ++totalGuards;
    }
    int guardIndex = 0;
    float bossToPlayerAngle = std::atan2(playerPos.y - BOSS_POS_Y, playerPos.x - BOSS_POS_X);
    if (bossToPlayerAngle < 0.2f) bossToPlayerAngle = 0.2f;
    if (bossToPlayerAngle > PI - 0.2f) bossToPlayerAngle = PI - 0.2f;

    for (auto& e : enemies) {
        if (!e.active) continue;

        if (e.hitFlashTimer > 0.0f) e.hitFlashTimer -= dt;
        if (e.shieldFlashTimer > 0.0f) e.shieldFlashTimer -= dt;

        if (e.type == EnemyType::CHASER) {
            if (e.knockbackTimer > 0.0f) {
                StepKnockback(e, dt);
            }
            else {
                Vector2 dir = NormalizeVec({ playerPos.x - e.pos.x, playerPos.y - e.pos.y });
                e.facingDir = dir;
                e.pos.x += dir.x * e.speed * dt;
                e.pos.y += dir.y * e.speed * dt;
            }
        }
        else if (e.type == EnemyType::SNIPER) {
            UpdateSniper(e, playerPos, bullets, dt);
        }
        else if (e.type == EnemyType::SHIELDED_GUARD) {
            float slotOffset = 0.0f;
            if (totalGuards == 2) {
                slotOffset = (guardIndex == 0) ? -0.44f : 0.44f;
            }
            else if (totalGuards >= 3) {
                float step = 0.55f;
                slotOffset = (guardIndex - (totalGuards - 1) * 0.5f) * step;
            }
            ++guardIndex;

            float targetAngle = bossToPlayerAngle + slotOffset;
            if (targetAngle < 0.18f) targetAngle = 0.18f;
            if (targetAngle > PI - 0.18f) targetAngle = PI - 0.18f;

            float angleDiff = targetAngle - e.guardOrbitAngle;
            float maxStep = GUARD_ORBIT_SPEED * dt;
            if (angleDiff > maxStep) angleDiff = maxStep;
            if (angleDiff < -maxStep) angleDiff = -maxStep;
            e.guardOrbitAngle += angleDiff;

            if (e.guardCurrentRadius < GUARD_ORBIT_RADIUS) {
                e.guardCurrentRadius += 150.0f * dt;
                if (e.guardCurrentRadius > GUARD_ORBIT_RADIUS) {
                    e.guardCurrentRadius = GUARD_ORBIT_RADIUS;
                }
            }

            e.pos = {
                BOSS_POS_X + std::cos(e.guardOrbitAngle) * e.guardCurrentRadius,
                BOSS_POS_Y + std::sin(e.guardOrbitAngle) * e.guardCurrentRadius
            };

            Vector2 dirToPlayer = NormalizeVec({ playerPos.x - e.pos.x, playerPos.y - e.pos.y });
            e.facingDir = RotateTowards(e.facingDir, dirToPlayer, GUARD_TURN_SPEED * dt);

            if (e.shieldHp <= 0) {
                e.shieldRegenTimer -= dt;
                if (e.shieldRegenTimer <= 0.0f) {
                    e.shieldHp = e.maxShieldHp;
                    e.shieldRegenTimer = 0.0f;
                    e.shieldFlashTimer = 0.2f;
                }
            }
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
    float shieldRadius = e.radius + 9.0f;
    const int segments = 14;

    if (e.shieldHp > 0) {
        float ratio = static_cast<float>(e.shieldHp) / static_cast<float>(e.maxShieldHp);
        Color shieldColor = SKYBLUE;
        if (e.shieldFlashTimer > 0.0f) {
            shieldColor = WHITE;
        }
        else if (ratio <= 0.4f) {
            shieldColor = YELLOW;
        }
        float thickness = (e.shieldFlashTimer > 0.0f) ? 7.0f : 5.0f;

        Vector2 prev{};
        for (int i = 0; i <= segments; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(segments);
            float a = (centerAngle - halfRad) + t * (2.0f * halfRad);
            Vector2 pt = { e.pos.x + std::cos(a) * shieldRadius, e.pos.y + std::sin(a) * shieldRadius };
            if (i > 0) DrawLineEx(prev, pt, thickness, shieldColor);
            prev = pt;
        }
    }
    else {
        float regenProgress = 1.0f - (e.shieldRegenTimer / GUARD_SHIELD_REGEN_TIME);
        if (regenProgress < 0.0f) regenProgress = 0.0f;
        if (regenProgress > 1.0f) regenProgress = 1.0f;

        Vector2 prev{};
        for (int i = 0; i <= segments; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(segments);
            float a = (centerAngle - halfRad) + t * (2.0f * halfRad);
            Vector2 pt = { e.pos.x + std::cos(a) * shieldRadius, e.pos.y + std::sin(a) * shieldRadius };
            if (i > 0) {
                DrawLineEx(prev, pt, 2.0f, Fade(GRAY, 0.35f));
                if (t <= regenProgress) {
                    DrawLineEx(prev, pt, 3.0f, Fade(SKYBLUE, 0.6f));
                }
            }
            prev = pt;
        }
    }
}

void DrawEnemies(const std::vector<Enemy>& enemies) {
    bool bossAlive = (FindActiveBoss(enemies) != nullptr);

    for (const auto& e : enemies) {
        if (!e.active) continue;

        if (e.type == EnemyType::CHASER) {
            Color color = (e.hitFlashTimer > 0.0f) ? WHITE : RED;
            DrawCircleV(e.pos, e.radius, color);
            DrawCircleLines(static_cast<int>(e.pos.x), static_cast<int>(e.pos.y), e.radius, MAROON);
        }
        else if (e.type == EnemyType::SNIPER) {
            if (e.isCharging) {
                Vector2 laserEnd = {
                    e.pos.x + e.facingDir.x * 1400.0f,
                    e.pos.y + e.facingDir.y * 1400.0f
                };
                Color laserColor = e.aimLocked ? Fade(RED, 0.9f) : Fade(YELLOW, 0.45f);
                float laserWidth = e.aimLocked ? 3.2f : 1.8f;
                DrawLineEx(e.pos, laserEnd, laserWidth, laserColor);
            }

            Color color = (e.hitFlashTimer > 0.0f) ? WHITE : PURPLE;
            DrawPoly(e.pos, 4, e.radius + 3.0f, 0.0f, color);
            DrawPolyLinesEx(e.pos, 4, e.radius + 3.0f, 0.0f, 2.0f, VIOLET);
        }
        else if (e.type == EnemyType::SHIELDED_GUARD) {
            if (bossAlive) {
                DrawLineEx({ BOSS_POS_X, BOSS_POS_Y }, e.pos, 2.0f, Fade(SKYBLUE, 0.22f));
            }

            Color color = (e.hitFlashTimer > 0.0f) ? WHITE : ORANGE;
            DrawPoly(e.pos, 6, e.radius, 0.0f, color);
            DrawPolyLinesEx(e.pos, 6, e.radius, 0.0f, 2.0f, GOLD);
            DrawShieldArc(e);

            float barW = e.radius * 2.2f;
            int bx = static_cast<int>(e.pos.x - barW * 0.5f);
            int by = static_cast<int>(e.pos.y - e.radius - 19.0f);
            DrawRectangle(bx, by, static_cast<int>(barW), 4, DARKGRAY);
            if (e.shieldHp > 0) {
                float sRatio = static_cast<float>(e.shieldHp) / static_cast<float>(e.maxShieldHp);
                DrawRectangle(bx, by, static_cast<int>(barW * sRatio), 4, SKYBLUE);
            }
            else {
                float rRatio = 1.0f - (e.shieldRegenTimer / GUARD_SHIELD_REGEN_TIME);
                DrawRectangle(bx, by, static_cast<int>(barW * rRatio), 4, Fade(SKYBLUE, 0.45f));
            }
        }
        else if (e.type == EnemyType::BOSS) {
            bool phase2 = (e.bossPhase == 2);
            Color outerColor = (e.hitFlashTimer > 0.0f) ? WHITE : (phase2 ? Color{ 195, 25, 60, 255 } : Color{ 115, 30, 125, 255 });
            Color midColor = phase2 ? Color{ 120, 15, 35, 255 } : Color{ 70, 20, 95, 255 };
            Color rimColor = phase2 ? GOLD : MAGENTA;

            DrawPoly(e.pos, 8, e.radius, e.visualAngle, outerColor);
            DrawPolyLinesEx(e.pos, 8, e.radius, e.visualAngle, 4.0f, rimColor);

            DrawPoly(e.pos, 6, e.radius * 0.68f, -e.visualAngle * 1.4f, midColor);
            DrawPolyLinesEx(e.pos, 6, e.radius * 0.68f, -e.visualAngle * 1.4f, 2.5f, Fade(WHITE, 0.7f));

            DrawCircleV(e.pos, e.radius * 0.34f, phase2 ? RED : VIOLET);
            DrawCircleLines(static_cast<int>(e.pos.x), static_cast<int>(e.pos.y), e.radius * 0.34f, WHITE);
        }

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