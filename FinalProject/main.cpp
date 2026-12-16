#include "raylib.h"
#include "config.h"
#include "bullet.h"
#include "player.h"
#include "enemy.h"
#include "pickup.h"
#include "ultimate.h"
#include <vector>
#include <cmath>
#include <algorithm>

// ============================================================
// 1. 粒子系統與微幅螢幕震動
// ============================================================
struct Particle {
    Vector2 pos{};
    Vector2 vel{};
    float radius = 2.0f;
    float life = 0.0f;
    float maxLife = 1.0f;
    Color color = WHITE;
};

struct ScreenShake {
    float timer = 0.0f;
    float duration = 0.0f;
    float intensity = 0.0f;
};

static void TriggerShake(ScreenShake& shake, float intensity, float duration) {
    if (intensity >= shake.intensity || shake.timer <= 0.0f) {
        shake.intensity = intensity;
        shake.duration = duration;
        shake.timer = duration;
    }
}

static Vector2 UpdateAndGetShakeOffset(ScreenShake& shake, float dt) {
    if (shake.timer <= 0.0f) return { 0.0f, 0.0f };
    shake.timer -= dt;
    if (shake.timer <= 0.0f) {
        shake.timer = 0.0f;
        shake.intensity = 0.0f;
        return { 0.0f, 0.0f };
    }
    float ratio = shake.timer / shake.duration;
    float mag = shake.intensity * ratio;
    float ox = (static_cast<float>(GetRandomValue(-100, 100)) / 100.0f) * mag;
    float oy = (static_cast<float>(GetRandomValue(-100, 100)) / 100.0f) * mag;
    return { ox, oy };
}

static void SpawnParticles(std::vector<Particle>& particles, Vector2 pos, int count,
    float minSpeed, float maxSpeed, float minSize, float maxSize,
    float minLife, float maxLife, Color color) {
    for (int i = 0; i < count; ++i) {
        float angle = static_cast<float>(GetRandomValue(0, 3599)) * 0.1f * DEG2RAD;
        float speed = minSpeed + (static_cast<float>(GetRandomValue(0, 1000)) / 1000.0f) * (maxSpeed - minSpeed);
        float size = minSize + (static_cast<float>(GetRandomValue(0, 1000)) / 1000.0f) * (maxSize - minSize);
        float life = minLife + (static_cast<float>(GetRandomValue(0, 1000)) / 1000.0f) * (maxLife - minLife);

        Particle p{};
        p.pos = pos;
        p.vel = { std::cos(angle) * speed, std::sin(angle) * speed };
        p.radius = size;
        p.life = life;
        p.maxLife = life;
        p.color = color;
        particles.push_back(p);
    }
}

static void SpawnEnemyDeathParticles(std::vector<Particle>& particles, ScreenShake& shake, const Enemy& e) {
    Color boomCol = (e.type == EnemyType::CHASER) ? RED
        : ((e.type == EnemyType::SNIPER) ? MAGENTA : ORANGE);
    SpawnParticles(particles, e.pos, 22, 80.0f, 310.0f, 3.0f, 6.2f, 0.28f, 0.58f, boomCol);
    SpawnParticles(particles, e.pos, 8, 50.0f, 170.0f, 2.0f, 4.0f, 0.18f, 0.38f, GOLD);
    TriggerShake(shake, 3.8f, 0.14f);
}

static void UpdateParticles(std::vector<Particle>& particles, float dt) {
    if (dt <= 0.0f) return;
    for (auto& p : particles) {
        p.life -= dt;
        p.pos.x += p.vel.x * dt;
        p.pos.y += p.vel.y * dt;
        float damp = std::exp(-4.5f * dt);
        p.vel.x *= damp;
        p.vel.y *= damp;
    }
    particles.erase(
        std::remove_if(particles.begin(), particles.end(),
            [](const Particle& p) { return p.life <= 0.0f; }),
        particles.end()
    );
}

static void DrawParticles(const std::vector<Particle>& particles) {
    for (const auto& p : particles) {
        if (p.life <= 0.0f) continue;
        float ratio = p.life / p.maxLife;
        float r = p.radius * (0.35f + 0.65f * ratio);
        DrawCircleV(p.pos, r, Fade(p.color, ratio));
    }
}

static void ClearFrozenVisualEffects(UltimateSystem& ult, Player& player) {
    ult.wheelOpen = false;
    ult.wheelHoverIndex = -1;
    ult.chronoTimer = 0.0f;
    ult.novaActive = false;
    ult.novaFlashTimer = 0.0f;
    ult.restoreTimer = 0.0f;
    ult.restoreVisualTimer = 0.0f;
    ult.laserTimer = 0.0f;
    ult.laserTickTimer = 0.0f;
    player.ultInvulnTimer = 0.0f;
    player.shieldBreakWaveTimer = 0.0f;
    player.ghosts.clear();
}

// ============================================================
// 2. 深空視差星空背景
// ============================================================
struct Star {
    Vector2 pos{};
    float speed = 0.0f;
    float radius = 1.0f;
    float twinklePhase = 0.0f;
    float twinkleSpeed = 1.0f;
    int layer = 0;
    Color color = WHITE;
};

struct NebulaCloud {
    Vector2 pos{};
    float radius = 200.0f;
    float speedY = 5.0f;
    Color normalColor = WHITE;
    Color phase2Color = WHITE;
};

struct SpaceBackground {
    std::vector<Star> stars;
    std::vector<NebulaCloud> nebulae;
    float phase2Blend = 0.0f;
};

static void InitSpaceBackground(SpaceBackground& bg) {
    bg.stars.clear();
    bg.nebulae.clear();
    bg.phase2Blend = 0.0f;

    const Color starPalette[4] = {
        Color{ 225, 238, 255, 255 },
        Color{ 170, 215, 255, 255 },
        Color{ 255, 240, 215, 255 },
        Color{ 210, 190, 255, 255 }
    };

    const int counts[3] = { 75, 45, 24 };
    for (int layer = 0; layer < 3; ++layer) {
        for (int i = 0; i < counts[layer]; ++i) {
            Star s{};
            s.pos = {
                static_cast<float>(GetRandomValue(0, SCREEN_WIDTH)),
                static_cast<float>(GetRandomValue(0, SCREEN_HEIGHT))
            };
            s.layer = layer;
            if (layer == 0) {
                s.speed = static_cast<float>(GetRandomValue(12, 24));
                s.radius = 1.0f;
            }
            else if (layer == 1) {
                s.speed = static_cast<float>(GetRandomValue(34, 58));
                s.radius = 1.5f;
            }
            else {
                s.speed = static_cast<float>(GetRandomValue(78, 125));
                s.radius = 2.1f;
            }
            s.twinklePhase = static_cast<float>(GetRandomValue(0, 628)) / 100.0f;
            s.twinkleSpeed = static_cast<float>(GetRandomValue(18, 45)) / 10.0f;
            s.color = starPalette[GetRandomValue(0, 3)];
            bg.stars.push_back(s);
        }
    }

    bg.nebulae.push_back({ { 230.0f, 190.0f }, 280.0f, 5.5f,
                           Color{ 65, 35, 130, 52 }, Color{ 130, 25, 55, 62 } });
    bg.nebulae.push_back({ { 1030.0f, 260.0f }, 310.0f, 4.5f,
                           Color{ 22, 75, 128, 46 }, Color{ 115, 28, 65, 55 } });
    bg.nebulae.push_back({ { 640.0f, 520.0f }, 340.0f, 3.8f,
                           Color{ 48, 30, 105, 40 }, Color{ 95, 20, 48, 52 } });
    bg.nebulae.push_back({ { 320.0f, 640.0f }, 240.0f, 6.2f,
                           Color{ 25, 88, 118, 36 }, Color{ 110, 32, 42, 46 } });
}

