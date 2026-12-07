#pragma once
#include "raylib.h"
#include "bullet.h"
#include <vector>

struct DashGhost {
    Vector2 pos;
    Vector2 dir;
    float alpha;
};

struct Player {
    Vector2 pos;
    Vector2 aimDir;
    float radius;
    int hp;
    int maxHp;

    // 層數制護盾（最多 1 層）
    int shieldLayers;
    int maxShieldLayers;
    float shieldBreakWaveTimer;
    Vector2 shieldBreakOrigin;

    float fireTimer;

    // 道具限時強化計時器
    float rapidFireTimer;
    float twinShotTimer;

    // Phantom Dash
    bool isDashing;
    Vector2 dashDir;
    float dashTimer;
    float dashCooldownTimer;

    // 無敵時間
    float invulnTimer;
    float ultInvulnTimer;

    // 大招就緒光圈計時器
    float ultReadyPulseTimer;
    Color ultReadyColor;

    std::vector<DashGhost> ghosts;
};

void InitPlayer(Player& player);
void UpdatePlayer(Player& player, std::vector<Bullet>& bullets,
    float moveDt, float skillCdDt, float realDt,
    bool allowShooting = true, bool ultReady = false, Color ultColor = GOLD);
void DrawPlayer(const Player& player);

bool IsPlayerInvincible(const Player& player);
bool DamagePlayer(Player& player, int amount);
void HealPlayer(Player& player, int amount);
void AddPlayerShield(Player& player, int layers = 1);
void ApplyRapidFireBuff(Player& player, float duration);
void ApplyTwinShotBuff(Player& player, float duration);