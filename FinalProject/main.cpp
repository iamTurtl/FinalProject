#include "raylib.h"
#include "config.h"
#include "bullet.h"
#include "player.h"
#include "enemy.h"
#include <vector>

struct WaveManager {
    int currentWave;
    int remainingChasers;
    int remainingSnipers;
    int remainingGuards;
    bool bossSpawned;
    float spawnTimer;
    float waveBannerTimer;
};

static void StartWave(WaveManager& wm, int wave) {
    wm.currentWave = wave;
    wm.remainingChasers = 0;
    wm.remainingSnipers = 0;
    wm.remainingGuards = 0;
    wm.bossSpawned = false;
    wm.spawnTimer = 1.0f;
    wm.waveBannerTimer = 2.0f;

    if (wave == 1) {
        wm.remainingChasers = 8;
    }
    else if (wave == 2) {
        wm.remainingChasers = 6;
        wm.remainingSnipers = 4;
    }
    else if (wave == 3) {
        wm.remainingChasers = 6;
        wm.remainingSnipers = 4;
        wm.remainingGuards = 4;
    }
    else if (wave == 4) {
        // Boss 波次
        wm.waveBannerTimer = 2.4f;
    }
}

static void ResetGame(Player& player, std::vector<Bullet>& bullets,
    std::vector<Enemy>& enemies, WaveManager& wm, int& score) {
    InitPlayer(player);
    bullets.clear();
    enemies.clear();
    score = 0;
    StartWave(wm, 1);
}

static int CountActiveEnemies(const std::vector<Enemy>& enemies) {
    int count = 0;
    for (const auto& e : enemies) {
        if (e.active) ++count;
    }
    return count;
}

