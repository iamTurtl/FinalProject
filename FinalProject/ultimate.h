#pragma once
#include "raylib.h"
#include "player.h"
#include "bullet.h"
#include "enemy.h"
#include "pickup.h"
#include <vector>

enum class UltType {
    CHRONO_AEGIS = 0,  // 1 (上): 緩速無敵
    NOVA_PULSE = 1,    // 2 (右): 清彈衝擊波
    AEGIS_RESTORE = 2, // 3 (下): 滿血護盾＋無敵
    HYPER_LASER = 3    // 4 (左): 穿透雷射
};

struct UltimateSystem {
    UltType selected;
    float energy;
    float maxEnergy;

    float swapCooldownTimer;
    float castCooldownTimer;

    // Q 鍵四方向輪盤選單狀態
    bool wheelOpen;
    Vector2 wheelCenter;
    int wheelHoverIndex; // -1: 取消區, 0:上, 1:右, 2:下, 3:左

    // 1. Chrono Aegis
    float chronoTimer;

    // 2. Nova Pulse
    bool novaActive;
    Vector2 novaOrigin;
    float novaRadius;
    float novaFlashTimer;

    // 3. Aegis Restore
    float restoreVisualTimer;
    Vector2 restoreOrigin;

    // 4. Hyper Laser
    float laserTimer;
    float laserTickTimer;
};

void InitUltimate(UltimateSystem& ult);
void AddUltimateEnergy(UltimateSystem& ult, float amount);
void RefillUltimateForTest(UltimateSystem& ult);

float GetUltimateTimeScale(const UltimateSystem& ult);
bool IsUltimateChannelingLaser(const UltimateSystem& ult);
bool IsUltimateWheelOpen(const UltimateSystem& ult);

void UpdateUltimateWheelInput(UltimateSystem& ult);
void UpdateUltimate(UltimateSystem& ult, Player& player, std::vector<Bullet>& bullets,
    std::vector<Enemy>& enemies, std::vector<Pickup>& pickups,
    int& score, float activeDt, float cdDt, bool allowCast = true);

void DrawUltimateBackdrop(const UltimateSystem& ult);
void DrawUltimateEffects(const UltimateSystem& ult, const Player& player);
void DrawUltimateHUD(const UltimateSystem& ult);
void DrawUltimateWheel(const UltimateSystem& ult);