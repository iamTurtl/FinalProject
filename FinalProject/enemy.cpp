#include "enemy.h"
#include <algorithm>
#include <cmath>

static Vector2 NormalizeVec(Vector2 v) {
    float len = std::sqrt(v.x * v.x + v.y * v.y);
    if (len < 0.0001f) return { 0.0f, 1.0f };
    return { v.x / len, v.y / len };
}

static Vector2 LocalToWorld(Vector2 origin, Vector2 forward, float fwd, float right) {
    Vector2 rightVec = { -forward.y, forward.x };
    return {
        origin.x + forward.x * fwd + rightVec.x * right,
        origin.y + forward.y * fwd + rightVec.y * right
    };
}

static void DrawTriSafe(Vector2 a, Vector2 b, Vector2 c, Color color) {
    float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cross > 0.0f) {
        DrawTriangle(a, c, b, color);
    }
    else {
        DrawTriangle(a, b, c, color);
    }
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

    e.visualAngle += (phase2 ? 44.0f : 22.0f) * dt;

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
    float shieldRadius = e.radius + 10.0f;
    const int segments = 16;

    if (e.shieldHp > 0) {
        float ratio = static_cast<float>(e.shieldHp) / static_cast<float>(e.maxShieldHp);
        Color glowColor = SKYBLUE;
        Color coreColor = Color{ 195, 245, 255, 255 };
        if (e.shieldFlashTimer > 0.0f) {
            glowColor = WHITE;
            coreColor = WHITE;
        }
        else if (ratio <= 0.4f) {
            glowColor = ORANGE;
            coreColor = YELLOW;
        }
        float glowThick = (e.shieldFlashTimer > 0.0f) ? 11.0f : 9.0f;
        float coreThick = (e.shieldFlashTimer > 0.0f) ? 4.5f : 3.2f;

        Vector2 prev{};
        Vector2 startPt{};
        Vector2 endPt{};
        for (int i = 0; i <= segments; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(segments);
            float a = (centerAngle - halfRad) + t * (2.0f * halfRad);
            Vector2 pt = { e.pos.x + std::cos(a) * shieldRadius, e.pos.y + std::sin(a) * shieldRadius };
            if (i == 0) startPt = pt;
            if (i == segments) endPt = pt;
            if (i > 0) {
                DrawLineEx(prev, pt, glowThick, Fade(glowColor, 0.35f));
                DrawLineEx(prev, pt, coreThick, coreColor);
            }
            prev = pt;
        }
        // 護盾兩端能量節點
        DrawCircleV(startPt, 3.2f, coreColor);
        DrawCircleV(endPt, 3.2f, coreColor);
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
                    DrawLineEx(prev, pt, 3.5f, Fade(SKYBLUE, 0.7f));
                }
            }
            prev = pt;
        }
    }
}