static Color LerpColorRGBA(Color a, Color b, float t) {
    return Color{
        static_cast<unsigned char>(a.r + (b.r - a.r) * t),
        static_cast<unsigned char>(a.g + (b.g - a.g) * t),
        static_cast<unsigned char>(a.b + (b.b - a.b) * t),
        static_cast<unsigned char>(a.a + (b.a - a.a) * t)
    };
}

static void UpdateSpaceBackground(SpaceBackground& bg, float dt, bool bossPhase2) {
    float targetBlend = bossPhase2 ? 1.0f : 0.0f;
    bg.phase2Blend += (targetBlend - bg.phase2Blend) * (2.5f * dt);
    if (bg.phase2Blend < 0.0f) bg.phase2Blend = 0.0f;
    if (bg.phase2Blend > 1.0f) bg.phase2Blend = 1.0f;

    float speedBoost = 1.0f + bg.phase2Blend * 0.55f;

    for (auto& n : bg.nebulae) {
        n.pos.y += n.speedY * speedBoost * dt;
        if (n.pos.y - n.radius > SCREEN_HEIGHT) {
            n.pos.y = -n.radius;
            n.pos.x = static_cast<float>(GetRandomValue(120, SCREEN_WIDTH - 120));
        }
    }

    for (auto& s : bg.stars) {
        s.pos.y += s.speed * speedBoost * dt;
        s.twinklePhase += s.twinkleSpeed * dt;
        if (s.pos.y > SCREEN_HEIGHT + 12.0f) {
            s.pos.y = -12.0f;
            s.pos.x = static_cast<float>(GetRandomValue(0, SCREEN_WIDTH));
        }
    }
}

static void DrawSpaceBackground(const SpaceBackground& bg) {
    Color topCol = LerpColorRGBA(Color{ 6, 9, 22, 255 }, Color{ 22, 6, 18, 255 }, bg.phase2Blend);
    Color botCol = LerpColorRGBA(Color{ 12, 18, 38, 255 }, Color{ 16, 10, 26, 255 }, bg.phase2Blend);
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, topCol, botCol);

    for (const auto& n : bg.nebulae) {
        Color c = LerpColorRGBA(n.normalColor, n.phase2Color, bg.phase2Blend);
        DrawCircleGradient(n.pos, n.radius, c, Color{ c.r, c.g, c.b, 0 });
    }

    for (const auto& s : bg.stars) {
        float twinkle = 0.55f + 0.45f * std::sin(s.twinklePhase);
        float baseAlpha = (s.layer == 0) ? 0.38f : ((s.layer == 1) ? 0.68f : 0.92f);
        Color col = Fade(s.color, baseAlpha * twinkle);

        if (s.layer == 2) {
            float trail = 4.0f + bg.phase2Blend * 5.0f;
            DrawLineEx({ s.pos.x, s.pos.y - trail }, s.pos, 1.4f, Fade(s.color, 0.35f * twinkle));
        }
        DrawCircleV(s.pos, s.radius, col);
    }
}

// ============================================================
// 3. 科技感 UI 元件與 F10 除錯覆蓋層
// ============================================================
static void DrawTechPanel(int x, int y, int w, int h, Color fill, Color border) {
    DrawRectangle(x, y, w, h, fill);
    DrawRectangleLinesEx({ static_cast<float>(x), static_cast<float>(y),
                           static_cast<float>(w), static_cast<float>(h) }, 1.5f, Fade(border, 0.55f));
    const float cLen = 14.0f;
    float fx = static_cast<float>(x);
    float fy = static_cast<float>(y);
    float fw = static_cast<float>(w);
    float fh = static_cast<float>(h);
    DrawLineEx({ fx, fy }, { fx + cLen, fy }, 3.0f, border);
    DrawLineEx({ fx, fy }, { fx, fy + cLen }, 3.0f, border);
    DrawLineEx({ fx + fw - cLen, fy }, { fx + fw, fy }, 3.0f, border);
    DrawLineEx({ fx + fw, fy }, { fx + fw, fy + cLen }, 3.0f, border);
    DrawLineEx({ fx, fy + fh - cLen }, { fx, fy + fh }, 3.0f, border);
    DrawLineEx({ fx, fy + fh }, { fx + cLen, fy + fh }, 3.0f, border);
    DrawLineEx({ fx + fw - cLen, fy + fh }, { fx + fw, fy + fh }, 3.0f, border);
    DrawLineEx({ fx + fw, fy + fh - cLen }, { fx + fw, fy + fh }, 3.0f, border);
}

static void DrawSciFiCrosshair(Vector2 m, bool ultReady) {
    Color c = ultReady ? GOLD : Color{ 140, 235, 255, 255 };
    float r = ultReady ? 11.0f : 9.0f;
    DrawCircleLines(static_cast<int>(m.x), static_cast<int>(m.y), r, Fade(c, 0.9f));
    DrawLineEx({ m.x - r - 5.0f, m.y }, { m.x - r + 2.0f, m.y }, 1.8f, c);
    DrawLineEx({ m.x + r - 2.0f, m.y }, { m.x + r + 5.0f, m.y }, 1.8f, c);
    DrawLineEx({ m.x, m.y - r - 5.0f }, { m.x, m.y - r + 2.0f }, 1.8f, c);
    DrawLineEx({ m.x, m.y + r - 2.0f }, { m.x, m.y + r + 5.0f }, 1.8f, c);
    DrawCircleV(m, 2.0f, WHITE);
}

static void DrawDebugHitboxes(const Player& player, bool hidePlayer,
    const std::vector<Bullet>& bullets,
    const std::vector<Enemy>& enemies,
    const std::vector<Pickup>& pickups) {
    if (!hidePlayer) {
        DrawCircleLines(static_cast<int>(player.pos.x), static_cast<int>(player.pos.y), player.radius, GREEN);
    }
    for (const auto& e : enemies) {
        if (!e.active) continue;
        DrawCircleLines(static_cast<int>(e.pos.x), static_cast<int>(e.pos.y), e.radius, RED);
        if (e.type == EnemyType::SHIELDED_GUARD && e.shieldHp > 0) {
            DrawCircleLines(static_cast<int>(e.pos.x), static_cast<int>(e.pos.y), e.radius + 22.0f, SKYBLUE);
        }
    }
    for (const auto& b : bullets) {
        if (!b.active) continue;
        DrawCircleLines(static_cast<int>(b.pos.x), static_cast<int>(b.pos.y), b.radius,
            b.fromPlayer ? SKYBLUE : ORANGE);
    }
    for (const auto& p : pickups) {
        if (!p.active) continue;
        DrawCircleLines(static_cast<int>(p.pos.x), static_cast<int>(p.pos.y), p.radius, YELLOW);
    }
}

static void DrawDebugTelemetryPanel(const std::vector<Bullet>& bullets,
    const std::vector<Enemy>& enemies,
    const std::vector<Particle>& particles,
    bool godMode) {
    int px = SCREEN_WIDTH - 235;
    int py = godMode ? 104 : 76;
    DrawTechPanel(px, py, 215, 114, Fade(Color{ 10, 15, 28, 255 }, 0.84f), GREEN);
    DrawText("TELEMETRY [F10]", px + 10, py + 8, 13, GREEN);
    DrawText(TextFormat("FPS: %d  (%.2f ms)", GetFPS(), GetFrameTime() * 1000.0f),
        px + 10, py + 30, 13, WHITE);
    DrawText(TextFormat("Bullets:   %d", static_cast<int>(bullets.size())), px + 10, py + 50, 13, SKYBLUE);
    DrawText(TextFormat("Enemies:   %d", static_cast<int>(enemies.size())), px + 10, py + 68, 13, ORANGE);
    DrawText(TextFormat("Particles: %d", static_cast<int>(particles.size())), px + 10, py + 86, 13, GOLD);
}

