#pragma once
#include "raylib.h"
#include "bullet.h"
#include <vector>

enum class EnemyType {
    CHASER,
    SNIPER,
    SHIELDED_GUARD,
    BOSS
};

struct Enemy {
    EnemyType type;
    Vector2 pos;
    Vector2 facingDir;
    float radius;
    float speed;
    int hp;
    int maxHp;
    int contactDamage;
    int scoreValue;

    float shootTimer;
    float hitFlashTimer;
    float shieldFlashTimer;

    // Sniper 瞄準狀態
    bool isCharging;
    bool aimLocked;

    // Boss 專用狀態
    int bossPattern;       // 0: 散彈, 1: 環形, 2: 螺旋
    float patternTimer;
    float patternAngle;
    float moveDirX;

    bool active;
};

void SpawnChaser(std::vector<Enemy>& enemies, Vector2 pos);
void SpawnSniper(std::vector<Enemy>& enemies, Vector2 pos);
void SpawnShieldedGuard(std::vector<Enemy>& enemies, Vector2 pos);
void SpawnBoss(std::vector<Enemy>& enemies);
void SpawnEnemyAtEdge(std::vector<Enemy>& enemies, EnemyType type);

bool IsBlockedByShield(const Enemy& enemy, Vector2 bulletPos);
const Enemy* FindActiveBoss(const std::vector<Enemy>& enemies);

void UpdateEnemies(std::vector<Enemy>& enemies, const Vector2& playerPos,
    std::vector<Bullet>& bullets, float dt);
void DrawEnemies(const std::vector<Enemy>& enemies);