static void DrawChaserModel(const Enemy& e, float timeSec) {
    // 擊退時微幅旋轉翻滾，增加被彈開的視覺回饋
    Vector2 dir = e.facingDir;
    if (e.knockbackTimer > 0.0f) {
        float baseA = std::atan2(dir.y, dir.x);
        float spin = (CHASER_KNOCKBACK_DURATION - e.knockbackTimer) * 16.0f;
        dir = { std::cos(baseA + spin), std::sin(baseA + spin) };
    }

    bool hit = (e.hitFlashTimer > 0.0f);
    Color wingCol = hit ? WHITE : Color{ 155, 22, 42, 255 };
    Color bodyCol = hit ? WHITE : Color{ 235, 50, 65, 255 };
    Color edgeCol = hit ? SKYBLUE : Color{ 255, 130, 110, 255 };

    // 尾部噴焰
    float flame = 12.0f + 3.5f * std::sin(timeSec * 36.0f + e.pos.x * 0.1f);
    Vector2 fL = LocalToWorld(e.pos, dir, -7.0f, -4.5f);
    Vector2 fR = LocalToWorld(e.pos, dir, -7.0f, 4.5f);
    Vector2 fTip = LocalToWorld(e.pos, dir, -7.0f - flame, 0.0f);
    DrawTriSafe(fL, fR, fTip, Fade(ORANGE, 0.85f));

    // 箭矢主體與掠翼
    Vector2 nose = LocalToWorld(e.pos, dir, 21.0f, 0.0f);
    Vector2 wingL = LocalToWorld(e.pos, dir, -14.0f, -18.0f);
    Vector2 wingR = LocalToWorld(e.pos, dir, -14.0f, 18.0f);
    Vector2 midL = LocalToWorld(e.pos, dir, -5.0f, -6.5f);
    Vector2 midR = LocalToWorld(e.pos, dir, -5.0f, 6.5f);
    Vector2 notch = LocalToWorld(e.pos, dir, -9.0f, 0.0f);

    DrawTriSafe(nose, wingL, midL, wingCol);
    DrawTriSafe(nose, wingR, midR, wingCol);
    DrawTriSafe(nose, midL, notch, bodyCol);
    DrawTriSafe(nose, midR, notch, bodyCol);

    DrawLineEx(nose, wingL, 1.8f, edgeCol);
    DrawLineEx(nose, wingR, 1.8f, edgeCol);
    DrawLineEx(wingL, midL, 1.5f, edgeCol);
    DrawLineEx(wingR, midR, 1.5f, edgeCol);
    DrawLineEx(midL, notch, 1.5f, edgeCol);
    DrawLineEx(midR, notch, 1.5f, edgeCol);

    // 亮黃核心感測點
    Vector2 eye = LocalToWorld(e.pos, dir, 4.0f, 0.0f);
    DrawCircleV(eye, 3.5f, hit ? RED : YELLOW);
}

static void DrawSniperModel(const Enemy& e, float timeSec) {
    Vector2 dir = e.facingDir;
    Vector2 muzzle = LocalToWorld(e.pos, dir, 25.0f, 0.0f);

    // 蓄力雷射預警線與槍口聚能環
    if (e.isCharging) {
        Vector2 laserEnd = {
            muzzle.x + dir.x * 1400.0f,
            muzzle.y + dir.y * 1400.0f
        };
        float chargeRatio = 1.0f - (e.shootTimer / SNIPER_CHARGE_TIME);
        if (chargeRatio < 0.0f) chargeRatio = 0.0f;
        if (chargeRatio > 1.0f) chargeRatio = 1.0f;

        if (e.aimLocked) {
            float pulse = (static_cast<int>(timeSec * 30.0f) % 2 == 0) ? 1.0f : 0.65f;
            DrawLineEx(muzzle, laserEnd, 6.5f, Fade(RED, 0.28f * pulse));
            DrawLineEx(muzzle, laserEnd, 2.6f, Fade(Color{ 255, 90, 120, 255 }, 0.95f * pulse));
        }
        else {
            DrawLineEx(muzzle, laserEnd, 4.0f, Fade(YELLOW, 0.16f));
            DrawLineEx(muzzle, laserEnd, 1.6f, Fade(YELLOW, 0.55f));
        }

        float ringR = 17.0f * (1.0f - chargeRatio * 0.72f);
        DrawCircleLines(static_cast<int>(muzzle.x), static_cast<int>(muzzle.y),
            ringR, e.aimLocked ? RED : MAGENTA);
        DrawCircleV(muzzle, 3.0f + chargeRatio * 3.0f, e.aimLocked ? WHITE : MAGENTA);
    }

    bool hit = (e.hitFlashTimer > 0.0f);
    Color wingCol = hit ? WHITE : Color{ 85, 28, 130, 255 };
    Color bodyCol = hit ? WHITE : Color{ 150, 50, 215, 255 };
    Color edgeCol = hit ? SKYBLUE : Color{ 235, 135, 255, 255 };

    // 雙軌長狙擊砲管
    Vector2 railL0 = LocalToWorld(e.pos, dir, 4.0f, -3.5f);
    Vector2 railL1 = LocalToWorld(e.pos, dir, 25.0f, -2.5f);
    Vector2 railR0 = LocalToWorld(e.pos, dir, 4.0f, 3.5f);
    Vector2 railR1 = LocalToWorld(e.pos, dir, 25.0f, 2.5f);
    DrawLineEx(railL0, railL1, 2.8f, hit ? WHITE : LIGHTGRAY);
    DrawLineEx(railR0, railR1, 2.8f, hit ? WHITE : LIGHTGRAY);

    // 細長穩定翼
    Vector2 wRootL = LocalToWorld(e.pos, dir, 2.0f, -7.0f);
    Vector2 wTipL = LocalToWorld(e.pos, dir, -11.0f, -22.0f);
    Vector2 wBackL = LocalToWorld(e.pos, dir, -15.0f, -8.0f);
    Vector2 wRootR = LocalToWorld(e.pos, dir, 2.0f, 7.0f);
    Vector2 wTipR = LocalToWorld(e.pos, dir, -11.0f, 22.0f);
    Vector2 wBackR = LocalToWorld(e.pos, dir, -15.0f, 8.0f);
    DrawTriSafe(wRootL, wTipL, wBackL, wingCol);
    DrawTriSafe(wRootR, wTipR, wBackR, wingCol);
    DrawLineEx(wRootL, wTipL, 1.8f, edgeCol);
    DrawLineEx(wTipL, wBackL, 1.5f, edgeCol);
    DrawLineEx(wRootR, wTipR, 1.8f, edgeCol);
    DrawLineEx(wTipR, wBackR, 1.5f, edgeCol);

    // 菱形機身
    Vector2 front = LocalToWorld(e.pos, dir, 15.0f, 0.0f);
    Vector2 left = LocalToWorld(e.pos, dir, -1.0f, -9.5f);
    Vector2 right = LocalToWorld(e.pos, dir, -1.0f, 9.5f);
    Vector2 back = LocalToWorld(e.pos, dir, -17.0f, 0.0f);
    DrawTriSafe(front, left, back, bodyCol);
    DrawTriSafe(front, right, back, bodyCol);
    DrawLineEx(front, left, 2.0f, edgeCol);
    DrawLineEx(left, back, 2.0f, edgeCol);
    DrawLineEx(back, right, 2.0f, edgeCol);
    DrawLineEx(right, front, 2.0f, edgeCol);

    // 核心瞄準鏡
    DrawCircleV(e.pos, 4.5f, e.isCharging ? WHITE : MAGENTA);
    DrawCircleLines(static_cast<int>(e.pos.x), static_cast<int>(e.pos.y), 6.5f, edgeCol);
}

