#include "raylib.h"
#include "config.h"
#include "bullet.h"
#include "player.h"
#include "enemy.h"
#include <vector>

struct ArenaManager {
    float summonTimer;
    bool phase2Announced;
    float bannerTimer;
    const char* bannerText;
    Color bannerColor;
};

static void ResetGame(Player& player, std::vector<Bullet>& bullets,
    std::vector<Enemy>& enemies, ArenaManager& arena, int& score) {
    InitPlayer(player);
    bullets.clear();
    enemies.clear();
    score = 0;

    SpawnBoss(enemies);

    arena.summonTimer = 2.8f;
    arena.phase2Announced = false;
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

static void UpdateArena(ArenaManager& arena, std::vector<Enemy>& enemies, GameState& state, float dt) {
    if (arena.bannerTimer > 0.0f) {
        arena.bannerTimer -= dt;
    }

    const Enemy* boss = FindActiveBoss(enemies);
    if (boss == nullptr) {
        state = GameState::WIN;
        return;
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

static void DrawHUD(const Player& player, const ArenaManager& arena, const std::vector<Enemy>& enemies, int score) {
    // 血條
    DrawRectangle(20, 20, 220, 20, DARKGRAY);
    float hpRatio = static_cast<float>(player.hp) / static_cast<float>(player.maxHp);
    DrawRectangle(20, 20, static_cast<int>(220 * hpRatio), 20, GREEN);
    DrawRectangleLines(20, 20, 220, 20, WHITE);
    DrawText(TextFormat("HP %d/%d", player.hp, player.maxHp), 28, 23, 15, BLACK);

    // 護盾條
    DrawRectangle(20, 48, 220, 16, DARKGRAY);
    float shieldRatio = static_cast<float>(player.shield) / static_cast<float>(player.maxShield);
    DrawRectangle(20, 48, static_cast<int>(220 * shieldRatio), 16, SKYBLUE);
    DrawRectangleLines(20, 48, 220, 16, WHITE);
    DrawText(TextFormat("SHIELD %d/%d", player.shield, player.maxShield), 28, 50, 13, BLACK);

    // Dash 冷卻條
    float dashReady = 1.0f - (player.dashCooldownTimer / DASH_COOLDOWN);
    if (dashReady < 0.0f) dashReady = 0.0f;
    if (dashReady > 1.0f) dashReady = 1.0f;
    DrawRectangle(20, 72, 220, 14, DARKGRAY);
    DrawRectangle(20, 72, static_cast<int>(220 * dashReady), 14, (dashReady >= 1.0f) ? YELLOW : ORANGE);
    DrawRectangleLines(20, 72, 220, 14, WHITE);
    DrawText((dashReady >= 1.0f) ? "DASH READY [SPACE]" : "DASH RECHARGING...", 28, 73, 12, BLACK);

    // 目前武器模式提示
    DrawText(player.twinShot ? "WEAPON: TWIN BARREL" : "WEAPON: SINGLE",
        20, 94, 15, player.twinShot ? GOLD : LIGHTGRAY);

    // 分數
    DrawText(TextFormat("SCORE: %d", score), SCREEN_WIDTH - 230, 20, 24, WHITE);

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

    // 測試用快捷鍵提示
    DrawText("[F5] Boss Phase 2  |  [F6] Deploy Boss Guard  |  [F7] Toggle Twin Barrel",
        SCREEN_WIDTH - 595, SCREEN_HEIGHT - 26, 15, GRAY);
}

int main() {
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Bullet Hell - Boss Arena");
    SetTargetFPS(TARGET_FPS);
    SetExitKey(KEY_NULL);

    GameState state = GameState::MENU;
    Player player;
    std::vector<Bullet> bullets;
    std::vector<Enemy> enemies;
    ArenaManager arena{};
    int score = 0;

    ResetGame(player, bullets, enemies, arena, score);

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();

        // --- UPDATE ---
        if (state == GameState::MENU) {
            if (IsKeyPressed(KEY_ENTER)) {
                ResetGame(player, bullets, enemies, arena, score);
                state = GameState::PLAYING;
            }
        }
        else if (state == GameState::PLAYING) {
            if (IsKeyPressed(KEY_ESCAPE)) {
                state = GameState::PAUSED;
            }
            else {
                // 測試快捷鍵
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
                    player.twinShot = !player.twinShot;
                }

                UpdatePlayer(player, bullets, dt);
                UpdateBullets(bullets, dt);
                UpdateEnemies(enemies, player.pos, bullets, dt);
                UpdateArena(arena, enemies, state, dt);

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
                            if (e.hp <= 0) {
                                e.active = false;
                                score += e.scoreValue;
                            }
                            break;
                        }
                    }
                }

                // 碰撞判定：敵人子彈 vs 玩家
                if (!IsPlayerInvincible(player)) {
                    for (auto& b : bullets) {
                        if (!b.active || b.fromPlayer) continue;
                        if (CheckCollisionCircles(b.pos, b.radius, player.pos, player.radius)) {
                            b.active = false;
                            DamagePlayer(player, b.damage);
                            break; // 扣血後立刻進入無敵幀，避免同幀把旁邊的子彈也吃掉
                        }
                    }
                }

                // 碰撞判定：敵人本體 vs 玩家（Chaser 撞擊會被彈開）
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
            if (IsKeyPressed(KEY_ESCAPE)) {
                state = GameState::PLAYING;
            }
            else if (IsKeyPressed(KEY_R)) {
                ResetGame(player, bullets, enemies, arena, score);
                state = GameState::PLAYING;
            }
        }
        else if (state == GameState::GAME_OVER || state == GameState::WIN) {
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_R)) {
                ResetGame(player, bullets, enemies, arena, score);
                state = GameState::PLAYING;
            }
        }

        // --- DRAW ---
        BeginDrawing();
        DrawBackgroundGrid();

        if (state == GameState::MENU) {
            DrawText("BULLET HELL - BOSS ARENA", 375, 220, 42, SKYBLUE);
            DrawText("WASD: Move  |  Mouse: Aim & Shoot  |  SPACE: Phantom Dash  |  ESC: Pause", 245, 305, 20, LIGHTGRAY);
            DrawText("Destroy the Top-Screen Boss Core through 2 Phases!", 380, 345, 22, ORANGE);
            DrawText("Press [ENTER] to Start", 495, 415, 28, YELLOW);
        }
        else {
            DrawEnemies(enemies);
            DrawBullets(bullets);
            DrawPlayer(player);
            DrawHUD(player, arena, enemies, score);

            Vector2 m = GetMousePosition();
            DrawCircleLines(static_cast<int>(m.x), static_cast<int>(m.y), 8.0f, YELLOW);

            if (state == GameState::PAUSED) {
                DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(BLACK, 0.55f));
                DrawText("PAUSED", 555, 290, 44, WHITE);
                DrawText("Press [ESC] to Resume  |  [R] to Restart", 425, 360, 22, LIGHTGRAY);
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