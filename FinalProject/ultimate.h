#pragma once
#include "raylib.h"
#include "player.h"
#include "bullet.h"
#include "enemy.h"
#include "pickup.h"
#include <vector>

enum class UltType {
    CHRONO_AEGIS = 0,  // 1: 緩速無敵
    NOVA_PULSE = 1,    // 2: 清彈衝擊波
    AEGIS_RESTORE = 2, // 3: 滿血滿護盾
    HYPER_LASER = 3    // 4: 穿透雷射
};

struct UltimateSystem {
    UltType selected;
    float energy;
    float maxEnergy;

    float swapCooldownTimer;
    float castCooldownTimer;

    // 1. Chrono Aegis（緩速無敵）
    float chronoTimer;

    // 2. Nova Pulse（清彈衝擊波）
    bool novaActive;
    Vector2 novaOrigin;
    float novaRadius;
    float novaFlashTimer;

    // 3. Aegis Restore（滿血護盾特效）
    float restoreVisualTimer;
    Vector2 restoreOrigin;

    // 4. Hyper Laser（穿透雷射）
    float laserTimer;
    float laserTickTimer;
};

void InitUltimate(UltimateSystem& ult);
void AddUltimateEnergy(UltimateSystem& ult, float amount);
void RefillUltimateForTest(UltimateSystem& ult);

float GetUltimateEnemyTimeScale(const UltimateSystem& ult);
bool IsUltimateChannelingLaser(const UltimateSystem& ult);

void UpdateUltimate(UltimateSystem& ult, Player& player, std::vector<Bullet>& bullets,
    std::vector<Enemy>& enemies, std::vector<Pickup>& pickups,
    int& score, float dt);

void DrawUltimateBackdrop(const UltimateSystem& ult);
void DrawUltimateEffects(const UltimateSystem& ult, const Player& player);
void DrawUltimateHUD(const UltimateSystem& ult);