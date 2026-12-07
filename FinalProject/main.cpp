#include "raylib.h"
#include "config.h"
#include "bullet.h"
#include "player.h"
#include "enemy.h"
#include <vector>

static void ResetGame(Player& player, std::vector<Bullet>& bullets,
    std::vector<Enemy>& enemies, int& score, float& spawnTimer) {
    InitPlayer(player);
    bullets.clear();
    enemies.clear();
    score = 0;
    spawnTimer = 0.5f;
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

static void DrawHUD(const Player& player, int score) {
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

    // 分數
    DrawText(TextFormat("SCORE: %d", score), SCREEN_WIDTH - 220, 20, 26, WHITE);
}

int main() {
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Bullet Hell - Phase 1");
    SetTargetFPS(TARGET_FPS);
    SetExitKey(KEY_NULL); // 讓 ESC 用來暫停，而不是直接關閉視窗

    GameState state = GameState::MENU;
    Player player;
    std::vector<Bullet> bullets;
    std::vector<Enemy> enemies;
    int score = 0;
    float spawnTimer = 0.0f;

    ResetGame(player, bullets, enemies, score, spawnTimer);

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();

        // --- UPDATE ---
        if (state == GameState::MENU) {
            if (IsKeyPressed(KEY_ENTER)) {
                ResetGame(player, bullets, enemies, score, spawnTimer);
                state = GameState::PLAYING;
            }
        }
        else if (state == GameState::PLAYING) {
            if (IsKeyPressed(KEY_ESCAPE)) {
                state = GameState::PAUSED;
            }
            else {
                UpdatePlayer(player, bullets, dt);
                UpdateBullets(bullets, dt);
                UpdateEnemies(enemies, player.pos, bullets, dt);

                // 定時生成 Chaser 小怪
                spawnTimer -= dt;
                if (spawnTimer <= 0.0f) {
                    SpawnChaserAtEdge(enemies);
                    spawnTimer = 1.3f;
                }

                // 碰撞判定：玩家子彈 vs 敵人
                for (auto& b : bullets) {
                    if (!b.active || !b.fromPlayer) continue;
                    for (auto& e : enemies) {
                        if (!e.active) continue;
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

                // 碰撞判定：敵人 vs 玩家
                for (auto& e : enemies) {
                    if (!e.active) continue;
                    if (CheckCollisionCircles(player.pos, player.radius, e.pos, e.radius)) {
                        DamagePlayer(player, e.contactDamage);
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
                ResetGame(player, bullets, enemies, score, spawnTimer);
                state = GameState::PLAYING;
            }
        }
        else if (state == GameState::GAME_OVER) {
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_R)) {
                ResetGame(player, bullets, enemies, score, spawnTimer);
                state = GameState::PLAYING;
            }
        }

        // --- DRAW ---
        BeginDrawing();
        DrawBackgroundGrid();

        if (state == GameState::MENU) {
            DrawText("BULLET HELL PROTOTYPE", 390, 230, 42, SKYBLUE);
            DrawText("WASD: Move  |  Mouse: Aim & Shoot  |  SPACE: Phantom Dash  |  ESC: Pause", 245, 310, 20, LIGHTGRAY);
            DrawText("Press [ENTER] to Start", 495, 400, 28, YELLOW);
        }
        else {
            DrawEnemies(enemies);
            DrawBullets(bullets);
            DrawPlayer(player);
            DrawHUD(player, score);

            // 畫滑鼠準心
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
        }

        EndDrawing();
    }

    CloseWindow();
    return 0;
}