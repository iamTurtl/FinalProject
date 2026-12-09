#include "enemy.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

static constexpr float BOSS_PHASE2_TRANSITION_DURATION = 1.8f;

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
    e.animTime = 0.0f;
    e.phase2TransitionTimer = 0.0f;
    e.phase2ShockwavePending = false;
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

    float startAngle = (existingGuards % 2 == 0) ? (PI * 0.5f - 0.35f) : (PI * 0.5f + 0.35f);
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
    e.phase2TransitionTimer = 0.0f;
    e.phase2ShockwavePending = false;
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
        pos = { -offset, static_cast<float>(GetRandomValue(260, SCREEN_HEIGHT - 80)) };
    }
    else if (side == 1) {
        pos = { SCREEN_WIDTH + offset, static_cast<float>(GetRandomValue(260, SCREEN_HEIGHT - 80)) };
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

bool IsEnemyInvulnerable(const Enemy& enemy) {
    return (enemy.type == EnemyType::BOSS && (enemy.phase2TransitionTimer > 0.0f || enemy.hp <= 0));
}

bool HasMergedGuardShield(const std::vector<Enemy>& enemies) {
    int count = 0;
    for (const auto& e : enemies) {
        if (e.active && e.type == EnemyType::SHIELDED_GUARD && e.shieldHp > 0) {
            ++count;
        }
    }
    return count >= 2;
}

void DamageMergedGuardShield(std::vector<Enemy>& enemies, int damage) {
    Enemy* g[2] = { nullptr, nullptr };
    int count = 0;
    for (auto& e : enemies) {
        if (e.active && e.type == EnemyType::SHIELDED_GUARD && e.shieldHp > 0) {
            if (count < 2) g[count] = &e;
            ++count;
        }
    }
    if (count < 2) return;

    // 兩隻護衛共用同一個合體血池，同步扣血、同步破盾並同時進入再生計時
    int total = g[0]->shieldHp + g[1]->shieldHp - damage;
    if (total <= 0) {
        for (int i = 0; i < 2; ++i) {
            g[i]->shieldHp = 0;
            g[i]->shieldRegenTimer = GUARD_SHIELD_REGEN_TIME;
            g[i]->shieldFlashTimer = 0.2f;
        }
    }
    else {
        int hp0 = (total + 1) / 2;
        int hp1 = std::max(1, total / 2);
        g[0]->shieldHp = hp0;
        g[1]->shieldHp = hp1;
        g[0]->shieldFlashTimer = 0.12f;
        g[1]->shieldFlashTimer = 0.12f;
    }
}

void BreakMergedGuardShield(std::vector<Enemy>& enemies) {
    for (auto& e : enemies) {
        if (e.active && e.type == EnemyType::SHIELDED_GUARD && e.shieldHp > 0) {
            e.shieldHp = 0;
            e.shieldRegenTimer = GUARD_SHIELD_REGEN_TIME;
            e.shieldFlashTimer = 0.2f;
        }
    }
}

bool TryBlockWithShield(Enemy& enemy, Vector2 bulletPos, int damage) {
    if (enemy.type != EnemyType::SHIELDED_GUARD || enemy.shieldHp <= 0) return false;

    Vector2 arcCenter = {
        enemy.pos.x - enemy.facingDir.x * 10.0f,
        enemy.pos.y - enemy.facingDir.y * 10.0f
    };
    float shieldRadius = enemy.radius + 22.0f;

    float dx = bulletPos.x - arcCenter.x;
    float dy = bulletPos.y - arcCenter.y;
    float dist = std::sqrt(dx * dx + dy * dy);
    if (dist > shieldRadius + 12.0f || dist < shieldRadius - 22.0f) return false;

    Vector2 toBullet = NormalizeVec({ dx, dy });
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

bool TryBlockWithMergedShield(std::vector<Enemy>& enemies, Vector2 bulletPos, int damage) {
    Enemy* g[2] = { nullptr, nullptr };
    int count = 0;
    for (auto& e : enemies) {
        if (e.active && e.type == EnemyType::SHIELDED_GUARD && e.shieldHp > 0) {
            if (count < 2) g[count] = &e;
            ++count;
        }
    }
    if (count < 2) return false;

    float dx = bulletPos.x - BOSS_POS_X;
    float dy = bulletPos.y - BOSS_POS_Y;
    float dist = std::sqrt(dx * dx + dy * dy);
    float megaRadius = GUARD_ORBIT_RADIUS + GUARD_RADIUS + 14.0f;
    if (dist > megaRadius + 14.0f || dist < megaRadius - 22.0f) return false;

    float angle = std::atan2(dy, dx);
    float minA = std::min(g[0]->guardOrbitAngle, g[1]->guardOrbitAngle) - 0.24f;
    float maxA = std::max(g[0]->guardOrbitAngle, g[1]->guardOrbitAngle) + 0.24f;
    if (angle < minA || angle > maxA) return false;

    DamageMergedGuardShield(enemies, damage);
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
        e.pos.y > 260.0f && e.pos.y < SCREEN_HEIGHT - 45.0f);

    if (!insideArena) {
        Vector2 toCenter = NormalizeVec({ SCREEN_WIDTH * 0.5f - e.pos.x, SCREEN_HEIGHT * 0.62f - e.pos.y });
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
    if (e.pos.y < 260.0f) e.pos.y = 260.0f;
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
    if (e.hp <= 0) {
        e.visualAngle += 18.0f * dt;
        return;
    }

    bool phase2 = (e.hp <= e.maxHp / 2);
    if (phase2 && e.bossPhase == 1) {
        e.bossPhase = 2;
        e.phase2TransitionTimer = BOSS_PHASE2_TRANSITION_DURATION;
        e.shootTimer = 0.5f;
    }

    if (e.phase2TransitionTimer > 0.0f) {
        e.phase2TransitionTimer -= dt;
        if (e.phase2TransitionTimer <= 0.0f) {
            e.phase2TransitionTimer = 0.0f;
            e.phase2ShockwavePending = true;
        }
        e.visualAngle += 190.0f * dt;
        return;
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

    float spawnDist = e.radius - 8.0f;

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

        e.animTime += dt;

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
                slotOffset = (guardIndex == 0) ? -0.21f : 0.21f;
            }
            else if (totalGuards >= 3) {
                float step = 0.36f;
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

    // 若場上 2 隻護衛皆持有護盾（合體狀態），自動平衡成共享血池避免其中一隻先破盾
    Enemy* sg[2] = { nullptr, nullptr };
    int shieldedCount = 0;
    for (auto& e : enemies) {
        if (e.active && e.type == EnemyType::SHIELDED_GUARD && e.shieldHp > 0) {
            if (shieldedCount < 2) sg[shieldedCount] = &e;
            ++shieldedCount;
        }
    }
    if (shieldedCount >= 2 && std::abs(sg[0]->shieldHp - sg[1]->shieldHp) > 1) {
        int total = sg[0]->shieldHp + sg[1]->shieldHp;
        sg[0]->shieldHp = (total + 1) / 2;
        sg[1]->shieldHp = std::max(1, total / 2);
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
    Vector2 arcCenter = {
        e.pos.x - e.facingDir.x * 10.0f,
        e.pos.y - e.facingDir.y * 10.0f
    };
    float shieldRadius = e.radius + 22.0f;
    const int segments = 18;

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
            Vector2 pt = { arcCenter.x + std::cos(a) * shieldRadius, arcCenter.y + std::sin(a) * shieldRadius };
            if (i == 0) startPt = pt;
            if (i == segments) endPt = pt;
            if (i > 0) {
                DrawLineEx(prev, pt, glowThick, Fade(glowColor, 0.35f));
                DrawLineEx(prev, pt, coreThick, coreColor);
            }
            prev = pt;
        }
        DrawCircleV(startPt, 3.5f, coreColor);
        DrawCircleV(endPt, 3.5f, coreColor);
    }
    else {
        float regenProgress = 1.0f - (e.shieldRegenTimer / GUARD_SHIELD_REGEN_TIME);
        if (regenProgress < 0.0f) regenProgress = 0.0f;
        if (regenProgress > 1.0f) regenProgress = 1.0f;

        Vector2 prev{};
        for (int i = 0; i <= segments; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(segments);
            float a = (centerAngle - halfRad) + t * (2.0f * halfRad);
            Vector2 pt = { arcCenter.x + std::cos(a) * shieldRadius, arcCenter.y + std::sin(a) * shieldRadius };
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

static void DrawChaserModel(const Enemy& e) {
    Vector2 dir = e.facingDir;

    bool hit = (e.hitFlashTimer > 0.0f);
    Color wingCol = hit ? WHITE : Color{ 155, 22, 42, 255 };
    Color bodyCol = hit ? WHITE : Color{ 235, 50, 65, 255 };
    Color edgeCol = hit ? SKYBLUE : Color{ 255, 130, 110, 255 };

    float flame = 12.0f + 3.5f * std::sin(e.animTime * 36.0f + e.pos.x * 0.1f);
    Vector2 fL = LocalToWorld(e.pos, dir, -7.0f, -4.5f);
    Vector2 fR = LocalToWorld(e.pos, dir, -7.0f, 4.5f);
    Vector2 fTip = LocalToWorld(e.pos, dir, -7.0f - flame, 0.0f);
    DrawTriSafe(fL, fR, fTip, Fade(ORANGE, 0.85f));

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

    Vector2 eye = LocalToWorld(e.pos, dir, 4.0f, 0.0f);
    DrawCircleV(eye, 3.5f, hit ? RED : YELLOW);
}

static void DrawSniperModel(const Enemy& e) {
    Vector2 dir = e.facingDir;
    Vector2 muzzle = LocalToWorld(e.pos, dir, 25.0f, 0.0f);

    if (e.isCharging) {
        Vector2 laserEnd = {
            muzzle.x + dir.x * 1400.0f,
            muzzle.y + dir.y * 1400.0f
        };
        float chargeRatio = 1.0f - (e.shootTimer / SNIPER_CHARGE_TIME);
        if (chargeRatio < 0.0f) chargeRatio = 0.0f;
        if (chargeRatio > 1.0f) chargeRatio = 1.0f;

        if (e.aimLocked) {
            float pulse = (static_cast<int>(e.animTime * 30.0f) % 2 == 0) ? 1.0f : 0.65f;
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

    Vector2 railL0 = LocalToWorld(e.pos, dir, 4.0f, -3.5f);
    Vector2 railL1 = LocalToWorld(e.pos, dir, 25.0f, -2.5f);
    Vector2 railR0 = LocalToWorld(e.pos, dir, 4.0f, 3.5f);
    Vector2 railR1 = LocalToWorld(e.pos, dir, 25.0f, 2.5f);
    DrawLineEx(railL0, railL1, 2.8f, hit ? WHITE : LIGHTGRAY);
    DrawLineEx(railR0, railR1, 2.8f, hit ? WHITE : LIGHTGRAY);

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

    DrawCircleV(e.pos, 4.5f, e.isCharging ? WHITE : MAGENTA);
    DrawCircleLines(static_cast<int>(e.pos.x), static_cast<int>(e.pos.y), 6.5f, edgeCol);
}

static void DrawGuardModel(const Enemy& e, bool bossAlive, bool mergedShield) {
    if (bossAlive) {
        Vector2 bossPos = { BOSS_POS_X, BOSS_POS_Y };
        DrawLineEx(bossPos, e.pos, 4.5f, Fade(SKYBLUE, 0.12f));
        DrawLineEx(bossPos, e.pos, 1.6f, Fade(SKYBLUE, 0.35f));

        for (int i = 0; i < 3; ++i) {
            float u = std::fmod(e.animTime * 0.75f + i / 3.0f, 1.0f);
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

    DrawPoly(e.pos, 6, e.radius, rotDeg, bodyCol);
    DrawPolyLinesEx(e.pos, 6, e.radius, rotDeg, 2.4f, rimCol);
    DrawPoly(e.pos, 6, e.radius * 0.52f, rotDeg + 30.0f, hit ? WHITE : Color{ 45, 52, 70, 255 });
    DrawCircleV(e.pos, 6.0f, (e.shieldHp > 0) ? (mergedShield ? GOLD : SKYBLUE) : ORANGE);

    if (!mergedShield) {
        DrawShieldArc(e);
    }

    float barW = e.radius * 2.2f;
    int bx = static_cast<int>(e.pos.x - barW * 0.5f);
    int by = static_cast<int>(e.pos.y - e.radius - 20.0f);
    DrawRectangle(bx, by, static_cast<int>(barW), 4, DARKGRAY);
    if (e.shieldHp > 0) {
        float sRatio = static_cast<float>(e.shieldHp) / static_cast<float>(e.maxShieldHp);
        DrawRectangle(bx, by, static_cast<int>(barW * sRatio), 4, mergedShield ? GOLD : SKYBLUE);
    }
    else {
        float rRatio = 1.0f - (e.shieldRegenTimer / GUARD_SHIELD_REGEN_TIME);
        DrawRectangle(bx, by, static_cast<int>(barW * rRatio), 4, Fade(SKYBLUE, 0.45f));
    }
}

static void DrawBossModel(const Enemy& e) {
    bool phase2 = (e.bossPhase == 2);
    bool transitioning = (e.phase2TransitionTimer > 0.0f);
    bool dying = (e.hp <= 0);
    bool hit = (e.hitFlashTimer > 0.0f) || (dying && static_cast<int>(e.animTime * 22.0f) % 2 == 0);
    float t = e.animTime;
    float scale = e.radius / 74.0f;

    Color auraCol = phase2 ? Color{ 255, 45, 70, 255 } : Color{ 165, 55, 225, 255 };
    Color rimCol = phase2 ? GOLD : MAGENTA;
    Color accent = phase2 ? RED : SKYBLUE;

    // 1. 軌道要塞外圍能量光暈
    float pulse = 5.5f * std::sin(t * (phase2 ? 7.0f : 3.2f));
    DrawCircleGradient(e.pos, e.radius + 54.0f + pulse,
        Fade(auraCol, phase2 ? 0.34f : 0.24f),
        Fade(auraCol, 0.0f));

    // 2. 左右兩側非受擊背景機翼
    Color wingDark = phase2 ? Color{ 28, 13, 22, 225 } : Color{ 18, 17, 34, 225 };
    Color wingMid = phase2 ? Color{ 44, 18, 30, 230 } : Color{ 28, 25, 48, 230 };
    Color wingRim = Fade(rimCol, 0.28f);

    for (int side = -1; side <= 1; side += 2) {
        float sx = static_cast<float>(side) * scale;
        Vector2 w1 = { e.pos.x + sx * 58.0f,  e.pos.y - 38.0f * scale };
        Vector2 w2 = { e.pos.x + sx * 162.0f, e.pos.y - 26.0f * scale };
        Vector2 w3 = { e.pos.x + sx * 182.0f, e.pos.y + 8.0f * scale };
        Vector2 w4 = { e.pos.x + sx * 126.0f, e.pos.y + 26.0f * scale };
        Vector2 w5 = { e.pos.x + sx * 64.0f,  e.pos.y + 34.0f * scale };

        DrawTriSafe(w1, w2, w5, wingDark);
        DrawTriSafe(w2, w3, w4, wingDark);
        DrawTriSafe(w2, w4, w5, wingMid);

        DrawLineEx(w1, w2, 2.0f, wingRim);
        DrawLineEx(w2, w3, 2.0f, wingRim);
        DrawLineEx(w3, w4, 1.8f, Fade(wingRim, 0.75f));
        DrawLineEx(w4, w5, 1.8f, Fade(wingRim, 0.75f));

        Vector2 stripA = { e.pos.x + sx * 88.0f,  e.pos.y - 10.0f * scale };
        Vector2 stripB = { e.pos.x + sx * 146.0f, e.pos.y - 4.0f * scale };
        DrawLineEx(stripA, stripB, 3.0f, Fade(accent, 0.26f));

        float blink = 0.55f + 0.45f * std::sin(t * 6.0f + side);
        DrawCircleV({ e.pos.x + sx * 166.0f, e.pos.y + 4.0f * scale }, 4.2f, Fade(accent, 0.35f * blink));
    }

    // 3. 中央八角要塞主體
    Color outerColor = hit ? WHITE : (phase2 ? Color{ 175, 24, 56, 255 } : Color{ 96, 32, 130, 255 });
    Color midColor = hit ? WHITE : (phase2 ? Color{ 105, 16, 36, 255 } : Color{ 54, 22, 86, 255 });

    DrawPoly(e.pos, 8, e.radius, e.visualAngle, outerColor);
    DrawPolyLinesEx(e.pos, 8, e.radius, e.visualAngle, 4.2f, rimCol);

    for (int i = 0; i < 8; ++i) {
        float a = (e.visualAngle + i * 45.0f) * DEG2RAD;
        Vector2 pIn = { e.pos.x + std::cos(a) * (e.radius * 0.52f), e.pos.y + std::sin(a) * (e.radius * 0.52f) };
        Vector2 pOut = { e.pos.x + std::cos(a) * (e.radius * 0.92f), e.pos.y + std::sin(a) * (e.radius * 0.92f) };
        DrawLineEx(pIn, pOut, 2.8f, Fade(rimCol, 0.72f));
        DrawCircleV(pOut, 4.0f, phase2 ? YELLOW : WHITE);
    }

    // 4. 中層反向旋轉六角裝甲環
    DrawPoly(e.pos, 6, e.radius * 0.66f, -e.visualAngle * 1.45f, midColor);
    DrawPolyLinesEx(e.pos, 6, e.radius * 0.66f, -e.visualAngle * 1.45f, 2.8f, Fade(WHITE, 0.85f));

    // 5. 內層脈動反應爐核心
    float coreR = e.radius * 0.34f + 3.0f * std::sin(t * (phase2 ? 12.0f : 5.0f));
    DrawCircleV(e.pos, coreR * 1.25f, Fade(phase2 ? RED : MAGENTA, 0.38f));
    DrawCircleV(e.pos, coreR, phase2 ? Color{ 255, 55, 70, 255 } : Color{ 195, 80, 255, 255 });
    DrawCircleV(e.pos, coreR * 0.52f, phase2 ? YELLOW : WHITE);
    DrawCircleLines(static_cast<int>(e.pos.x), static_cast<int>(e.pos.y), coreR, WHITE);

    // 6. 第二階段高壓電弧（蓄能衝擊波發射後才啟動）
    if (phase2 && !transitioning && !dying) {
        for (int i = 0; i < 4; ++i) {
            float baseA = t * 3.8f + i * (PI * 0.5f);
            float jitter = 0.25f * std::sin(t * 27.0f + i * 2.1f);
            Vector2 p0 = { e.pos.x + std::cos(baseA) * (coreR + 2.0f),
                           e.pos.y + std::sin(baseA) * (coreR + 2.0f) };
            Vector2 p1 = { e.pos.x + std::cos(baseA + jitter) * (e.radius * 0.62f),
                           e.pos.y + std::sin(baseA + jitter) * (e.radius * 0.62f) };
            Vector2 p2 = { e.pos.x + std::cos(baseA - jitter * 0.6f) * (e.radius * 0.96f),
                           e.pos.y + std::sin(baseA - jitter * 0.6f) * (e.radius * 0.96f) };
            DrawLineEx(p0, p1, 2.6f, GOLD);
            DrawLineEx(p1, p2, 2.2f, WHITE);
        }
    }

    // 7. 二階無敵強化動畫（向內收縮的赤金聚能環＋無敵護罩）
    if (transitioning) {
        float progress = 1.0f - (e.phase2TransitionTimer / BOSS_PHASE2_TRANSITION_DURATION);
        float shieldPulse = 4.0f * std::sin(t * 24.0f);

        DrawCircleV(e.pos, e.radius + 18.0f + shieldPulse, Fade(GOLD, 0.16f));
        DrawCircleLines(static_cast<int>(e.pos.x), static_cast<int>(e.pos.y),
            e.radius + 18.0f + shieldPulse, GOLD);
        DrawCircleLines(static_cast<int>(e.pos.x), static_cast<int>(e.pos.y),
            e.radius + 14.0f + shieldPulse * 0.5f, WHITE);

        for (int i = 0; i < 3; ++i) {
            float p = std::fmod(progress * 2.5f + i / 3.0f, 1.0f);
            float ringR = (e.radius + 95.0f) * (1.0f - p) + e.radius * 0.35f * p;
            DrawCircleLines(static_cast<int>(e.pos.x), static_cast<int>(e.pos.y),
                ringR, Fade((i % 2 == 0) ? GOLD : RED, (1.0f - p) * 0.9f));
        }

        const char* invLabel = "OVERDRIVE CHARGING [INVULNERABLE]";
        int tw = MeasureText(invLabel, 14);
        DrawText(invLabel, static_cast<int>(e.pos.x) - tw / 2,
            static_cast<int>(e.pos.y + e.radius + 26.0f), 14, GOLD);
    }
}

void DrawEnemies(const std::vector<Enemy>& enemies) {
    bool bossAlive = (FindActiveBoss(enemies) != nullptr);

    const Enemy* sg[2] = { nullptr, nullptr };
    int shieldedGuards = 0;
    for (const auto& e : enemies) {
        if (e.active && e.type == EnemyType::SHIELDED_GUARD && e.shieldHp > 0) {
            if (shieldedGuards < 2) sg[shieldedGuards] = &e;
            ++shieldedGuards;
        }
    }
    bool hasMergedShield = (shieldedGuards >= 2);

    for (const auto& e : enemies) {
        if (!e.active) continue;

        if (e.type == EnemyType::CHASER) {
            DrawChaserModel(e);
        }
        else if (e.type == EnemyType::SNIPER) {
            DrawSniperModel(e);
        }
        else if (e.type == EnemyType::SHIELDED_GUARD) {
            DrawGuardModel(e, bossAlive, hasMergedShield);
        }
        else if (e.type == EnemyType::BOSS) {
            DrawBossModel(e);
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

    // 雙護衛合體連攜巨盾（共享耐久低於 40% 時轉橘黃警示）
    if (hasMergedShield) {
        float sharedRatio = static_cast<float>(sg[0]->shieldHp + sg[1]->shieldHp) /
            static_cast<float>(sg[0]->maxShieldHp + sg[1]->maxShieldHp);
        bool flashed = (sg[0]->shieldFlashTimer > 0.0f || sg[1]->shieldFlashTimer > 0.0f);
        Color glowCol = flashed ? WHITE : (sharedRatio <= 0.4f ? ORANGE : Color{ 80, 220, 255, 255 });
        Color coreCol = flashed ? WHITE : (sharedRatio <= 0.4f ? YELLOW : GOLD);

        DrawLineEx(sg[0]->pos, sg[1]->pos, 3.0f, Fade(coreCol, 0.55f));

        float minA = std::min(sg[0]->guardOrbitAngle, sg[1]->guardOrbitAngle) - 0.24f;
        float maxA = std::max(sg[0]->guardOrbitAngle, sg[1]->guardOrbitAngle) + 0.24f;
        float megaR = GUARD_ORBIT_RADIUS + GUARD_RADIUS + 14.0f;

        const int segs = 26;
        Vector2 prev{};
        Vector2 startPt{};
        Vector2 endPt{};
        for (int i = 0; i <= segs; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(segs);
            float a = minA + t * (maxA - minA);
            Vector2 pt = { BOSS_POS_X + std::cos(a) * megaR, BOSS_POS_Y + std::sin(a) * megaR };
            if (i == 0) startPt = pt;
            if (i == segs) endPt = pt;
            if (i > 0) {
                DrawLineEx(prev, pt, flashed ? 14.0f : 11.0f, Fade(glowCol, 0.42f));
                DrawLineEx(prev, pt, flashed ? 5.5f : 4.0f, coreCol);
            }
            prev = pt;
        }
        DrawCircleV(startPt, 4.5f, coreCol);
        DrawCircleV(endPt, 4.5f, coreCol);
    }
}