#pragma once
#include "raylib.h"
#include "config.h"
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
    UltType selected = UltType::CHRONO_AEGIS;
    float energy = 0.0f;
    float maxEnergy = ULT_MAX_ENERGY;

    float swapCooldownTimer = 0.0f;
    float castCooldownTimer = 0.0f;

    bool wheelOpen = false;
    Vector2 wheelCenter{};
    int wheelHoverIndex = -1;

    float chronoTimer = 0.0f;

    bool novaActive = false;
    Vector2 novaOrigin{};
    float novaRadius = 0.0f;
    float novaFlashTimer = 0.0f;

    float restoreTimer = 0.0f;
    float restoreVisualTimer = 0.0f;
    Vector2 restoreOrigin{};

    float laserTimer = 0.0f;
    float laserTickTimer = 0.0f;
};

void InitUltimate(UltimateSystem& ult);
void AddUltimateEnergy(UltimateSystem& ult, float amount);
void RefillUltimateForTest(UltimateSystem& ult);

float GetUltimateTimeScale(const UltimateSystem& ult);
bool IsUltimateActive(const UltimateSystem& ult);
bool IsUltimateReady(const UltimateSystem& ult);
bool IsUltimateChannelingLaser(const UltimateSystem& ult);
bool IsUltimateWheelOpen(const UltimateSystem& ult);
Color GetSelectedUltimateColor(const UltimateSystem& ult);

void UpdateUltimateWheelInput(UltimateSystem& ult, const KeyBindings& keys);
void UpdateUltimate(UltimateSystem& ult, Player& player, std::vector<Bullet>& bullets,
    std::vector<Enemy>& enemies, std::vector<Pickup>& pickups,
    const KeyBindings& keys, int& score, float activeDt, float cdDt,
    bool allowCast = true);

void DrawUltimateBackdrop(const UltimateSystem& ult);
void DrawUltimateEffects(const UltimateSystem& ult, const Player& player);
void DrawUltimateHUD(const UltimateSystem& ult, const KeyBindings& keys);
void DrawUltimateWheel(const UltimateSystem& ult);