static void DrawGuardModel(const Enemy& e, bool bossAlive, float timeSec) {
    // 連結 Boss 的脈動能量線＋流動光點
    if (bossAlive) {
        Vector2 bossPos = { BOSS_POS_X, BOSS_POS_Y };
        DrawLineEx(bossPos, e.pos, 4.5f, Fade(SKYBLUE, 0.12f));
        DrawLineEx(bossPos, e.pos, 1.6f, Fade(SKYBLUE, 0.35f));

        for (int i = 0; i < 3; ++i) {
            float u = std::fmod(timeSec * 0.75f + i / 3.0f, 1.0f);
            Vector2 dot = {
                bossPos.x + (e.pos.x - bossPos.x) * u,
                bossPos.y + (e.pos.y - bossPos.y) * u
            };
            DrawCircleV(dot, 2.8f, Fade(Color{ 140, 235, 255, 255 }, 0.85f));
        }
    }

    bool hit = (e.hitFlashTimer > 0.0f);
    Vector2 dir = e.facingDir;
    float rotDeg = std::atan2(dir.y, dir.x) * RAD2DEG;

    Color podCol = hit ? WHITE : Color{ 85, 65, 50, 255 };
    Color bodyCol = hit ? WHITE : Color{ 225, 125, 35, 255 };
    Color rimCol = hit ? SKYBLUE : GOLD;

    // 兩側裝甲護翼
    Vector2 lF = LocalToWorld(e.pos, dir, 10.0f, -18.0f);
    Vector2 lB = LocalToWorld(e.pos, dir, -12.0f, -21.0f);
    Vector2 lI = LocalToWorld(e.pos, dir, -4.0f, -10.0f);
    Vector2 rF = LocalToWorld(e.pos, dir, 10.0f, 18.0f);
    Vector2 rB = LocalToWorld(e.pos, dir, -12.0f, 21.0f);
    Vector2 rI = LocalToWorld(e.pos, dir, -4.0f, 10.0f);
    DrawTriSafe(lF, lB, lI, podCol);
    DrawTriSafe(rF, rB, rI, podCol);
    DrawLineEx(lF, lB, 2.0f, rimCol);
    DrawLineEx(rF, rB, 2.0f, rimCol);

    // 六角裝甲核心
    DrawPoly(e.pos, 6, e.radius, rotDeg, bodyCol);
    DrawPolyLinesEx(e.pos, 6, e.radius, rotDeg, 2.4f, rimCol);
    DrawPoly(e.pos, 6, e.radius * 0.52f, rotDeg + 30.0f, hit ? WHITE : Color{ 45, 52, 70, 255 });
    DrawCircleV(e.pos, 6.0f, (e.shieldHp > 0) ? SKYBLUE : ORANGE);

    DrawShieldArc(e);

    // 護盾血條
    float barW = e.radius * 2.2f;
    int bx = static_cast<int>(e.pos.x - barW * 0.5f);
    int by = static_cast<int>(e.pos.y - e.radius - 20.0f);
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

static void DrawBossModel(const Enemy& e, float timeSec) {
    bool phase2 = (e.bossPhase == 2);
    bool hit = (e.hitFlashTimer > 0.0f);

    Color auraCol = phase2 ? Color{ 255, 45, 70, 255 } : Color{ 165, 55, 225, 255 };
    Color wingDark = hit ? Color{ 195, 195, 210, 255 } : (phase2 ? Color{ 58, 22, 34, 255 } : Color{ 34, 28, 58, 255 });
    Color wingMid = hit ? WHITE : (phase2 ? Color{ 105, 32, 52, 255 } : Color{ 62, 42, 98, 255 });
    Color rimCol = phase2 ? GOLD : MAGENTA;
    Color accent = phase2 ? RED : SKYBLUE;

    // 1. 軌道要塞外圍能量光暈
    float pulse = 5.0f * std::sin(timeSec * (phase2 ? 7.0f : 3.2f));
    DrawCircleGradient(e.pos, e.radius + 46.0f + pulse,
        Fade(auraCol, phase2 ? 0.34f : 0.24f),
        Fade(auraCol, 0.0f));

    // 2. 左右對稱重甲要塞翼（純視覺框架，襯托中央主核心）
    for (int side = -1; side <= 1; side += 2) {
        float s = static_cast<float>(side);
        Vector2 w1 = { e.pos.x + s * 58.0f,  e.pos.y - 38.0f };
        Vector2 w2 = { e.pos.x + s * 158.0f, e.pos.y - 26.0f };
        Vector2 w3 = { e.pos.x + s * 176.0f, e.pos.y + 8.0f };
        Vector2 w4 = { e.pos.x + s * 124.0f, e.pos.y + 26.0f };
        Vector2 w5 = { e.pos.x + s * 64.0f,  e.pos.y + 34.0f };

        DrawTriSafe(w1, w2, w5, wingDark);
        DrawTriSafe(w2, w3, w4, wingDark);
        DrawTriSafe(w2, w4, w5, wingMid);

        DrawLineEx(w1, w2, 2.5f, rimCol);
        DrawLineEx(w2, w3, 2.5f, rimCol);
        DrawLineEx(w3, w4, 2.0f, Fade(rimCol, 0.8f));
        DrawLineEx(w4, w5, 2.0f, Fade(rimCol, 0.8f));

        // 裝甲能量燈條與翼尖信標燈
        Vector2 stripA = { e.pos.x + s * 86.0f,  e.pos.y - 10.0f };
        Vector2 stripB = { e.pos.x + s * 142.0f, e.pos.y - 4.0f };
        DrawLineEx(stripA, stripB, 4.0f, Fade(accent, 0.85f));

        float blink = 0.55f + 0.45f * std::sin(timeSec * 6.0f + s);
        DrawCircleV({ e.pos.x + s * 162.0f, e.pos.y + 4.0f }, 5.0f, Fade(accent, blink));
        DrawCircleV({ e.pos.x + s * 162.0f, e.pos.y + 4.0f }, 2.2f, WHITE);
    }

    // 3. 中央八角要塞裝甲（可受擊本體）
    Color outerColor = hit ? WHITE : (phase2 ? Color{ 165, 22, 52, 255 } : Color{ 88, 28, 118, 255 });
    Color midColor = hit ? WHITE : (phase2 ? Color{ 98, 14, 34, 255 } : Color{ 48, 20, 78, 255 });

    DrawPoly(e.pos, 8, e.radius, e.visualAngle, outerColor);
    DrawPolyLinesEx(e.pos, 8, e.radius, e.visualAngle, 4.0f, rimCol);

    // 外環 8 條裝甲輻條與砲口節點
    for (int i = 0; i < 8; ++i) {
        float a = (e.visualAngle + i * 45.0f) * DEG2RAD;
        Vector2 pIn = { e.pos.x + std::cos(a) * (e.radius * 0.52f), e.pos.y + std::sin(a) * (e.radius * 0.52f) };
        Vector2 pOut = { e.pos.x + std::cos(a) * (e.radius * 0.92f), e.pos.y + std::sin(a) * (e.radius * 0.92f) };
        DrawLineEx(pIn, pOut, 2.5f, Fade(rimCol, 0.65f));
        DrawCircleV(pOut, 3.5f, phase2 ? YELLOW : WHITE);
    }

    // 4. 中層反向旋轉六角裝甲環
    DrawPoly(e.pos, 6, e.radius * 0.66f, -e.visualAngle * 1.45f, midColor);
    DrawPolyLinesEx(e.pos, 6, e.radius * 0.66f, -e.visualAngle * 1.45f, 2.6f, Fade(WHITE, 0.8f));

    // 5. 內層脈動反應爐核心
    float coreR = e.radius * 0.34f + 2.5f * std::sin(timeSec * (phase2 ? 12.0f : 5.0f));
    DrawCircleV(e.pos, coreR * 1.25f, Fade(phase2 ? RED : MAGENTA, 0.35f));
    DrawCircleV(e.pos, coreR, phase2 ? Color{ 255, 55, 70, 255 } : Color{ 190, 75, 255, 255 });
    DrawCircleV(e.pos, coreR * 0.52f, phase2 ? YELLOW : WHITE);
    DrawCircleLines(static_cast<int>(e.pos.x), static_cast<int>(e.pos.y), coreR, WHITE);

    // 6. 第二階段高壓電弧
    if (phase2) {
        for (int i = 0; i < 4; ++i) {
            float baseA = timeSec * 3.8f + i * (PI * 0.5f);
            float jitter = 0.25f * std::sin(timeSec * 27.0f + i * 2.1f);
            Vector2 p0 = { e.pos.x + std::cos(baseA) * (coreR + 2.0f),
                           e.pos.y + std::sin(baseA) * (coreR + 2.0f) };
            Vector2 p1 = { e.pos.x + std::cos(baseA + jitter) * (e.radius * 0.62f),
                           e.pos.y + std::sin(baseA + jitter) * (e.radius * 0.62f) };
            Vector2 p2 = { e.pos.x + std::cos(baseA - jitter * 0.6f) * (e.radius * 0.96f),
                           e.pos.y + std::sin(baseA - jitter * 0.6f) * (e.radius * 0.96f) };
            DrawLineEx(p0, p1, 2.4f, GOLD);
            DrawLineEx(p1, p2, 2.0f, WHITE);
        }
    }
}

void DrawEnemies(const std::vector<Enemy>& enemies) {
    bool bossAlive = (FindActiveBoss(enemies) != nullptr);
    float timeSec = static_cast<float>(GetTime());

    for (const auto& e : enemies) {
        if (!e.active) continue;

        if (e.type == EnemyType::CHASER) {
            DrawChaserModel(e, timeSec);
        }
        else if (e.type == EnemyType::SNIPER) {
            DrawSniperModel(e, timeSec);
        }
        else if (e.type == EnemyType::SHIELDED_GUARD) {
            DrawGuardModel(e, bossAlive, timeSec);
        }
        else if (e.type == EnemyType::BOSS) {
            DrawBossModel(e, timeSec);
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