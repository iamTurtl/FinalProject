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
constexpr int PLAYER_MAX_SHIELD = 50;
constexpr float PLAYER_FIRE_COOLDOWN = 0.14f;
constexpr float PLAYER_HURT_INVULN = 0.6f;

// 玩家子彈
constexpr float PLAYER_BULLET_SPEED = 780.0f;
constexpr float PLAYER_BULLET_RADIUS = 5.0f;
constexpr int PLAYER_BULLET_DAMAGE = 20;

// Phantom Dash（方向衝刺＋無敵）
constexpr float DASH_SPEED = 920.0f;
constexpr float DASH_DURATION = 0.16f;
constexpr float DASH_COOLDOWN = 1.5f;

// 小怪 1：Chaser（近戰追蹤）
constexpr float CHASER_SPEED = 145.0f;
constexpr float CHASER_RADIUS = 18.0f;
constexpr int CHASER_MAX_HP = 40;
constexpr int CHASER_CONTACT_DAMAGE = 15;
constexpr int CHASER_SCORE = 100;

// 小怪 2：Sniper（遠程狙擊）
constexpr float SNIPER_SPEED = 115.0f;
constexpr float SNIPER_RADIUS = 18.0f;
constexpr int SNIPER_MAX_HP = 50;
constexpr int SNIPER_CONTACT_DAMAGE = 12;
constexpr int SNIPER_SCORE = 180;
constexpr float SNIPER_PREFERRED_DIST = 380.0f;
constexpr float SNIPER_FIRE_COOLDOWN = 2.6f;
constexpr float SNIPER_CHARGE_TIME = 0.9f;
constexpr float SNIPER_LOCK_TIME = 0.22f;
constexpr float SNIPER_BULLET_SPEED = 660.0f;
constexpr float SNIPER_BULLET_RADIUS = 6.0f;
constexpr int SNIPER_BULLET_DAMAGE = 18;

// 小怪 3：Shielded Guard（正面舉盾格擋）
constexpr float GUARD_SPEED = 80.0f;
constexpr float GUARD_RADIUS = 22.0f;
constexpr int GUARD_MAX_HP = 90;
constexpr int GUARD_CONTACT_DAMAGE = 20;
constexpr int GUARD_SCORE = 220;
constexpr float GUARD_TURN_SPEED = 1.75f; // 弧度/秒（有限轉速，讓玩家能繞背或衝刺切後排）
constexpr float GUARD_SHIELD_HALF_ANGLE_DEG = 65.0f;

// 頂部 Boss
constexpr float BOSS_SPEED = 175.0f;
constexpr float BOSS_RADIUS = 44.0f;
constexpr float BOSS_TARGET_Y = 120.0f;
constexpr int BOSS_MAX_HP = 1200;
constexpr int BOSS_CONTACT_DAMAGE = 25;
constexpr int BOSS_SCORE = 2000;
constexpr float BOSS_PATTERN_DURATION = 4.6f;
constexpr float BOSS_BULLET_SPEED = 310.0f;
constexpr float BOSS_BULLET_RADIUS = 6.5f;
constexpr int BOSS_BULLET_DAMAGE = 14;