static void UpdateWaveSpawning(WaveManager& wm, std::vector<Enemy>& enemies, GameState& state, float dt) {
    if (wm.waveBannerTimer > 0.0f) {
        wm.waveBannerTimer -= dt;
    }

    if (wm.currentWave < 4) {
        int totalRemaining = wm.remainingChasers + wm.remainingSnipers + wm.remainingGuards;
        if (totalRemaining > 0 && wm.waveBannerTimer <= 1.0f) {
            wm.spawnTimer -= dt;
            if (wm.spawnTimer <= 0.0f) {
                std::vector<EnemyType> pool;
                if (wm.remainingChasers > 0) pool.push_back(EnemyType::CHASER);
                if (wm.remainingSnipers > 0) pool.push_back(EnemyType::SNIPER);
                if (wm.remainingGuards > 0) pool.push_back(EnemyType::SHIELDED_GUARD);

                EnemyType chosen = pool[GetRandomValue(0, static_cast<int>(pool.size()) - 1)];
                SpawnEnemyAtEdge(enemies, chosen);

                if (chosen == EnemyType::CHASER) wm.remainingChasers--;
                else if (chosen == EnemyType::SNIPER) wm.remainingSnipers--;
                else if (chosen == EnemyType::SHIELDED_GUARD) wm.remainingGuards--;

                wm.spawnTimer = (wm.currentWave == 1) ? 1.15f : 0.95f;
            }
        }
        else if (totalRemaining == 0 && CountActiveEnemies(enemies) == 0) {
            StartWave(wm, wm.currentWave + 1);
        }
    }
    else {
        // 第 4 波：Boss 戰
        if (!wm.bossSpawned && wm.waveBannerTimer <= 1.0f) {
            SpawnBoss(enemies);
            wm.bossSpawned = true;
        }
        else if (wm.bossSpawned && FindActiveBoss(enemies) == nullptr) {
            state = GameState::WIN;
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

static void DrawHUD(const Player& player, const WaveManager& wm, const std::vector<Enemy>& enemies, int score) {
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

    // 分數與波次
    DrawText(TextFormat("SCORE: %d", score), SCREEN_WIDTH - 230, 20, 24, WHITE);
    const char* waveLabel = (wm.currentWave == 4)
        ? "WAVE: BOSS"
        : TextFormat("WAVE: %d / 4", wm.currentWave);
    DrawText(waveLabel, SCREEN_WIDTH - 230, 50, 20, (wm.currentWave == 4) ? RED : YELLOW);

    // Boss 頂部血條
    const Enemy* boss = FindActiveBoss(enemies);
    if (boss != nullptr) {
        int barW = 480;
        int barH = 22;
        int bx = (SCREEN_WIDTH - barW) / 2;
        int by = 18;
        float ratio = static_cast<float>(boss->hp) / static_cast<float>(boss->maxHp);
        bool enraged = (boss->hp <= boss->maxHp / 2);

        DrawRectangle(bx, by, barW, barH, DARKGRAY);
        DrawRectangle(bx, by, static_cast<int>(barW * ratio), barH, enraged ? RED : MAGENTA);
        DrawRectangleLines(bx, by, barW, barH, WHITE);
        DrawText(enraged ? "BOSS [ENRAGED]" : "APEX WARDEN", bx + 12, by + 4, 15, WHITE);
    }

    // 波次切換橫幅
    if (wm.waveBannerTimer > 0.0f) {
        const char* banner = (wm.currentWave == 4)
            ? "WARNING: BOSS APPROACHING!"
            : TextFormat("WAVE %d", wm.currentWave);
        int fontSize = (wm.currentWave == 4) ? 40 : 48;
        int textW = MeasureText(banner, fontSize);
        Color bannerColor = (wm.currentWave == 4) ? RED : YELLOW;
        DrawText(banner, (SCREEN_WIDTH - textW) / 2, 230, fontSize, Fade(bannerColor, 0.9f));
    }

    // 右下角提示（測試用跳關鍵）
    DrawText("[F5] Jump to Boss", SCREEN_WIDTH - 170, SCREEN_HEIGHT - 26, 15, GRAY);
}

int main() {
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Bullet Hell - Phase 2");
    SetTargetFPS(TARGET_FPS);
    SetExitKey(KEY_NULL);

    GameState state = GameState::MENU;
    Player player;
    std::vector<Bullet> bullets;
    std::vector<Enemy> enemies;
    WaveManager wm{};
    int score = 0;

    ResetGame(player, bullets, enemies, wm, score);

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();

        // --- UPDATE ---
        if (state == GameState::MENU) {
            if (IsKeyPressed(KEY_ENTER)) {
                ResetGame(player, bullets, enemies, wm, score);
                state = GameState::PLAYING;
            }
        }
        else if (state == GameState::PLAYING) {
            if (IsKeyPressed(KEY_ESCAPE)) {
                state = GameState::PAUSED;
            }
            else {
                // 測試／Demo 快捷鍵：F5 直接跳到 Boss 戰
                if (IsKeyPressed(KEY_F5)) {
                    enemies.clear();
                    bullets.clear();
                    StartWave(wm, 4);
                }

                UpdatePlayer(player, bullets, dt);
                UpdateBullets(bullets, dt);
                UpdateEnemies(enemies, player.pos, bullets, dt);
                UpdateWaveSpawning(wm, enemies, state, dt);

                // 碰撞判定：玩家子彈 vs 敵人（含盾牌格擋）
                for (auto& b : bullets) {
                    if (!b.active || !b.fromPlayer) continue;
                    for (auto& e : enemies) {
                        if (!e.active) continue;
                        if (CheckCollisionCircles(b.pos, b.radius, e.pos, e.radius + 4.0f)) {
                            if (IsBlockedByShield(e, b.pos)) {
                                b.active = false;
                                e.shieldFlashTimer = 0.12f;
                                break;
                            }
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
                for (auto& b : bullets) {
                    if (!b.active || b.fromPlayer) continue;
                    if (CheckCollisionCircles(b.pos, b.radius, player.pos, player.radius)) {
                        b.active = false;
                        DamagePlayer(player, b.damage);
                    }
                }

                // 碰撞判定：敵人本體 vs 玩家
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
                ResetGame(player, bullets, enemies, wm, score);
                state = GameState::PLAYING;
            }
        }
        else if (state == GameState::GAME_OVER || state == GameState::WIN) {
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_R)) {
                ResetGame(player, bullets, enemies, wm, score);
                state = GameState::PLAYING;
            }
        }

        // --- DRAW ---
        BeginDrawing();
        DrawBackgroundGrid();

        if (state == GameState::MENU) {
            DrawText("BULLET HELL - PHASE 2", 400, 220, 42, SKYBLUE);
            DrawText("WASD: Move  |  Mouse: Aim & Shoot  |  SPACE: Phantom Dash  |  ESC: Pause", 245, 305, 20, LIGHTGRAY);
            DrawText("Clear 3 Waves and Defeat the Top-Screen Boss!", 400, 345, 22, ORANGE);
            DrawText("Press [ENTER] to Start", 495, 415, 28, YELLOW);
        }
        else {
            DrawEnemies(enemies);
            DrawBullets(bullets);
            DrawPlayer(player);
            DrawHUD(player, wm, enemies, score);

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