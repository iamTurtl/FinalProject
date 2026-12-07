#pragma once
#include "raylib.h"
#include "bullet.h"
#include <vector>

struct DashGhost {
    Vector2 pos;
    float alpha;
};

struct Player {
    Vector2 pos;
    Vector2 aimDir;
    float radius;
    int hp;
    int maxHp;
    int shield;
    int maxShield;

    float fireTimer;
    bool twinShot; // 雙管射擊強化狀態

    bool isDashing;
    Vector2 dashDir;
    float dashTimer;
    float dashCooldownTimer;

    float invulnTimer;
    std::vector<DashGhost> ghosts;
};

void InitPlayer(Player& player);
void UpdatePlayer(Player& player, std::vector<Bullet>& bullets, float dt);
void DrawPlayer(const Player& player);
bool IsPlayerInvincible(const Player& player);
void DamagePlayer(Player& player, int amount);