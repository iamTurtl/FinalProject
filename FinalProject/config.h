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

// 玩家子彈（長條形能量彈）
constexpr float PLAYER_BULLET_SPEED = 820.0f;
constexpr float PLAYER_BULLET_RADIUS = 4.5f;
constexpr float PLAYER_BULLET_LENGTH = 18.0f;
constexpr int PLAYER_BULLET_DAMAGE = 20;
constexpr float PLAYER_TWIN_OFFSET = 7.5f; // 雙管左右偏移距離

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

// 小怪 3：Shielded Guard（Boss 旁護衛＋可破壞再生盾）
constexpr float GUARD_RADIUS = 22.0f;
constexpr int GUARD_MAX_HP = 90;
constexpr int GUARD_SHIELD_MAX_HP = 60;         // 玩家打 3 下碎裂
constexpr float GUARD_SHIELD_REGEN_TIME = 4.5f; // 碎裂後 4.5 秒恢復
constexpr int GUARD_CONTACT_DAMAGE = 20;
constexpr int GUARD_SCORE = 240;
constexpr float GUARD_TURN_SPEED = 2.2f;
constexpr float GUARD_SHIELD_HALF_ANGLE_DEG = 65.0f;
constexpr float GUARD_ORBIT_RADIUS = BOSS_RADIUS + 64.0f; // 圍繞 Boss 的護衛半徑
constexpr float GUARD_ORBIT_SPEED = 1.45f;                // 沿軌道跟隨玩家的角速度（弧度/秒）
constexpr int GUARD_MAX_ACTIVE = 2;                       // 場上最多同時存在 2 隻護衛