// ============================================================
// 4. 競技場與死亡／過場演出狀態
// ============================================================
struct ArenaManager {
    float summonTimer = 0.0f;
    bool phase2Announced = false;
    int nextBossDropHp = 0;
    float bannerTimer = 0.0f;
    const char* bannerText = nullptr;
    Color bannerColor = WHITE;

    // 結算統計
    float elapsedTime = 0.0f;
    int enemiesDefeated = 0;

    // Boss 瀕死連鎖爆炸
    bool bossDying = false;
    float bossDeathTimer = 0.0f;
    float bossExplosionTick = 0.0f;

    // 玩家兩段爆炸死亡
    bool playerDying = false;
    float playerDeathTimer = 0.0f;
    bool playerSecondBlastDone = false;

    // Boss 二階蓄能結束衝擊波
    bool bossShockwaveActive = false;
    float bossShockwaveRadius = 0.0f;
    bool bossShockwaveHitPlayer = false;
};

static void ResetGame(Player& player, UltimateSystem& ult, std::vector<Bullet>& bullets,
    std::vector<Enemy>& enemies, std::vector<Pickup>& pickups,
    std::vector<Particle>& particles, ScreenShake& shake,
    ArenaManager& arena, int& score, bool sandboxMode, bool& godMode) {
    InitPlayer(player);
    InitUltimate(ult);
    bullets.clear();
    enemies.clear();
    pickups.clear();
    particles.clear();
    shake = ScreenShake{};
    score = 0;
    godMode = false;

    arena.summonTimer = 2.8f;
    arena.phase2Announced = false;
    arena.nextBossDropHp = BOSS_MAX_HP - BOSS_DROP_HP_STEP;
    arena.elapsedTime = 0.0f;
    arena.enemiesDefeated = 0;
    arena.bossDying = false;
    arena.bossDeathTimer = 0.0f;
    arena.bossExplosionTick = 0.0f;
    arena.playerDying = false;
    arena.playerDeathTimer = 0.0f;
    arena.playerSecondBlastDone = false;
    arena.bossShockwaveActive = false;
    arena.bossShockwaveRadius = 0.0f;
    arena.bossShockwaveHitPlayer = false;

    if (sandboxMode) {
        RefillUltimateForTest(ult);
        arena.bannerTimer = 2.6f;
        arena.bannerText = "DEMO SANDBOX - USE F1~F10 TO SHOWCASE";
        arena.bannerColor = GOLD;
    }
    else {
        SpawnBoss(enemies);
        arena.bannerTimer = 2.2f;
        arena.bannerText = "BOSS BATTLE - PHASE 1";
        arena.bannerColor = SKYBLUE;
    }
}

static int CountActiveMinions(const std::vector<Enemy>& enemies) {
    int count = 0;
    for (const auto& e : enemies) {
        if (e.active && e.type != EnemyType::BOSS) ++count;
    }
    return count;
}

static int CountActiveGuards(const std::vector<Enemy>& enemies) {
    int count = 0;
    for (const auto& e : enemies) {
        if (e.active && e.type == EnemyType::SHIELDED_GUARD) ++count;
    }
    return count;
}

static void TriggerShieldBreakBlast(Vector2 origin, std::vector<Bullet>& bullets,
    std::vector<Enemy>& enemies,
    std::vector<Particle>& particles, ScreenShake& shake) {
    const float rSq = PLAYER_SHIELD_BREAK_RADIUS * PLAYER_SHIELD_BREAK_RADIUS;

    for (auto& b : bullets) {
        if (!b.active || b.fromPlayer) continue;
        float dx = b.pos.x - origin.x;
        float dy = b.pos.y - origin.y;
        if (dx * dx + dy * dy <= rSq) {
            SpawnParticles(particles, b.pos, 4, 60.0f, 175.0f, 2.0f, 3.8f, 0.18f, 0.36f, SKYBLUE);
            b.active = false;
        }
    }

    for (auto& e : enemies) {
        if (!e.active) continue;
        float dx = e.pos.x - origin.x;
        float dy = e.pos.y - origin.y;
        float dist = std::sqrt(dx * dx + dy * dy);
        if (dist <= PLAYER_SHIELD_BREAK_RADIUS + e.radius) {
            ApplyEnemyKnockback(e, origin, PLAYER_SHIELD_BREAK_KNOCKBACK, PLAYER_SHIELD_BREAK_KNOCK_TIME);
        }
    }

    SpawnParticles(particles, origin, 34, 140.0f, 400.0f, 3.0f, 6.2f, 0.32f, 0.62f, Color{ 110, 235, 255, 255 });
    TriggerShake(shake, 8.0f, 0.25f);
}

static void UpdateArena(ArenaManager& arena, std::vector<Enemy>& enemies,
    std::vector<Pickup>& pickups, std::vector<Particle>& particles,
    ScreenShake& shake, bool sandboxMode, float dt) {
    if (arena.bannerTimer > 0.0f) {
        arena.bannerTimer -= dt;
    }

    if (arena.bossDying || arena.playerDying) return;

    const Enemy* boss = FindActiveBoss(enemies);
    if (boss == nullptr) return;

    if (boss->bossPhase == 2 && !arena.phase2Announced) {
        arena.phase2Announced = true;
        arena.bannerText = "BOSS PHASE 2: OVERDRIVE!";
        arena.bannerColor = RED;
        arena.bannerTimer = 2.5f;
        arena.summonTimer = 2.2f;
        SpawnParticles(particles, boss->pos, 50, 140.0f, 440.0f, 4.0f, 8.0f, 0.45f, 0.85f, RED);
        SpawnParticles(particles, boss->pos, 26, 100.0f, 340.0f, 3.0f, 6.5f, 0.35f, 0.70f, GOLD);
        TriggerShake(shake, 9.5f, 0.35f);
    }

    if (sandboxMode) return;

    while (boss->hp <= arena.nextBossDropHp && arena.nextBossDropHp > 0) {
        Vector2 dropPos = {
            BOSS_POS_X + static_cast<float>(GetRandomValue(-200, 200)),
            BOSS_POS_Y + BOSS_RADIUS + 70.0f
        };
        SpawnRandomPickup(pickups, dropPos);
        arena.nextBossDropHp -= BOSS_DROP_HP_STEP;
    }

    float hpRatio = static_cast<float>(boss->hp) / static_cast<float>(boss->maxHp);
    arena.summonTimer -= dt;
    if (arena.summonTimer <= 0.0f) {
        if (CountActiveMinions(enemies) < 5) {
            int activeGuards = CountActiveGuards(enemies);
            bool canSpawnGuard = (activeGuards < GUARD_MAX_ACTIVE);

            if (hpRatio > 0.75f) {
                int roll = GetRandomValue(0, 99);
                SpawnEnemyAtEdge(enemies, (roll < 70) ? EnemyType::CHASER : EnemyType::SNIPER);
                arena.summonTimer = 3.2f;
            }
            else if (hpRatio > 0.50f) {
                int roll = GetRandomValue(0, 99);
                if (roll < 40) SpawnEnemyAtEdge(enemies, EnemyType::CHASER);
                else if (roll < 70 || !canSpawnGuard) SpawnEnemyAtEdge(enemies, EnemyType::SNIPER);
                else if (activeGuards == 0 || GetRandomValue(0, 99) < 40) SpawnBossGuard(enemies);
                else SpawnEnemyAtEdge(enemies, EnemyType::SNIPER);
                arena.summonTimer = 2.8f;
            }
            else {
                int roll = GetRandomValue(0, 99);
                if (roll < 30) SpawnEnemyAtEdge(enemies, EnemyType::CHASER);
                else if (roll < 65 || !canSpawnGuard) SpawnEnemyAtEdge(enemies, EnemyType::SNIPER);
                else if (activeGuards == 0 || GetRandomValue(0, 99) < 40) SpawnBossGuard(enemies);
                else SpawnEnemyAtEdge(enemies, EnemyType::SNIPER);
                arena.summonTimer = 2.3f;
            }
        }
        else {
            arena.summonTimer = 1.2f;
        }
    }
}

