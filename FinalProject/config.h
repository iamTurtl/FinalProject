#pragma once

constexpr int SCREEN_WIDTH = 1280;
constexpr int SCREEN_HEIGHT = 720;
constexpr int TARGET_FPS = 60;

enum class GameState {
    MENU,
    PLAYING,
    PAUSED,
    WIN,
    GAME_OVER
};

// 玩家數值
constexpr float PLAYER_SPEED = 320.0f;
constexpr float PLAYER_RADIUS = 16.0f;
constexpr int PLAYER_MAX_HP = 100;
constexpr int PLAYER_MAX_SHIELD_LAYERS = 1;       // 最多 1 層護盾
constexpr float PLAYER_FIRE_COOLDOWN = 0.14f;
constexpr float PLAYER_RAPID_FIRE_COOLDOWN = 0.085f;
constexpr float PLAYER_HURT_INVULN = 0.6f;

// 護盾破裂效果（更長閃白無敵＋小範圍清彈與彈開敵人）
constexpr float PLAYER_SHIELD_BREAK_INVULN = 1.6f;
constexpr float PLAYER_SHIELD_BREAK_RADIUS = 175.0f;
constexpr float PLAYER_SHIELD_BREAK_KNOCKBACK = 540.0f;
constexpr float PLAYER_SHIELD_BREAK_KNOCK_TIME = 0.30f;
constexpr float PLAYER_SHIELD_BREAK_WAVE_TIME = 0.35f;

// 玩家子彈（長條形能量彈）
constexpr float PLAYER_BULLET_SPEED = 820.0f;
constexpr float PLAYER_RAPID_BULLET_SPEED = 1100.0f;
constexpr float PLAYER_BULLET_RADIUS = 4.5f;
constexpr float PLAYER_BULLET_LENGTH = 18.0f;
constexpr int PLAYER_BULLET_DAMAGE = 20;
constexpr float PLAYER_TWIN_OFFSET = 7.5f;

// Phantom Dash（方向衝刺＋無敵）
constexpr float DASH_SPEED = 920.0f;
constexpr float DASH_DURATION = 0.16f;
constexpr float DASH_COOLDOWN = 1.5f;

// 小怪 1：Chaser（近戰追蹤＋撞擊反彈）
constexpr float CHASER_SPEED = 140.0f;
constexpr float CHASER_RADIUS = 18.0f;
constexpr int CHASER_MAX_HP = 40;
constexpr int CHASER_CONTACT_DAMAGE = 15;
constexpr int CHASER_SCORE = 100;
constexpr float CHASER_KNOCKBACK_SPEED = 460.0f;
constexpr float CHASER_KNOCKBACK_DURATION = 0.25f;

// 小怪 2：Sniper（遠程高速狙擊）
constexpr float SNIPER_SPEED = 115.0f;
constexpr float SNIPER_RADIUS = 18.0f;
constexpr int SNIPER_MAX_HP = 50;
constexpr int SNIPER_CONTACT_DAMAGE = 12;
constexpr int SNIPER_SCORE = 180;
constexpr float SNIPER_PREFERRED_DIST = 380.0f;
constexpr float SNIPER_FIRE_COOLDOWN = 2.6f;
constexpr float SNIPER_CHARGE_TIME = 0.9f;
constexpr float SNIPER_LOCK_TIME = 0.22f;
constexpr float SNIPER_BULLET_SPEED = 960.0f;
constexpr float SNIPER_BULLET_RADIUS = 4.5f;
constexpr float SNIPER_BULLET_LENGTH = 30.0f;
constexpr int SNIPER_BULLET_DAMAGE = 18;

// 巨型固定 Boss
constexpr float BOSS_POS_X = SCREEN_WIDTH * 0.5f;
constexpr float BOSS_POS_Y = 122.0f;
constexpr float BOSS_RADIUS = 74.0f;
constexpr int BOSS_MAX_HP = 3000;
constexpr int BOSS_CONTACT_DAMAGE = 25;
constexpr int BOSS_SCORE = 5000;
constexpr float BOSS_PATTERN_DURATION = 5.5f;
constexpr int BOSS_BULLET_DAMAGE = 14;
constexpr int BOSS_DROP_HP_STEP = 750;

// 小怪 3：Shielded Guard（Boss 旁護衛＋可破壞再生盾）
constexpr float GUARD_RADIUS = 22.0f;
constexpr int GUARD_MAX_HP = 90;
constexpr int GUARD_SHIELD_MAX_HP = 60;
constexpr float GUARD_SHIELD_REGEN_TIME = 4.5f;
constexpr int GUARD_CONTACT_DAMAGE = 20;
constexpr int GUARD_SCORE = 240;
constexpr float GUARD_TURN_SPEED = 2.2f;
constexpr float GUARD_SHIELD_HALF_ANGLE_DEG = 65.0f;
constexpr float GUARD_ORBIT_RADIUS = BOSS_RADIUS + 64.0f;
constexpr float GUARD_ORBIT_SPEED = 1.45f;
constexpr int GUARD_MAX_ACTIVE = 2;

// 掉落物（Pickups）
constexpr float PICKUP_RADIUS = 14.0f;
constexpr float PICKUP_LIFETIME = 12.0f;
constexpr int PICKUP_DROP_CHANCE_NORMAL = 25;
constexpr int PICKUP_DROP_CHANCE_GUARD = 50;
constexpr float PICKUP_MAGNET_RADIUS = 140.0f;
constexpr float PICKUP_MAGNET_SPEED = 360.0f;
constexpr int PICKUP_HEAL_AMOUNT = 20;
constexpr float PICKUP_BUFF_DURATION = 8.0f;

// 大招系統（Ultimates）
constexpr float ULT_MAX_ENERGY = 100.0f;
constexpr float ULT_ENERGY_ON_HIT = 2.2f;
constexpr float ULT_ENERGY_ON_KILL = 12.0f;
constexpr float ULT_PASSIVE_REGEN = 1.5f;
constexpr float ULT_SWAP_COOLDOWN = 1.2f;
constexpr float ULT_CAST_COOLDOWN = 6.0f;
constexpr float ULT_WHEEL_TIME_SCALE = 0.12f; // 按住 Q 輪盤時的慢動作倍率

// 各大招細部數值
constexpr float ULT_CHRONO_DURATION = 4.5f;
constexpr float ULT_CHRONO_TIME_SCALE = 0.25f;
constexpr float ULT_NOVA_BLAST_RADIUS = 480.0f;
constexpr float ULT_NOVA_MAX_RADIUS = 1450.0f;
constexpr float ULT_NOVA_EXPAND_SPEED = 2200.0f;
constexpr int ULT_NOVA_DAMAGE = 240;
constexpr float ULT_RESTORE_INVULN = 4.0f;
constexpr float ULT_LASER_DURATION = 2.2f;
constexpr float ULT_LASER_TICK = 0.08f;
constexpr float ULT_LASER_HALF_WIDTH = 22.0f;
constexpr float ULT_LASER_LENGTH = 1500.0f;
constexpr int ULT_LASER_TICK_DAMAGE = 32;