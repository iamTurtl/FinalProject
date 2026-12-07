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
    float radius;
    float speed;
    int hp;
    int maxHp;
    int contactDamage;
    int scoreValue;
    float shootTimer;
    float hitFlashTimer;
    bool active;
};

void SpawnChaser(std::vector<Enemy>& enemies, Vector2 pos);
void SpawnChaserAtEdge(std::vector<Enemy>& enemies);
void UpdateEnemies(std::vector<Enemy>& enemies, const Vector2& playerPos,
    std::vector<Bullet>& bullets, float dt);
void DrawEnemies(const std::vector<Enemy>& enemies);