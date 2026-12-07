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

// 小怪：Chaser
constexpr float CHASER_SPEED = 145.0f;
constexpr float CHASER_RADIUS = 18.0f;
constexpr int CHASER_MAX_HP = 40;
constexpr int CHASER_CONTACT_DAMAGE = 15;
constexpr int CHASER_SCORE = 100;