static void DrawHUD(const Player& player, const ArenaManager& arena,
    const std::vector<Enemy>& enemies, int score,
    bool magnetAssist, bool sandboxMode, bool godMode, bool showDebug) {
    DrawRectangle(20, 20, 220, 20, DARKGRAY);
    float hpRatio = static_cast<float>(player.hp) / static_cast<float>(player.maxHp);
    DrawRectangle(20, 20, static_cast<int>(220 * hpRatio), 20, GREEN);
    DrawRectangleLines(20, 20, 220, 20, WHITE);
    DrawText(TextFormat("HP %d/%d", player.hp, player.maxHp), 28, 23, 15, BLACK);

    DrawRectangle(20, 48, 220, 16, DARKGRAY);
    if (player.shieldLayers > 0) {
        DrawRectangle(20, 48, 220, 16, Color{ 90, 225, 255, 255 });
    }
    DrawRectangleLines(20, 48, 220, 16, WHITE);
    DrawText(player.shieldLayers > 0 ? "SHIELD LAYER: 1/1 [ACTIVE]" : "SHIELD LAYER: 0/1 [BROKEN]",
        28, 50, 12, player.shieldLayers > 0 ? BLACK : LIGHTGRAY);

    float dashReady = 1.0f - (player.dashCooldownTimer / DASH_COOLDOWN);
    if (dashReady < 0.0f) dashReady = 0.0f;
    if (dashReady > 1.0f) dashReady = 1.0f;
    DrawRectangle(20, 72, 220, 14, DARKGRAY);
    DrawRectangle(20, 72, static_cast<int>(220 * dashReady), 14, (dashReady >= 1.0f) ? YELLOW : ORANGE);
    DrawRectangleLines(20, 72, 220, 14, WHITE);
    DrawText((dashReady >= 1.0f) ? "DASH READY [SPACE]" : "DASH RECHARGING...", 28, 73, 12, BLACK);

    int buffY = 94;
    if (player.twinShotTimer > 0.0f) {
        float r = player.twinShotTimer / PICKUP_BUFF_DURATION;
        DrawRectangle(20, buffY, 220, 15, DARKGRAY);
        DrawRectangle(20, buffY, static_cast<int>(220 * r), 15, GOLD);
        DrawRectangleLines(20, buffY, 220, 15, WHITE);
        DrawText(TextFormat("TWIN BARREL  %.1fs", player.twinShotTimer), 28, buffY + 1, 12, BLACK);
        buffY += 20;
    }
    if (player.rapidFireTimer > 0.0f) {
        float r = player.rapidFireTimer / PICKUP_BUFF_DURATION;
        DrawRectangle(20, buffY, 220, 15, DARKGRAY);
        DrawRectangle(20, buffY, static_cast<int>(220 * r), 15, ORANGE);
        DrawRectangleLines(20, buffY, 220, 15, WHITE);
        DrawText(TextFormat("RAPID FIRE   %.1fs", player.rapidFireTimer), 28, buffY + 1, 12, BLACK);
    }

    DrawText(TextFormat("SCORE: %d", score), SCREEN_WIDTH - 235, 20, 24, WHITE);
    if (sandboxMode) {
        DrawText("SPACE: DEMO SANDBOX", SCREEN_WIDTH - 235, 50, 15, GOLD);
    }
    else {
        DrawText(magnetAssist ? "MODE: EASY (MAGNET ON)" : "MODE: NORMAL",
            SCREEN_WIDTH - 235, 50, 15, magnetAssist ? SKYBLUE : LIGHTGRAY);
    }

    if (godMode) {
        DrawRectangle(SCREEN_WIDTH - 235, 72, 215, 24, Fade(GOLD, 0.22f));
        DrawRectangleLines(SCREEN_WIDTH - 235, 72, 215, 24, GOLD);
        DrawText("GOD MODE [F2]: ON", SCREEN_WIDTH - 222, 77, 15, GOLD);
    }

    const Enemy* boss = FindActiveBoss(enemies);
    if (boss != nullptr) {
        int barW = 540;
        int barH = 22;
        int bx = (SCREEN_WIDTH - barW) / 2;
        int by = 14;
        float ratio = static_cast<float>(boss->hp) / static_cast<float>(boss->maxHp);
        bool phase2 = (boss->bossPhase == 2);

        DrawRectangle(bx, by, barW, barH, DARKGRAY);
        DrawRectangle(bx, by, static_cast<int>(barW * ratio), barH, phase2 ? RED : MAGENTA);
        DrawLine(bx + barW / 2, by, bx + barW / 2, by + barH, YELLOW);
        DrawRectangleLines(bx, by, barW, barH, WHITE);

        const char* bossLabel = TextFormat(phase2 ? "APEX CORE [PHASE 2]  %d / %d" : "APEX CORE [PHASE 1]  %d / %d",
            boss->hp, boss->maxHp);
        DrawText(bossLabel, bx + 12, by + 4, 15, WHITE);
    }

    if (arena.bannerTimer > 0.0f && arena.bannerText != nullptr) {
        int fontSize = 34;
        int textW = MeasureText(arena.bannerText, fontSize);
        DrawText(arena.bannerText, (SCREEN_WIDTH - textW) / 2, 265, fontSize, Fade(arena.bannerColor, 0.92f));
    }

    if (sandboxMode) {
        int panelX = 16;
        int panelY = SCREEN_HEIGHT - 224;
        DrawTechPanel(panelX, panelY, 282, 208, Fade(Color{ 10, 14, 26, 255 }, 0.80f), GOLD);
        DrawText("SANDBOX SHOWCASE KEYS", panelX + 10, panelY + 8, 14, GOLD);
        DrawText("[F1] Spawn Chaser", panelX + 10, panelY + 30, 13, LIGHTGRAY);
        DrawText("[F2] Toggle God Mode (Invincible)", panelX + 10, panelY + 48, 13, godMode ? GOLD : YELLOW);
        DrawText("[F3] Spawn Sniper", panelX + 10, panelY + 66, 13, LIGHTGRAY);
        DrawText("[F4] Spawn Shielded Guard", panelX + 10, panelY + 84, 13, LIGHTGRAY);
        DrawText("[F5] Spawn Boss / Boss Phase 2", panelX + 10, panelY + 102, 13, LIGHTGRAY);
        DrawText("[F6] Full HP & 1-Layer Shield", panelX + 10, panelY + 120, 13, SKYBLUE);
        DrawText("[F7] Spawn All 4 Pickups", panelX + 10, panelY + 138, 13, LIGHTGRAY);
        DrawText("[F8] Instant Full Ult Energy", panelX + 10, panelY + 156, 13, GOLD);
        DrawText("[F9] Clear All Enemies & Bullets", panelX + 10, panelY + 174, 13, RED);
        DrawText("[F10] Toggle Telemetry & Hitboxes", panelX + 10, panelY + 190, 13, showDebug ? GREEN : LIGHTGRAY);
    }
    else {
        DrawText("[F2] God  [F5] Phase2  [F6] Guard  [F7] Pickups  [F8] Ult  [F10] Debug",
            SCREEN_WIDTH - 575, SCREEN_HEIGHT - 22, 14, GRAY);
    }
}

