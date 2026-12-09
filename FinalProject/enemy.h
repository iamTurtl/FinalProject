#pragma once
#include "raylib.h"
#include "config.h"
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
    float animTime;

    // 擊退反彈狀態
    Vector2 knockbackVel;
    float knockbackTimer;

    // Shielded Guard 護衛軌道與護盾狀態
    int shieldHp;
    int maxShieldHp;
    float shieldRegenTimer;
    float shieldFlashTimer;
    float guardOrbitAngle;
    float guardCurrentRadius;

    // Sniper 瞄準狀態
    bool isCharging;
    bool aimLocked;

    // Boss 專用狀態
    int bossPhase;
    int bossPattern;
    float phase2TransitionTimer;
    bool phase2ShockwavePending;
    float patternTimer;
    float patternAngle;
    float visualAngle;

    bool active;
};

void SpawnChaser(std::vector<Enemy>& enemies, Vector2 pos);
void SpawnSniper(std::vector<Enemy>& enemies, Vector2 pos);
void SpawnBossGuard(std::vector<Enemy>& enemies);
void SpawnBoss(std::vector<Enemy>& enemies);
void SpawnEnemyAtEdge(std::vector<Enemy>& enemies, EnemyType type);

void ApplyEnemyKnockback(Enemy& enemy, Vector2 fromPos,
    float speed = CHASER_KNOCKBACK_SPEED,
    float duration = CHASER_KNOCKBACK_DURATION);
bool IsEnemyInvulnerable(const Enemy& enemy);
bool HasMergedGuardShield(const std::vector<Enemy>& enemies);
void DamageMergedGuardShield(std::vector<Enemy>& enemies, int damage);
void BreakMergedGuardShield(std::vector<Enemy>& enemies);
bool TryBlockWithShield(Enemy& enemy, Vector2 bulletPos, int damage);
bool TryBlockWithMergedShield(std::vector<Enemy>& enemies, Vector2 bulletPos, int damage);
Enemy* FindActiveBoss(std::vector<Enemy>& enemies);
const Enemy* FindActiveBoss(const std::vector<Enemy>& enemies);

void UpdateEnemies(std::vector<Enemy>& enemies, const Vector2& playerPos,
    std::vector<Bullet>& bullets, float dt);
void DrawEnemies(const std::vector<Enemy>& enemies);