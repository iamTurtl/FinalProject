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
    e.shieldHp = GUARD_SHIELD_MAX_HP;
    e.maxShieldHp = GUARD_SHIELD_MAX_HP;
    e.shieldRegenTimer = 0.0f;
    e.contactDamage = GUARD_CONTACT_DAMAGE;
    e.scoreValue = GUARD_SCORE;
    enemies.push_back(e);
}

void SpawnBoss(std::vector<Enemy>& enemies) {
    Enemy e = MakeBaseEnemy(EnemyType::BOSS, { BOSS_POS_X, BOSS_POS_Y });
    e.radius = BOSS_RADIUS;
    e.speed = 0.0f; // 固定在頂部不移動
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

    // 從左、右、下邊緣進場，避免直接重疊在頂部 Boss 臉上
    int side = GetRandomValue(0, 2);
    Vector2 pos = { 0.0f, 0.0f };
    const float offset = 28.0f;

    if (side == 0) {        // 左側
        pos = { -offset, static_cast<float>(GetRandomValue(220, SCREEN_HEIGHT - 80)) };
    }
    else if (side == 1) { // 右側
        pos = { SCREEN_WIDTH + offset, static_cast<float>(GetRandomValue(220, SCREEN_HEIGHT - 80)) };
    }
    else {                // 下方
        pos = { static_cast<float>(GetRandomValue(80, SCREEN_WIDTH - 80)), SCREEN_HEIGHT + offset };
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

bool TryBlockWithShield(Enemy& enemy, Vector2 bulletPos, int damage) {
    if (enemy.type != EnemyType::SHIELDED_GUARD || enemy.shieldHp <= 0) return false;

    Vector2 toBullet = NormalizeVec({ bulletPos.x - enemy.pos.x, bulletPos.y - enemy.pos.y });
    float dot = enemy.facingDir.x * toBullet.x + enemy.facingDir.y * toBullet.y;
    float threshold = std::cos(GUARD_SHIELD_HALF_ANGLE_DEG * DEG2RAD);
    if (dot < threshold) return false;

    // 護盾吸收傷害；歸零時碎裂並啟動再生倒數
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

static void UpdateSniper(Enemy& e, const Vector2& playerPos, std::vector<Bullet>& bullets, float dt) {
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
        e.shootTimer = 0.7f; // 進二階給一點喘息與節奏感
    }

    // 固定位置不移動，僅旋轉裝甲外環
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
        // 模式 0：大型慢速扇形彈（子彈最大、速度最慢）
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
        // 模式 1：環形擴散彈（一階中型彈；二階變成「大小交錯」環形彈）
        int count = phase2 ? 18 : 14;
        float step = (2.0f * PI) / static_cast<float>(count);
        for (int i = 0; i < count; ++i) {
            float a = e.patternAngle + i * step;
            Vector2 dir = { std::cos(a), std::sin(a) };
            Vector2 origin = { e.pos.x + dir.x * spawnDist, e.pos.y + dir.y * spawnDist };

            if (phase2 && (i % 2 == 0)) {
                // 二階偶數發：大型金色重彈
                SpawnBullet(bullets, origin, dir, 185.0f, 11.0f, 22.0f,
                    BOSS_BULLET_DAMAGE, false, GOLD);
            }
            else if (phase2) {
                // 二階奇數發：細長紫紅彈
                SpawnBullet(bullets, origin, dir, 215.0f, 4.5f, 16.0f,
                    BOSS_BULLET_DAMAGE, false, MAGENTA);
            }
            else {
                // 一階：中型粉紅長條彈
                SpawnBullet(bullets, origin, dir, 190.0f, 7.0f, 18.0f,
                    BOSS_BULLET_DAMAGE, false, Color{ 255, 75, 130, 255 });
            }
        }
        e.patternAngle += step * 0.5f;
        e.shootTimer = phase2 ? 1.15f : 1.35f;
    }
    else {
        // 模式 2：細長旋轉螺旋彈（子彈最細長、慢中帶密）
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

            // 護盾碎裂後的再生倒數
            if (e.shieldHp <= 0) {
                e.shieldRegenTimer -= dt;
                if (e.shieldRegenTimer <= 0.0f) {
                    e.shieldHp = e.maxShieldHp;
                    e.shieldRegenTimer = 0.0f;
                    e.shieldFlashTimer = 0.2f; // 再生完成時閃一下提示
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
            shieldColor = YELLOW; // 快碎裂時變黃警告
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
        // 碎裂再生中：先畫暗灰底弧，再依進度填滿淡藍恢復弧線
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
            Color color = (e.hitFlashTimer > 0.0f) ? WHITE : ORANGE;
            DrawPoly(e.pos, 6, e.radius, 0.0f, color);
            DrawPolyLinesEx(e.pos, 6, e.radius, 0.0f, 2.0f, GOLD);
            DrawShieldArc(e);

            // 護盾血條（放在本體血條上方，清楚顯示護盾剩餘與再生狀態）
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

            // 外層八角要塞裝甲
            DrawPoly(e.pos, 8, e.radius, e.visualAngle, outerColor);
            DrawPolyLinesEx(e.pos, 8, e.radius, e.visualAngle, 4.0f, rimColor);

            // 中層反向旋轉六角環
            DrawPoly(e.pos, 6, e.radius * 0.68f, -e.visualAngle * 1.4f, midColor);
            DrawPolyLinesEx(e.pos, 6, e.radius * 0.68f, -e.visualAngle * 1.4f, 2.5f, Fade(WHITE, 0.7f));

            // 內層能量核心
            DrawCircleV(e.pos, e.radius * 0.34f, phase2 ? RED : VIOLET);
            DrawCircleLines(static_cast<int>(e.pos.x), static_cast<int>(e.pos.y), e.radius * 0.34f, WHITE);
        }

        // 一般小怪血條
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