static void DrawMainMenu(bool magnetAssist) {
    const char* title = "PHANTOM DASH";
    int titleW = MeasureText(title, 56);
    DrawText(title, (SCREEN_WIDTH - titleW) / 2 + 3, 68, 56, Fade(BLUE, 0.5f));
    DrawText(title, (SCREEN_WIDTH - titleW) / 2, 65, 56, Color{ 115, 225, 255, 255 });

    const char* sub = "DEEP SPACE BULLET-HELL BOSS ARENA";
    int subW = MeasureText(sub, 19);
    DrawText(sub, (SCREEN_WIDTH - subW) / 2, 128, 19, LIGHTGRAY);

    // 左卡片：操作與護盾系統
    int leftX = 160;
    int cardY = 175;
    int cardW = 460;
    int cardH = 242;
    DrawTechPanel(leftX, cardY, cardW, cardH, Fade(Color{ 12, 18, 34, 255 }, 0.84f), SKYBLUE);
    DrawText("FLIGHT & COMBAT SYSTEMS", leftX + 20, cardY + 16, 18, SKYBLUE);
    DrawLine(leftX + 20, cardY + 42, leftX + cardW - 20, cardY + 42, Fade(SKYBLUE, 0.35f));

    DrawText("[WASD]          Thruster Movement", leftX + 20, cardY + 56, 16, WHITE);
    DrawText("[Mouse / LMB]   Aim & Fire Energy Bolts", leftX + 20, cardY + 84, 16, WHITE);
    DrawText("[SPACE]         Phantom Dash (Invincible)", leftX + 20, cardY + 112, 16, YELLOW);
    DrawText("[1-Layer Shield] Absorbs 1 hit & blasts bullets", leftX + 20, cardY + 144, 15, Color{ 110, 235, 255, 255 });
    DrawText("[Field Drops]   Heal, Shield, Rapid & Twin Gun", leftX + 20, cardY + 172, 15, GREEN);
    DrawText("[ESC] Pause   |   [F10] Telemetry & Hitboxes", leftX + 20, cardY + 202, 15, LIGHTGRAY);

    // 右卡片：4 種戰術大招
    int rightX = 660;
    DrawTechPanel(rightX, cardY, cardW, cardH, Fade(Color{ 12, 18, 34, 255 }, 0.84f), GOLD);
    DrawText("TACTICAL ULTIMATES [HOLD SHIFT / 1-4]", rightX + 20, cardY + 16, 18, GOLD);
    DrawLine(rightX + 20, cardY + 42, rightX + cardW - 20, cardY + 42, Fade(GOLD, 0.35f));

    DrawText("[1 / UP]    CHRONO  - 75% Slow-Mo & Invuln", rightX + 20, cardY + 58, 15, SKYBLUE);
    DrawText("[2 / RIGHT] NOVA    - Screen-Wide Bullet Clear", rightX + 20, cardY + 88, 15, ORANGE);
    DrawText("[3 / DOWN]  RESTORE - Full HP/Shield + 4s Invuln", rightX + 20, cardY + 118, 15, GREEN);
    DrawText("[4 / LEFT]  LASER   - Piercing Plasma Beam", rightX + 20, cardY + 148, 15, MAGENTA);
    DrawText("Cast with [Right-Click] or [E] at 100% Energy", rightX + 20, cardY + 194, 15, WHITE);

    // 下方模式設定與開始卡片
    int botX = 290;
    int botY = 446;
    int botW = 700;
    int botH = 195;
    DrawTechPanel(botX, botY, botW, botH, Fade(Color{ 10, 15, 28, 255 }, 0.86f), Color{ 135, 225, 255, 255 });

    const char* assistText = magnetAssist
        ? "[M] Pickup Magnet Assist: ON (Easy Mode)"
        : "[M] Pickup Magnet Assist: OFF (Normal Mode)";
    int atW = MeasureText(assistText, 19);
    DrawText(assistText, (SCREEN_WIDTH - atW) / 2, botY + 24, 19, magnetAssist ? SKYBLUE : ORANGE);

    DrawLine(botX + 40, botY + 62, botX + botW - 40, botY + 62, Fade(WHITE, 0.2f));

    const char* startText = "PRESS [ENTER] TO LAUNCH BOSS BATTLE";
    int stW = MeasureText(startText, 25);
    DrawText(startText, (SCREEN_WIDTH - stW) / 2, botY + 86, 25, YELLOW);

    const char* sbText = "PRESS [TAB] TO ENTER DEMO SANDBOX";
    int sbW = MeasureText(sbText, 21);
    DrawText(sbText, (SCREEN_WIDTH - sbW) / 2, botY + 134, 21, GOLD);
}

static void DrawEndScreenCard(bool victory, int score, const ArenaManager& arena) {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(BLACK, 0.65f));

    int cw = 540;
    int ch = 290;
    int cx = (SCREEN_WIDTH - cw) / 2;
    int cy = (SCREEN_HEIGHT - ch) / 2;
    Color theme = victory ? GOLD : RED;

    DrawTechPanel(cx, cy, cw, ch, Fade(Color{ 12, 16, 30, 255 }, 0.94f), theme);

    const char* heading = victory ? "VICTORY - CORE DESTROYED" : "MISSION FAILED";
    int hw = MeasureText(heading, 32);
    DrawText(heading, (SCREEN_WIDTH - hw) / 2, cy + 26, 32, theme);

    DrawLine(cx + 35, cy + 74, cx + cw - 35, cy + 74, Fade(theme, 0.45f));

    int mins = static_cast<int>(arena.elapsedTime) / 60;
    int secs = static_cast<int>(arena.elapsedTime) % 60;
    DrawText(TextFormat("FINAL SCORE:      %d", score), cx + 95, cy + 98, 22, WHITE);
    DrawText(TextFormat("COMBAT TIME:      %02d:%02d", mins, secs), cx + 95, cy + 132, 22, SKYBLUE);
    DrawText(TextFormat("MINIONS CLEARED:  %d", arena.enemiesDefeated), cx + 95, cy + 166, 22, LIGHTGRAY);

    const char* prompt = "[ENTER / R] Play Again   |   [B] Back to Menu";
    int pw = MeasureText(prompt, 20);
    DrawText(prompt, (SCREEN_WIDTH - pw) / 2, cy + 230, 20, YELLOW);
}

