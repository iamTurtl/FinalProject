#include "raylib.h"
#include "config.h"
#include "bullet.h"
#include "player.h"
#include "enemy.h"
#include "pickup.h"
#include "ultimate.h"
#include <vector>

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
    ArenaManager& arena, int& score) {
    InitPlayer(player);
    InitUltimate(ult);
    bullets.clear();
    enemies.clear();
    pickups.clear();
    score = 0;

    SpawnBoss(enemies);

    arena.summonTimer = 2.8f;
    arena.phase2Announced = false;
    arena.nextBossDropHp = BOSS_MAX_HP - BOSS_DROP_HP_STEP;
    arena.bannerTimer = 2.2f;
    arena.bannerText = "BOSS BATTLE - PHASE 1";
    arena.bannerColor = SKYBLUE;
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

static void UpdateArena(ArenaManager& arena, std::vector<Enemy>& enemies,
    std::vector<Pickup>& pickups, GameState& state, float dt) {
    if (arena.bannerTimer > 0.0f) {
        arena.bannerTimer -= dt;
    }

    const Enemy* boss = FindActiveBoss(enemies);
    if (boss == nullptr) {
        state = GameState::WIN;
        return;
    }

    // Boss 每失去 25% 血量震出 1 個強化道具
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
    const std::vector<Enemy>& enemies, int score, bool magnetAssist) {
    // 左上角詳細數值條
    DrawRectangle(20, 20, 220, 20, DARKGRAY);
    float hpRatio = static_cast<float>(player.hp) / static_cast<float>(player.maxHp);
    DrawRectangle(20, 20, static_cast<int>(220 * hpRatio), 20, GREEN);
    DrawRectangleLines(20, 20, 220, 20, WHITE);
    DrawText(TextFormat("HP %d/%d", player.hp, player.maxHp), 28, 23, 15, BLACK);

    DrawRectangle(20, 48, 220, 16, DARKGRAY);
    float shieldRatio = static_cast<float>(player.shield) / static_cast<float>(player.maxShield);
    DrawRectangle(20, 48, static_cast<int>(220 * shieldRatio), 16, SKYBLUE);
    DrawRectangleLines(20, 48, 220, 16, WHITE);
    DrawText(TextFormat("SHIELD %d/%d", player.shield, player.maxShield), 28, 50, 13, BLACK);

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

    // 分數與難度模式標示
    DrawText(TextFormat("SCORE: %d", score), SCREEN_WIDTH - 230, 20, 24, WHITE);
    DrawText(magnetAssist ? "MODE: EASY (MAGNET ON)" : "MODE: NORMAL",
        SCREEN_WIDTH - 230, 50, 15, magnetAssist ? SKYBLUE : LIGHTGRAY);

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
        int fontSize = 38;
        int textW = MeasureText(arena.bannerText, fontSize);
        DrawText(arena.bannerText, (SCREEN_WIDTH - textW) / 2, 260, fontSize, Fade(arena.bannerColor, 0.92f));
    }

    // 右下角測試／Demo 快捷鍵
    DrawText("[F5] Phase2  [F6] Guard  [F7] Pickups  [F8] Max Ult",
        SCREEN_WIDTH - 410, SCREEN_HEIGHT - 22, 14, GRAY);
}

