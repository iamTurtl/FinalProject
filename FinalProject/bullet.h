#pragma once
#include "raylib.h"
#include <vector>

struct Bullet {
    Vector2 pos;
    Vector2 vel;
    float radius;
    float length;
    int damage;
    bool fromPlayer;
    bool active;
    Color color;
};

void SpawnBullet(std::vector<Bullet>& bullets, Vector2 pos, Vector2 dir,
    float speed, float radius, float length, int damage, bool fromPlayer, Color color);
void UpdateBullets(std::vector<Bullet>& bullets, float dt, float enemyTimeScale = 1.0f);
void DrawBullets(const std::vector<Bullet>& bullets);