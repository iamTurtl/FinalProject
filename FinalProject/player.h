#pragma once
#include "raylib.h"
#include "config.h"
#include "bullet.h"
#include <vector>

struct DashGhost {
    Vector2 pos{};
    Vector2 dir{};
    float alpha = 0.0f;
};

struct Player {
    Vector2 pos{};
    Vector2 aimDir{};
    float radius = PLAYER_RADIUS;
    int hp = PLAYER_MAX_HP;
    int maxHp = PLAYER_MAX_HP;

    int shieldLayers = PLAYER_MAX_SHIELD_LAYERS;
    int maxShieldLayers = PLAYER_MAX_SHIELD_LAYERS;
    float shieldBreakWaveTimer = 0.0f;
    Vector2 shieldBreakOrigin{};

    float fireTimer = 0.0f;
    float rapidFireTimer = 0.0f;
    float twinShotTimer = 0.0f;

    bool isDashing = false;
    Vector2 dashDir{};
    float dashTimer = 0.0f;
    float dashCooldownTimer = 0.0f;

    float invulnTimer = 0.0f;
    float ultInvulnTimer = 0.0f;

    float ultReadyPulseTimer = 0.0f;
    Color ultReadyColor = GOLD;

    std::vector<DashGhost> ghosts;
};

void InitPlayer(Player& player);
void UpdatePlayer(Player& player, std::vector<Bullet>& bullets,
    const KeyBindings& keys,
    float moveDt, float skillCdDt, float realDt,
    bool allowShooting = true, bool ultReady = false, Color ultColor = GOLD);
void DrawPlayer(const Player& player);

bool IsPlayerInvincible(const Player& player);
bool DamagePlayer(Player& player, int amount);
void HealPlayer(Player& player, int amount);
void AddPlayerShield(Player& player, int layers = 1);
void ApplyRapidFireBuff(Player& player, float duration);
void ApplyTwinShotBuff(Player& player, float duration);