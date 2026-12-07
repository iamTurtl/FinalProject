#include "raylib.h"
#include "config.h"
#include "bullet.h"
#include "player.h"
#include "enemy.h"
#include "pickup.h"
#include "ultimate.h"
#include <vector>
#include <cmath>

struct ArenaManager {
    float summonTimer;
    bool phase2Announced;
    int nextBossDropHp;
    float bannerTimer;
    const char* bannerText;
    Color bannerColor;
};

static void ResetGame(Player& player, UltimateSystem& ult, std::vector<Bullet>& bullets,
    std::vector<Enemy>& enemies, std::vector<Pickup>& pickups,
    ArenaManager& arena, int& score, bool sandboxMode, bool& godMode) {
    InitPlayer(player);
    InitUltimate(ult);
    bullets.clear();
    enemies.clear();
    pickups.clear();
    score = 0;
    godMode = false;

    arena.summonTimer = 2.8f;
    arena.phase2Announced = false;
    arena.nextBossDropHp = BOSS_MAX_HP - BOSS_DROP_HP_STEP;

    if (sandboxMode) {
        RefillUltimateForTest(ult);
        arena.bannerTimer = 2.6f;
        arena.bannerText = "DEMO SANDBOX - USE F1~F9 TO SHOWCASE";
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
    std::vector<Enemy>& enemies) {
    const float rSq = PLAYER_SHIELD_BREAK_RADIUS * PLAYER_SHIELD_BREAK_RADIUS;

    // 1. 清除小範圍內的敵方子彈
    for (auto& b : bullets) {
        if (!b.active || b.fromPlayer) continue;
        float dx = b.pos.x - origin.x;
        float dy = b.pos.y - origin.y;
        if (dx * dx + dy * dy <= rSq) {
            b.active = false;
        }
    }

    // 2. 彈開周圍敵人（Chaser 與 Sniper）
    for (auto& e : enemies) {
        if (!e.active) continue;
        float dx = e.pos.x - origin.x;
        float dy = e.pos.y - origin.y;
        float dist = std::sqrt(dx * dx + dy * dy);
        if (dist <= PLAYER_SHIELD_BREAK_RADIUS + e.radius) {
            ApplyEnemyKnockback(e, origin, PLAYER_SHIELD_BREAK_KNOCKBACK, PLAYER_SHIELD_BREAK_KNOCK_TIME);
        }
    }
}

static void UpdateArena(ArenaManager& arena, std::vector<Enemy>& enemies,
    std::vector<Pickup>& pickups, GameState& state,
    bool sandboxMode, float dt) {
    if (arena.bannerTimer > 0.0f) {
        arena.bannerTimer -= dt;
    }

    if (sandboxMode) {
        const Enemy* boss = FindActiveBoss(enemies);
        if (boss != nullptr && boss->bossPhase == 2 && !arena.phase2Announced) {
            arena.phase2Announced = true;
            arena.bannerText = "BOSS PHASE 2: OVERDRIVE!";
            arena.bannerColor = RED;
            arena.bannerTimer = 2.2f;
        }
        return;
    }

    const Enemy* boss = FindActiveBoss(enemies);
    if (boss == nullptr) {
        state = GameState::WIN;
        return;
    }

    while (boss->hp <= arena.nextBossDropHp && arena.nextBossDropHp > 0) {
        Vector2 dropPos = {
            BOSS_POS_X + static_cast<float>(GetRandomValue(-200, 200)),
            BOSS_POS_Y + BOSS_RADIUS + 70.0f
        };
        SpawnRandomPickup(pickups, dropPos);
        arena.nextBossDropHp -= BOSS_DROP_HP_STEP;
    }

    float hpRatio = static_cast<float>(boss->hp) / static_cast<float>(boss->maxHp);
    if (boss->bossPhase == 2 && !arena.phase2Announced) {
        arena.phase2Announced = true;
        arena.bannerText = "BOSS PHASE 2: OVERDRIVE!";
        arena.bannerColor = RED;
        arena.bannerTimer = 2.5f;
        arena.summonTimer = 1.5f;
    }

    arena.summonTimer -= dt;
    if (arena.summonTimer <= 0.0f) {
        if (CountActiveMinions(enemies) < 5) {
            bool canSpawnGuard = (CountActiveGuards(enemies) < GUARD_MAX_ACTIVE);

            if (hpRatio > 0.75f) {
                int roll = GetRandomValue(0, 99);
                SpawnEnemyAtEdge(enemies, (roll < 70) ? EnemyType::CHASER : EnemyType::SNIPER);
                arena.summonTimer = 3.2f;
            }
            else if (hpRatio > 0.50f) {
                int roll = GetRandomValue(0, 99);
                if (roll < 40) SpawnEnemyAtEdge(enemies, EnemyType::CHASER);
                else if (roll < 70 || !canSpawnGuard) SpawnEnemyAtEdge(enemies, EnemyType::SNIPER);
                else SpawnBossGuard(enemies);
                arena.summonTimer = 2.8f;
            }
            else {
                int roll = GetRandomValue(0, 99);
                if (roll < 30) SpawnEnemyAtEdge(enemies, EnemyType::CHASER);
                else if (roll < 65 || !canSpawnGuard) SpawnEnemyAtEdge(enemies, EnemyType::SNIPER);
                else SpawnBossGuard(enemies);
                arena.summonTimer = 2.3f;
            }
        }
        else {
            arena.summonTimer = 1.2f;
        }
    }
}

static void DrawBackgroundGrid() {
    ClearBackground(Color{ 18, 22, 32, 255 });
    Color gridColor = Color{ 30, 36, 52, 255 };
    for (int x = 0; x < SCREEN_WIDTH; x += 64) {
        DrawLine(x, 0, x, SCREEN_HEIGHT, gridColor);
    }
    for (int y = 0; y < SCREEN_HEIGHT; y += 64) {
        DrawLine(0, y, SCREEN_WIDTH, y, gridColor);
    }
}

static void DrawHUD(const Player& player, const ArenaManager& arena,
    const std::vector<Enemy>& enemies, int score,
    bool magnetAssist, bool sandboxMode, bool godMode) {
    // 血條
    DrawRectangle(20, 20, 220, 20, DARKGRAY);
    float hpRatio = static_cast<float>(player.hp) / static_cast<float>(player.maxHp);
    DrawRectangle(20, 20, static_cast<int>(220 * hpRatio), 20, GREEN);
    DrawRectangleLines(20, 20, 220, 20, WHITE);
    DrawText(TextFormat("HP %d/%d", player.hp, player.maxHp), 28, 23, 15, BLACK);

    // 1 層護盾狀態條
    DrawRectangle(20, 48, 220, 16, DARKGRAY);
    if (player.shieldLayers > 0) {
        DrawRectangle(20, 48, 220, 16, Color{ 90, 225, 255, 255 });
    }
    DrawRectangleLines(20, 48, 220, 16, WHITE);
    DrawText(player.shieldLayers > 0 ? "SHIELD LAYER: 1/1 [ACTIVE]" : "SHIELD LAYER: 0/1 [BROKEN]",
        28, 50, 12, player.shieldLayers > 0 ? BLACK : LIGHTGRAY);

    // Dash 冷卻條
    float dashReady = 1.0f - (player.dashCooldownTimer / DASH_COOLDOWN);
    if (dashReady < 0.0f) dashReady = 0.0f;
    if (dashReady > 1.0f) dashReady = 1.0f;
    DrawRectangle(20, 72, 220, 14, DARKGRAY);
    DrawRectangle(20, 72, static_cast<int>(220 * dashReady), 14, (dashReady >= 1.0f) ? YELLOW : ORANGE);
    DrawRectangleLines(20, 72, 220, 14, WHITE);
    DrawText((dashReady >= 1.0f) ? "DASH READY [SPACE]" : "DASH RECHARGING...", 28, 73, 12, BLACK);

    // 限時道具 Buff 狀態條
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

    // 右上角分數、模式與無敵標籤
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

    // Boss 頂部大血條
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

    // 階段切換橫幅
    if (arena.bannerTimer > 0.0f && arena.bannerText != nullptr) {
        int fontSize = 34;
        int textW = MeasureText(arena.bannerText, fontSize);
        DrawText(arena.bannerText, (SCREEN_WIDTH - textW) / 2, 250, fontSize, Fade(arena.bannerColor, 0.92f));
    }

    // 展示快捷鍵清單
    if (sandboxMode) {
        int panelX = 16;
        int panelY = SCREEN_HEIGHT - 205;
        DrawRectangle(panelX, panelY, 278, 190, Fade(BLACK, 0.65f));
        DrawRectangleLines(panelX, panelY, 278, 190, Fade(GOLD, 0.7f));
        DrawText("SANDBOX SHOWCASE KEYS", panelX + 10, panelY + 8, 14, GOLD);
        DrawText("[F1] Spawn Chaser", panelX + 10, panelY + 30, 13, LIGHTGRAY);
        DrawText("[F2] Toggle God Mode (Invincible)", panelX + 10, panelY + 48, 13, godMode ? GOLD : YELLOW);
        DrawText("[F3] Spawn Sniper", panelX + 10, panelY + 66, 13, LIGHTGRAY);
        DrawText("[F4] Spawn Shielded Guard", panelX + 10, panelY + 84, 13, LIGHTGRAY);
        DrawText("[F5] Spawn Boss / Boss Phase 2", panelX + 10, panelY + 102, 13, LIGHTGRAY);
        DrawText("[F6] Full HP & 1-Layer Shield", panelX + 10, panelY + 120, 13, SKYBLUE);
        DrawText("[F7] Spawn All 4 Pickups", panelX + 10, panelY + 138, 13, LIGHTGRAY);
        DrawText("[F8] Instant Full Ult Energy", panelX + 10, panelY + 156, 13, GOLD);
        DrawText("[F9] Clear All Enemies & Bullets", panelX + 10, panelY + 172, 13, RED);
    }
    else {
        DrawText("[F2] God Mode  [F5] Phase2  [F6] Guard  [F7] Pickups  [F8] Full Ult",
            SCREEN_WIDTH - 515, SCREEN_HEIGHT - 22, 14, GRAY);
    }
}

int main() {
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Bullet Hell - Boss Arena");
    SetTargetFPS(TARGET_FPS);
    SetExitKey(KEY_NULL);

    GameState state = GameState::MENU;
    bool magnetAssist = false;
    bool sandboxMode = false;
    bool godMode = false;

    Player player;
    UltimateSystem ult;
    std::vector<Bullet> bullets;
    std::vector<Enemy> enemies;
    std::vector<Pickup> pickups;
    ArenaManager arena{};
    int score = 0;

    ResetGame(player, ult, bullets, enemies, pickups, arena, score, sandboxMode, godMode);

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();

        // --- UPDATE ---
        if (state == GameState::MENU) {
            if (IsKeyPressed(KEY_M)) {
                magnetAssist = !magnetAssist;
            }
            if (IsKeyPressed(KEY_ENTER)) {
                sandboxMode = false;
                ResetGame(player, ult, bullets, enemies, pickups, arena, score, sandboxMode, godMode);
                state = GameState::PLAYING;
            }
            else if (IsKeyPressed(KEY_TAB)) {
                sandboxMode = true;
                ResetGame(player, ult, bullets, enemies, pickups, arena, score, sandboxMode, godMode);
                state = GameState::PLAYING;
            }
        }
        else if (state == GameState::PLAYING) {
            if (IsKeyPressed(KEY_ESCAPE)) {
                state = GameState::PAUSED;
            }
            else {
                // 通用展示快捷鍵
                if (IsKeyPressed(KEY_F2)) {
                    godMode = !godMode;
                }
                if (IsKeyPressed(KEY_F7)) {
                    SpawnAllPickupsForTest(pickups, player.pos);
                }
                if (IsKeyPressed(KEY_F8)) {
                    RefillUltimateForTest(ult);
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
                        arena.phase2Announced = false;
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

                // Shift 輪盤與時間流速計算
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

                bool allowShooting = !wheelOpen && !IsUltimateChannelingLaser(ult);
                bool allowUltCast = !wheelOpen;

                UpdatePlayer(player, bullets, playerMoveDt, skillCdDt, playerRealDt, allowShooting);
                UpdateUltimate(ult, player, bullets, enemies, pickups, score, ultActiveDt, skillCdDt, allowUltCast);
                UpdateBullets(bullets, bulletDt);
                UpdateEnemies(enemies, player.pos, bullets, enemyDt);
                UpdatePickups(pickups, player, pickupDt, magnetAssist);
                UpdateArena(arena, enemies, pickups, state, sandboxMode, arenaDt);

                // 碰撞判定：玩家子彈 vs 敵人
                for (auto& b : bullets) {
                    if (!b.active || !b.fromPlayer) continue;
                    for (auto& e : enemies) {
                        if (!e.active) continue;

                        if (e.type == EnemyType::SHIELDED_GUARD && e.shieldHp > 0) {
                            if (CheckCollisionCircles(b.pos, b.radius, e.pos, e.radius + 11.0f) &&
                                TryBlockWithShield(e, b.pos, b.damage)) {
                                b.active = false;
                                break;
                            }
                        }

                        if (CheckCollisionCircles(b.pos, b.radius, e.pos, e.radius)) {
                            b.active = false;
                            e.hp -= b.damage;
                            e.hitFlashTimer = 0.08f;
                            AddUltimateEnergy(ult, ULT_ENERGY_ON_HIT);

                            if (e.hp <= 0) {
                                e.active = false;
                                score += e.scoreValue;
                                if (e.type != EnemyType::BOSS) {
                                    AddUltimateEnergy(ult, ULT_ENERGY_ON_KILL);
                                    MaybeSpawnEnemyDrop(pickups, e.pos, e.type == EnemyType::SHIELDED_GUARD);
                                }
                            }
                            break;
                        }
                    }
                }

                // 碰撞判定：敵人子彈 vs 玩家（God Mode / Dash / 無敵期間直接穿透不吃彈）
                if (!godMode && !IsPlayerInvincible(player)) {
                    for (auto& b : bullets) {
                        if (!b.active || b.fromPlayer) continue;
                        if (CheckCollisionCircles(b.pos, b.radius, player.pos, player.radius)) {
                            b.active = false;
                            if (DamagePlayer(player, b.damage)) {
                                TriggerShieldBreakBlast(player.pos, bullets, enemies);
                            }
                            break;
                        }
                    }
                }

                // 碰撞判定：敵人本體 vs 玩家
                for (auto& e : enemies) {
                    if (!e.active) continue;
                    if (CheckCollisionCircles(player.pos, player.radius, e.pos, e.radius)) {
                        if (!player.isDashing) {
                            if (godMode) {
                                if (e.type == EnemyType::CHASER) {
                                    ApplyEnemyKnockback(e, player.pos);
                                }
                            }
                            else {
                                bool shieldBroke = DamagePlayer(player, e.contactDamage);
                                if (shieldBroke) {
                                    TriggerShieldBreakBlast(player.pos, bullets, enemies);
                                }
                                else if (e.type == EnemyType::CHASER) {
                                    ApplyEnemyKnockback(e, player.pos);
                                }
                            }
                        }
                    }
                }

                if (player.hp <= 0) {
                    state = GameState::GAME_OVER;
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
                ResetGame(player, ult, bullets, enemies, pickups, arena, score, sandboxMode, godMode);
                state = GameState::PLAYING;
            }
            else if (IsKeyPressed(KEY_B)) {
                state = GameState::MENU;
            }
        }
        else if (state == GameState::GAME_OVER || state == GameState::WIN) {
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_R)) {
                ResetGame(player, ult, bullets, enemies, pickups, arena, score, sandboxMode, godMode);
                state = GameState::PLAYING;
            }
            else if (IsKeyPressed(KEY_B)) {
                state = GameState::MENU;
            }
        }

        // --- DRAW ---
        BeginDrawing();
        DrawBackgroundGrid();

        if (state == GameState::MENU) {
            DrawText("BULLET HELL - BOSS ARENA", 375, 165, 42, SKYBLUE);
            DrawText("WASD: Move  |  LMB: Shoot  |  SPACE: Phantom Dash  |  ESC: Pause", 265, 245, 20, LIGHTGRAY);
            DrawText("Hold [SHIFT] Wheel or [1-4]: Switch Ultimate  |  [RMB / E]: Cast", 275, 280, 20, GOLD);
            DrawText("1-Layer Shield breaks into Bullet-Clear & Knockback Blast!", 320, 315, 20, Color{ 95, 225, 255, 255 });

            const char* assistText = magnetAssist
                ? "[M] Pickup Magnet Assist: ON (Easy Mode)"
                : "[M] Pickup Magnet Assist: OFF (Normal Mode)";
            int atW = MeasureText(assistText, 21);
            DrawText(assistText, (SCREEN_WIDTH - atW) / 2, 370, 21, magnetAssist ? SKYBLUE : ORANGE);

            DrawText("Press [ENTER] to Start Boss Battle", 415, 435, 26, YELLOW);
            DrawText("Press [TAB] to Enter Demo Sandbox", 425, 480, 24, GOLD);
        }
        else {
            DrawUltimateBackdrop(ult);
            DrawPickups(pickups);
            DrawEnemies(enemies);
            DrawBullets(bullets);
            DrawUltimateEffects(ult, player);
            DrawPlayer(player);

            // God Mode 角色金色無敵外環
            if (godMode) {
                float pulse = 2.0f * std::sin(static_cast<float>(GetTime()) * 10.0f);
                DrawCircleLines(static_cast<int>(player.pos.x), static_cast<int>(player.pos.y),
                    player.radius + 11.0f + pulse, GOLD);
            }

            DrawHUD(player, arena, enemies, score, magnetAssist, sandboxMode, godMode);
            DrawUltimateHUD(ult);
            DrawUltimateWheel(ult);

            Vector2 m = GetMousePosition();
            DrawCircleLines(static_cast<int>(m.x), static_cast<int>(m.y), 8.0f, YELLOW);

            if (state == GameState::PAUSED) {
                DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(BLACK, 0.55f));
                DrawText("PAUSED", 555, 255, 44, WHITE);
                const char* pauseAssist = magnetAssist
                    ? "[M] Pickup Magnet Assist: ON (Easy)"
                    : "[M] Pickup Magnet Assist: OFF (Normal)";
                int paW = MeasureText(pauseAssist, 20);
                DrawText(pauseAssist, (SCREEN_WIDTH - paW) / 2, 325, 20, magnetAssist ? SKYBLUE : ORANGE);
                DrawText("[ESC] Resume  |  [R] Restart  |  [B] Back to Menu", 390, 375, 22, LIGHTGRAY);
            }
            else if (state == GameState::GAME_OVER) {
                DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(BLACK, 0.65f));
                DrawText("GAME OVER", 500, 255, 50, RED);
                DrawText(TextFormat("FINAL SCORE: %d", score), 520, 330, 28, WHITE);
                DrawText("[ENTER / R] Retry  |  [B] Back to Menu", 410, 395, 24, YELLOW);
            }
            else if (state == GameState::WIN) {
                DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(BLACK, 0.65f));
                DrawText("VICTORY!", 530, 250, 52, GOLD);
                DrawText(TextFormat("FINAL SCORE: %d", score), 520, 325, 28, WHITE);
                DrawText("[ENTER / R] Play Again  |  [B] Back to Menu", 390, 390, 24, YELLOW);
            }
        }

        EndDrawing();
    }

    CloseWindow();
    return 0;
}