// ============================================================
// 5. 主程式迴圈
// ============================================================
int main() {
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Phantom Dash - Deep Space Arena");
    SetTargetFPS(TARGET_FPS);
    SetExitKey(KEY_NULL);

    GameState state = GameState::MENU;
    bool magnetAssist = false;
    bool sandboxMode = false;
    bool godMode = false;
    bool showDebug = false;

    SpaceBackground spaceBg;
    InitSpaceBackground(spaceBg);

    Player player{};
    UltimateSystem ult{};
    std::vector<Bullet> bullets;
    std::vector<Enemy> enemies;
    std::vector<Pickup> pickups;
    std::vector<Particle> particles;
    ScreenShake shake{};
    ArenaManager arena{};
    int score = 0;

    ResetGame(player, ult, bullets, enemies, pickups, particles, shake, arena, score, sandboxMode, godMode);

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();

        // --- UPDATE ---
        if (state == GameState::MENU) {
            UpdateSpaceBackground(spaceBg, dt, false);
            if (IsKeyPressed(KEY_M)) {
                magnetAssist = !magnetAssist;
            }
            if (IsKeyPressed(KEY_ENTER)) {
                sandboxMode = false;
                ResetGame(player, ult, bullets, enemies, pickups, particles, shake, arena, score, sandboxMode, godMode);
                state = GameState::PLAYING;
            }
            else if (IsKeyPressed(KEY_TAB)) {
                sandboxMode = true;
                ResetGame(player, ult, bullets, enemies, pickups, particles, shake, arena, score, sandboxMode, godMode);
                state = GameState::PLAYING;
            }
        }
        else if (state == GameState::PLAYING) {
            if (IsKeyPressed(KEY_F10)) {
                showDebug = !showDebug;
            }

            if (IsKeyPressed(KEY_ESCAPE)) {
                state = GameState::PAUSED;
            }
            else if (arena.bossDying) {
                UpdateSpaceBackground(spaceBg, dt * 0.3f, true);
                UpdateParticles(particles, dt);

                arena.bossDeathTimer -= dt;
                arena.bossExplosionTick -= dt;
                if (arena.bossExplosionTick <= 0.0f) {
                    arena.bossExplosionTick = 0.22f;
                    Vector2 blastPos = {
                        BOSS_POS_X + static_cast<float>(GetRandomValue(-85, 85)),
                        BOSS_POS_Y + static_cast<float>(GetRandomValue(-70, 70))
                    };
                    Color blastCol = (GetRandomValue(0, 1) == 0) ? GOLD : ORANGE;
                    SpawnParticles(particles, blastPos, 28, 90.0f, 360.0f, 4.0f, 9.0f, 0.35f, 0.75f, blastCol);
                    SpawnParticles(particles, blastPos, 14, 60.0f, 240.0f, 3.0f, 6.5f, 0.25f, 0.55f, WHITE);
                    TriggerShake(shake, 8.5f, 0.22f);
                }

                if (arena.bossDeathTimer <= 0.0f) {
                    Enemy* boss = FindActiveBoss(enemies);
                    if (boss != nullptr) {
                        boss->active = false;
                        score += boss->scoreValue;
                    }
                    enemies.clear();

                    SpawnParticles(particles, { BOSS_POS_X, BOSS_POS_Y }, 110, 120.0f, 560.0f, 4.5f, 11.0f, 0.65f, 1.35f, GOLD);
                    SpawnParticles(particles, { BOSS_POS_X, BOSS_POS_Y }, 70, 90.0f, 420.0f, 4.0f, 9.5f, 0.55f, 1.15f, MAGENTA);
                    SpawnParticles(particles, { BOSS_POS_X, BOSS_POS_Y }, 45, 80.0f, 320.0f, 3.5f, 8.0f, 0.45f, 0.95f, WHITE);
                    TriggerShake(shake, 16.0f, 0.6f);

                    arena.bossDying = false;
                    if (!sandboxMode) {
                        state = GameState::WIN;
                    }
                }
            }
            else if (arena.playerDying) {
                UpdateSpaceBackground(spaceBg, dt * 0.25f, false);
                UpdateParticles(particles, dt);
                UpdateBullets(bullets, dt * 0.25f);
                UpdateEnemies(enemies, player.pos, bullets, dt * 0.25f);

                arena.playerDeathTimer -= dt;
                player.invulnTimer = arena.playerDeathTimer;

                if (arena.playerDeathTimer <= 0.75f && !arena.playerSecondBlastDone) {
                    arena.playerSecondBlastDone = true;
                    SpawnParticles(particles, player.pos, 95, 130.0f, 520.0f, 4.5f, 10.5f, 0.55f, 1.25f, SKYBLUE);
                    SpawnParticles(particles, player.pos, 55, 90.0f, 380.0f, 4.0f, 8.5f, 0.45f, 1.0f, ORANGE);
                    SpawnParticles(particles, player.pos, 35, 70.0f, 260.0f, 3.0f, 7.0f, 0.35f, 0.8f, WHITE);
                    TriggerShake(shake, 15.0f, 0.5f);
                }

                if (arena.playerDeathTimer <= 0.0f) {
                    arena.playerDying = false;
                    state = GameState::GAME_OVER;
                }
            }
            else {
                arena.elapsedTime += dt;

                if (IsKeyPressed(KEY_F2)) {
                    godMode = !godMode;
                }
                if (IsKeyPressed(KEY_F7)) {
                    SpawnAllPickupsForTest(pickups, player.pos);
                }
                if (IsKeyPressed(KEY_F8)) {
                    RefillUltimateForTest(ult);
                    player.ultInvulnTimer = 0.0f;
                }

                if (sandboxMode) {
                    if (IsKeyPressed(KEY_F1)) {
                        SpawnEnemyAtEdge(enemies, EnemyType::CHASER);
                    }
                    if (IsKeyPressed(KEY_F3)) {
                        SpawnEnemyAtEdge(enemies, EnemyType::SNIPER);
                    }
                    if (IsKeyPressed(KEY_F4) && CountActiveGuards(enemies) < GUARD_MAX_ACTIVE) {
                        SpawnBossGuard(enemies);
                    }
                    if (IsKeyPressed(KEY_F5)) {
                        Enemy* boss = FindActiveBoss(enemies);
                        if (boss == nullptr) {
                            SpawnBoss(enemies);
                            arena.phase2Announced = false;
                        }
                        else if (boss->hp > boss->maxHp / 2) {
                            boss->hp = boss->maxHp / 2;
                        }
                    }
                    if (IsKeyPressed(KEY_F6)) {
                        player.hp = player.maxHp;
                        player.shieldLayers = player.maxShieldLayers;
                    }
                    if (IsKeyPressed(KEY_F9)) {
                        enemies.clear();
                        bullets.clear();
                        particles.clear();
                        arena.phase2Announced = false;
                        arena.bossShockwaveActive = false;
                    }
                }
                else {
                    if (IsKeyPressed(KEY_F5)) {
                        Enemy* boss = FindActiveBoss(enemies);
                        if (boss != nullptr && boss->hp > boss->maxHp / 2) {
                            boss->hp = boss->maxHp / 2;
                        }
                    }
                    if (IsKeyPressed(KEY_F6) && CountActiveGuards(enemies) < GUARD_MAX_ACTIVE) {
                        SpawnBossGuard(enemies);
                    }
                }

                UpdateUltimateWheelInput(ult);
                bool wheelOpen = IsUltimateWheelOpen(ult);

                float simScale = wheelOpen ? ULT_WHEEL_TIME_SCALE : 1.0f;
                float chronoScale = GetUltimateTimeScale(ult);
                float totalSlow = simScale * chronoScale;

                float playerMoveDt = dt * simScale;
                float skillCdDt = dt * totalSlow;
                float playerRealDt = dt * simScale;
                float bulletDt = dt * totalSlow;
                float enemyDt = dt * totalSlow;
                float pickupDt = dt * simScale;
                float ultActiveDt = dt * simScale;
                float arenaDt = dt * totalSlow;

                const Enemy* bossPtr = FindActiveBoss(enemies);
                bool bossPhase2 = (bossPtr != nullptr && bossPtr->bossPhase == 2);
                UpdateSpaceBackground(spaceBg, dt * totalSlow, bossPhase2);

                bool allowShooting = !wheelOpen && !IsUltimateChannelingLaser(ult);
                bool allowUltCast = !wheelOpen;
                bool ultReady = IsUltimateReady(ult);
                Color ultColor = GetSelectedUltimateColor(ult);

                bool wasDashing = player.isDashing;
                UpdatePlayer(player, bullets, playerMoveDt, skillCdDt, playerRealDt,
                    allowShooting, ultReady, ultColor);

                if (!wasDashing && player.isDashing) {
                    SpawnParticles(particles, player.pos, 14, 90.0f, 250.0f, 2.2f, 4.5f, 0.18f, 0.38f, SKYBLUE);
                }

                std::vector<bool> enemyAliveBeforeUlt(enemies.size(), false);
                for (size_t i = 0; i < enemies.size(); ++i) {
                    enemyAliveBeforeUlt[i] = enemies[i].active;
                }

                bool wasUltActive = IsUltimateActive(ult);
                bool wasNovaActive = ult.novaActive;
                UpdateUltimate(ult, player, bullets, enemies, pickups, score, ultActiveDt, skillCdDt, allowUltCast);

                if ((!wasUltActive && IsUltimateActive(ult)) || (!wasNovaActive && ult.novaActive)) {
                    TriggerShake(shake, 6.5f, 0.22f);
                    SpawnParticles(particles, player.pos, 24, 110.0f, 320.0f, 3.0f, 5.8f, 0.28f, 0.56f, ultColor);
                }
                if (IsUltimateChannelingLaser(ult)) {
                    TriggerShake(shake, 1.5f, 0.08f);
                }

                for (size_t i = 0; i < enemies.size(); ++i) {
                    if (enemyAliveBeforeUlt[i] && !enemies[i].active && enemies[i].type != EnemyType::BOSS) {
                        ++arena.enemiesDefeated;
                        SpawnEnemyDeathParticles(particles, shake, enemies[i]);
                    }
                }

                UpdateBullets(bullets, bulletDt);
                UpdateEnemies(enemies, player.pos, bullets, enemyDt);

                int activePickupsBefore = 0;
                for (const auto& p : pickups) {
                    if (p.active && p.lifeTimer > pickupDt) ++activePickupsBefore;
                }
                UpdatePickups(pickups, player, pickupDt, magnetAssist);
                if (static_cast<int>(pickups.size()) < activePickupsBefore) {
                    SpawnParticles(particles, player.pos, 14, 80.0f, 230.0f, 2.5f, 4.8f, 0.22f, 0.44f, GOLD);
                }

                UpdateArena(arena, enemies, pickups, particles, shake, sandboxMode, arenaDt);

                Enemy* activeBoss = FindActiveBoss(enemies);
                if (activeBoss != nullptr && activeBoss->phase2ShockwavePending) {
                    activeBoss->phase2ShockwavePending = false;
                    arena.bossShockwaveActive = true;
                    arena.bossShockwaveRadius = BOSS_RADIUS;
                    arena.bossShockwaveHitPlayer = false;
                    TriggerShake(shake, 11.0f, 0.38f);
                    SpawnParticles(particles, activeBoss->pos, 60, 160.0f, 480.0f, 4.0f, 8.5f, 0.45f, 0.85f, GOLD);
                }
                if (arena.bossShockwaveActive) {
                    arena.bossShockwaveRadius += 1550.0f * dt * totalSlow;
                    if (!arena.bossShockwaveHitPlayer) {
                        float dx = player.pos.x - BOSS_POS_X;
                        float dy = player.pos.y - BOSS_POS_Y;
                        if (dx * dx + dy * dy <= arena.bossShockwaveRadius * arena.bossShockwaveRadius) {
                            arena.bossShockwaveHitPlayer = true;
                            if (!godMode && player.shieldLayers > 0) {
                                player.shieldLayers = 0;
                                player.invulnTimer = PLAYER_SHIELD_BREAK_INVULN;
                                player.shieldBreakWaveTimer = PLAYER_SHIELD_BREAK_WAVE_TIME;
                                player.shieldBreakOrigin = player.pos;
                                TriggerShieldBreakBlast(player.pos, bullets, enemies, particles, shake);
                            }
                        }
                    }
                    if (arena.bossShockwaveRadius > 1550.0f) {
                        arena.bossShockwaveActive = false;
                    }
                }

                // 碰撞判定：玩家子彈 vs 敵人
                bool mergedShield = HasMergedGuardShield(enemies);
                for (auto& b : bullets) {
                    if (!b.active || !b.fromPlayer) continue;

                    if (mergedShield && TryBlockWithMergedShield(enemies, b.pos, b.damage)) {
                        b.active = false;
                        SpawnParticles(particles, b.pos, 8, 80.0f, 230.0f, 2.2f, 4.2f, 0.16f, 0.32f, GOLD);
                        mergedShield = HasMergedGuardShield(enemies);
                        continue;
                    }

                    for (auto& e : enemies) {
                        if (!e.active) continue;

                        if (!mergedShield && e.type == EnemyType::SHIELDED_GUARD && e.shieldHp > 0) {
                            if (TryBlockWithShield(e, b.pos, b.damage)) {
                                b.active = false;
                                SpawnParticles(particles, b.pos, 7, 70.0f, 210.0f, 2.0f, 3.8f, 0.14f, 0.30f, SKYBLUE);
                                break;
                            }
                        }

                        if (CheckCollisionCircles(b.pos, b.radius, e.pos, e.radius)) {
                            b.active = false;
                            if (IsEnemyInvulnerable(e)) {
                                SpawnParticles(particles, b.pos, 6, 80.0f, 220.0f, 2.0f, 4.0f, 0.14f, 0.28f, GOLD);
                                break;
                            }

                            e.hp -= b.damage;
                            e.hitFlashTimer = 0.08f;
                            AddUltimateEnergy(ult, ULT_ENERGY_ON_HIT);
                            SpawnParticles(particles, b.pos, 5, 60.0f, 180.0f, 2.0f, 3.6f, 0.14f, 0.26f, b.color);

                            if (e.hp <= 0) {
                                if (e.type == EnemyType::BOSS) {
                                    e.hp = 0;
                                }
                                else {
                                    e.active = false;
                                    score += e.scoreValue;
                                    ++arena.enemiesDefeated;
                                    SpawnEnemyDeathParticles(particles, shake, e);
                                    AddUltimateEnergy(ult, ULT_ENERGY_ON_KILL);
                                    MaybeSpawnEnemyDrop(pickups, e.pos, e.type == EnemyType::SHIELDED_GUARD);
                                    mergedShield = HasMergedGuardShield(enemies);
                                }
                            }
                            break;
                        }
                    }
                }

                Enemy* boss = FindActiveBoss(enemies);
                if (boss != nullptr && boss->hp <= 0 && !arena.bossDying) {
                    arena.bossDying = true;
                    arena.bossDeathTimer = 2.4f;
                    arena.bossExplosionTick = 0.0f;
                    arena.bossShockwaveActive = false;
                    ClearFrozenVisualEffects(ult, player);

                    for (const auto& b : bullets) {
                        if (b.active) {
                            SpawnParticles(particles, b.pos, 3, 40.0f, 130.0f, 2.0f, 3.8f, 0.2f, 0.42f, b.color);
                        }
                    }
                    bullets.clear();

                    for (auto& e : enemies) {
                        if (e.active && e.type != EnemyType::BOSS) {
                            SpawnEnemyDeathParticles(particles, shake, e);
                            e.active = false;
                        }
                    }
                }

                // 碰撞判定：敵人子彈 vs 玩家
                if (!arena.bossDying && !godMode && !IsPlayerInvincible(player)) {
                    for (auto& b : bullets) {
                        if (!b.active || b.fromPlayer) continue;
                        if (CheckCollisionCircles(b.pos, b.radius, player.pos, player.radius)) {
                            b.active = false;
                            if (DamagePlayer(player, b.damage)) {
                                TriggerShieldBreakBlast(player.pos, bullets, enemies, particles, shake);
                            }
                            else {
                                SpawnParticles(particles, player.pos, 16, 90.0f, 260.0f, 2.5f, 5.2f, 0.22f, 0.45f, RED);
                                TriggerShake(shake, 6.0f, 0.20f);
                            }
                            break;
                        }
                    }
                }

                // 碰撞判定：敵人本體 vs 玩家
                if (!arena.bossDying) {
                    for (auto& e : enemies) {
                        if (!e.active) continue;
                        if (CheckCollisionCircles(player.pos, player.radius, e.pos, e.radius)) {
                            if (!player.isDashing) {
                                if (godMode) {
                                    if (e.type == EnemyType::CHASER) {
                                        ApplyEnemyKnockback(e, player.pos);
                                    }
                                }
                                else if (!IsPlayerInvincible(player)) {
                                    bool shieldBroke = DamagePlayer(player, e.contactDamage);
                                    if (shieldBroke) {
                                        TriggerShieldBreakBlast(player.pos, bullets, enemies, particles, shake);
                                    }
                                    else {
                                        SpawnParticles(particles, player.pos, 14, 90.0f, 250.0f, 2.5f, 4.8f, 0.20f, 0.42f, RED);
                                        TriggerShake(shake, 5.5f, 0.18f);
                                        if (e.type == EnemyType::CHASER) {
                                            ApplyEnemyKnockback(e, player.pos);
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                UpdateParticles(particles, dt * totalSlow);

                if (player.hp <= 0 && !arena.playerDying) {
                    arena.playerDying = true;
                    arena.playerDeathTimer = 1.55f;
                    arena.playerSecondBlastDone = false;
                    ClearFrozenVisualEffects(ult, player);

                    SpawnParticles(particles, player.pos, 40, 80.0f, 300.0f, 3.0f, 7.0f, 0.35f, 0.75f, ORANGE);
                    SpawnParticles(particles, player.pos, 25, 60.0f, 220.0f, 2.5f, 5.5f, 0.25f, 0.6f, WHITE);
                    TriggerShake(shake, 9.5f, 0.32f);
                }
            }
        }
        else if (state == GameState::PAUSED) {
            if (IsKeyPressed(KEY_M)) {
                magnetAssist = !magnetAssist;
            }
            else if (IsKeyPressed(KEY_ESCAPE)) {
                state = GameState::PLAYING;
            }
            else if (IsKeyPressed(KEY_R)) {
                ResetGame(player, ult, bullets, enemies, pickups, particles, shake, arena, score, sandboxMode, godMode);
                state = GameState::PLAYING;
            }
            else if (IsKeyPressed(KEY_B)) {
                state = GameState::MENU;
            }
        }
        else if (state == GameState::GAME_OVER || state == GameState::WIN) {
            UpdateSpaceBackground(spaceBg, dt * 0.35f, false);
            UpdateParticles(particles, dt * 0.6f);
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_R)) {
                ResetGame(player, ult, bullets, enemies, pickups, particles, shake, arena, score, sandboxMode, godMode);
                state = GameState::PLAYING;
            }
            else if (IsKeyPressed(KEY_B)) {
                state = GameState::MENU;
            }
        }

        Vector2 shakeOffset = (state == GameState::PLAYING || state == GameState::GAME_OVER || state == GameState::WIN)
            ? UpdateAndGetShakeOffset(shake, dt)
            : Vector2{ 0.0f, 0.0f };

        Camera2D camera{};
        camera.offset = shakeOffset;
        camera.target = { 0.0f, 0.0f };
        camera.rotation = 0.0f;
        camera.zoom = 1.0f;

        // --- DRAW ---
        BeginDrawing();
        DrawSpaceBackground(spaceBg);

        if (state == GameState::MENU) {
            DrawMainMenu(magnetAssist);
        }
        else {
            DrawUltimateBackdrop(ult);

            bool hidePlayer = (state == GameState::GAME_OVER) || (arena.playerDying && arena.playerSecondBlastDone);

            BeginMode2D(camera);
            DrawPickups(pickups);
            DrawEnemies(enemies);
            DrawBullets(bullets);
            DrawParticles(particles);

            if (arena.bossShockwaveActive) {
                DrawCircleLines(static_cast<int>(BOSS_POS_X), static_cast<int>(BOSS_POS_Y),
                    arena.bossShockwaveRadius, RED);
                DrawCircleLines(static_cast<int>(BOSS_POS_X), static_cast<int>(BOSS_POS_Y),
                    arena.bossShockwaveRadius - 6.0f, GOLD);
                DrawCircleLines(static_cast<int>(BOSS_POS_X), static_cast<int>(BOSS_POS_Y),
                    arena.bossShockwaveRadius - 12.0f, WHITE);
            }

            if (!hidePlayer) {
                if (state != GameState::WIN) {
                    DrawUltimateEffects(ult, player);
                }
                DrawPlayer(player);
            }

            if (godMode && !hidePlayer) {
                float pulse = 2.0f * std::sin(static_cast<float>(GetTime()) * 10.0f);
                DrawCircleLines(static_cast<int>(player.pos.x), static_cast<int>(player.pos.y),
                    player.radius + 14.0f + pulse, GOLD);
            }

            if (showDebug) {
                DrawDebugHitboxes(player, hidePlayer, bullets, enemies, pickups);
            }
            EndMode2D();

            DrawHUD(player, arena, enemies, score, magnetAssist, sandboxMode, godMode, showDebug);
            DrawUltimateHUD(ult);
            DrawUltimateWheel(ult);

            if (showDebug) {
                DrawDebugTelemetryPanel(bullets, enemies, particles, godMode);
            }

            DrawSciFiCrosshair(GetMousePosition(), IsUltimateReady(ult));

            if (state == GameState::PAUSED) {
                DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(BLACK, 0.58f));
                int pw = 480;
                int ph = 205;
                int px = (SCREEN_WIDTH - pw) / 2;
                int py = (SCREEN_HEIGHT - ph) / 2;
                DrawTechPanel(px, py, pw, ph, Fade(Color{ 12, 16, 30, 255 }, 0.92f), SKYBLUE);

                int titleW = MeasureText("SYSTEM PAUSED", 36);
                DrawText("SYSTEM PAUSED", (SCREEN_WIDTH - titleW) / 2, py + 24, 36, WHITE);

                const char* pauseAssist = magnetAssist
                    ? "[M] Pickup Magnet Assist: ON (Easy)"
                    : "[M] Pickup Magnet Assist: OFF (Normal)";
                int paW = MeasureText(pauseAssist, 19);
                DrawText(pauseAssist, (SCREEN_WIDTH - paW) / 2, py + 86, 19, magnetAssist ? SKYBLUE : ORANGE);

                const char* navText = "[ESC] Resume  |  [R] Restart  |  [B] Menu";
                int nvW = MeasureText(navText, 19);
                DrawText(navText, (SCREEN_WIDTH - nvW) / 2, py + 142, 19, YELLOW);
            }
            else if (state == GameState::GAME_OVER) {
                DrawEndScreenCard(false, score, arena);
            }
            else if (state == GameState::WIN) {
                DrawEndScreenCard(true, score, arena);
            }
        }

        EndDrawing();
    }

    CloseWindow();
    return 0;
}