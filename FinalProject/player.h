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

    // 道具限時強化計時器
    float rapidFireTimer;
    float twinShotTimer;

    // Phantom Dash
    bool isDashing;
    Vector2 dashDir;
    float dashTimer;
    float dashCooldownTimer;

    // 無敵時間（受擊無敵與大招無敵分開管理）
    float invulnTimer;
    float ultInvulnTimer;

    std::vector<DashGhost> ghosts;
};

void InitPlayer(Player& player);
void UpdatePlayer(Player& player, std::vector<Bullet>& bullets, float dt, bool allowShooting = true);
void DrawPlayer(const Player& player);

bool IsPlayerInvincible(const Player& player);
void DamagePlayer(Player& player, int amount);
void HealPlayer(Player& player, int amount);
void AddPlayerShield(Player& player, int amount);
void ApplyRapidFireBuff(Player& player, float duration);
void ApplyTwinShotBuff(Player& player, float duration);