int main() {
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Bullet Hell - Boss Arena");
    SetTargetFPS(TARGET_FPS);
    SetExitKey(KEY_NULL);

    GameState state = GameState::MENU;
    bool magnetAssist = false; // 預設關閉磁吸（Normal 模式）

    Player player;
    UltimateSystem ult;
    std::vector<Bullet> bullets;
    std::vector<Enemy> enemies;
    std::vector<Pickup> pickups;
    ArenaManager arena{};
    int score = 0;

    ResetGame(player, ult, bullets, enemies, pickups, arena, score);

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();

        // --- UPDATE ---
        if (state == GameState::MENU) {
            if (IsKeyPressed(KEY_M)) {
                magnetAssist = !magnetAssist;
            }
            if (IsKeyPressed(KEY_ENTER)) {
                ResetGame(player, ult, bullets, enemies, pickups, arena, score);
                state = GameState::PLAYING;
            }
        }
        else if (state == GameState::PLAYING) {
            if (IsKeyPressed(KEY_ESCAPE)) {
                state = GameState::PAUSED;
            }
            else {
                // 測試／Demo 快捷鍵
                if (IsKeyPressed(KEY_F5)) {
                    Enemy* boss = FindActiveBoss(enemies);
                    if (boss != nullptr && boss->hp > boss->maxHp / 2) {
                        boss->hp = boss->maxHp / 2;
                    }
                }
                if (IsKeyPressed(KEY_F6) && CountActiveGuards(enemies) < GUARD_MAX_ACTIVE) {
                    SpawnBossGuard(enemies);
                }
                if (IsKeyPressed(KEY_F7)) {
                    SpawnAllPickupsForTest(pickups, player.pos);
                }
                if (IsKeyPressed(KEY_F8)) {
                    RefillUltimateForTest(ult);
                }

                float enemyTimeScale = GetUltimateEnemyTimeScale(ult);
                bool allowShooting = !IsUltimateChannelingLaser(ult);

                UpdatePlayer(player, bullets, dt, allowShooting);
                UpdateUltimate(ult, player, bullets, enemies, pickups, score, dt);
                UpdateBullets(bullets, dt, enemyTimeScale);
                UpdateEnemies(enemies, player.pos, bullets, dt * enemyTimeScale);
                UpdatePickups(pickups, player, dt, magnetAssist);
                UpdateArena(arena, enemies, pickups, state, dt * enemyTimeScale);

                // 碰撞判定：玩家子彈 vs 敵人（先判護盾再判本體）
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

                // 碰撞判定：敵人子彈 vs 玩家（Dash 與無敵期間直接穿透不吃彈）
                if (!IsPlayerInvincible(player)) {
                    for (auto& b : bullets) {
                        if (!b.active || b.fromPlayer) continue;
                        if (CheckCollisionCircles(b.pos, b.radius, player.pos, player.radius)) {
                            b.active = false;
                            DamagePlayer(player, b.damage);
                            break;
                        }
                    }
                }

                // 碰撞判定：敵人本體 vs 玩家（Chaser 撞擊反彈）
                for (auto& e : enemies) {
                    if (!e.active) continue;
                    if (CheckCollisionCircles(player.pos, player.radius, e.pos, e.radius)) {
                        if (!player.isDashing) {
                            DamagePlayer(player, e.contactDamage);
                            if (e.type == EnemyType::CHASER) {
                                ApplyChaserKnockback(e, player.pos);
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
                ResetGame(player, ult, bullets, enemies, pickups, arena, score);
                state = GameState::PLAYING;
            }
        }
        else if (state == GameState::GAME_OVER || state == GameState::WIN) {
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_R)) {
                ResetGame(player, ult, bullets, enemies, pickups, arena, score);
                state = GameState::PLAYING;
            }
        }

        // --- DRAW ---
        BeginDrawing();
        DrawBackgroundGrid();

        if (state == GameState::MENU) {
            DrawText("BULLET HELL - BOSS ARENA", 375, 185, 42, SKYBLUE);
            DrawText("WASD: Move  |  LMB: Shoot  |  SPACE: Phantom Dash  |  ESC: Pause", 265, 265, 20, LIGHTGRAY);
            DrawText("1-4: Switch Ultimate (Swap CD)  |  RMB or E: Cast Ultimate", 300, 300, 20, GOLD);
            DrawText("Collect Drops for Heal, Shield, Rapid Fire & Twin Barrel!", 335, 335, 20, GREEN);

            const char* assistText = magnetAssist
                ? "[M] Pickup Magnet Assist: ON (Easy Mode)"
                : "[M] Pickup Magnet Assist: OFF (Normal Mode)";
            int atW = MeasureText(assistText, 22);
            DrawText(assistText, (SCREEN_WIDTH - atW) / 2, 390, 22, magnetAssist ? SKYBLUE : ORANGE);

            DrawText("Press [ENTER] to Start", 495, 460, 28, YELLOW);
        }
        else {
            DrawUltimateBackdrop(ult);
            DrawPickups(pickups);
            DrawEnemies(enemies);
            DrawBullets(bullets);
            DrawUltimateEffects(ult, player);
            DrawPlayer(player);
            DrawHUD(player, arena, enemies, score, magnetAssist);
            DrawUltimateHUD(ult);

            Vector2 m = GetMousePosition();
            DrawCircleLines(static_cast<int>(m.x), static_cast<int>(m.y), 8.0f, YELLOW);

            if (state == GameState::PAUSED) {
                DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(BLACK, 0.55f));
                DrawText("PAUSED", 555, 265, 44, WHITE);
                const char* pauseAssist = magnetAssist
                    ? "[M] Pickup Magnet Assist: ON (Easy)"
                    : "[M] Pickup Magnet Assist: OFF (Normal)";
                int paW = MeasureText(pauseAssist, 20);
                DrawText(pauseAssist, (SCREEN_WIDTH - paW) / 2, 335, 20, magnetAssist ? SKYBLUE : ORANGE);
                DrawText("Press [ESC] to Resume  |  [R] to Restart", 425, 385, 22, LIGHTGRAY);
            }
            else if (state == GameState::GAME_OVER) {
                DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(BLACK, 0.65f));
                DrawText("GAME OVER", 500, 260, 50, RED);
                DrawText(TextFormat("FINAL SCORE: %d", score), 520, 335, 28, WHITE);
                DrawText("Press [ENTER] or [R] to Retry", 460, 400, 24, YELLOW);
            }
            else if (state == GameState::WIN) {
                DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(BLACK, 0.65f));
                DrawText("VICTORY!", 530, 255, 52, GOLD);
                DrawText(TextFormat("FINAL SCORE: %d", score), 520, 335, 28, WHITE);
                DrawText("Press [ENTER] or [R] to Play Again", 435, 400, 24, YELLOW);
            }
        }

        EndDrawing();
    }

    CloseWindow();
    return 0;
}