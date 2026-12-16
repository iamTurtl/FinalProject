#pragma once
#include "raylib.h"

constexpr int SCREEN_WIDTH = 1280;
constexpr int SCREEN_HEIGHT = 720;
constexpr int TARGET_FPS = 60;

enum class GameState {
    MENU,
    SETTINGS,
    PLAYING,
    PAUSED,
    WIN,
    GAME_OVER
};

// 可自訂按鍵配置
struct KeyBindings {
    int moveUp = KEY_W;
    int moveDown = KEY_S;
    int moveLeft = KEY_A;
    int moveRight = KEY_D;
    int dash = KEY_SPACE;
    int ultWheel = KEY_LEFT_SHIFT;
    int ultCast = KEY_E;
    int ult1 = KEY_ONE;
    int ult2 = KEY_TWO;
    int ult3 = KEY_THREE;
    int ult4 = KEY_FOUR;
};

// 遊戲全域設定（音量、輔助與按鍵）
struct GameSettings {
    float masterVolume = 0.80f;
    float musicVolume = 0.55f;
    float sfxVolume = 0.80f;
    bool muted = false;
    bool magnetAssist = false;
    KeyBindings keys{};
};

inline const char* GetKeyDisplayName(int key) {
    switch (key) {
    case KEY_A: return "A"; case KEY_B: return "B"; case KEY_C: return "C";
    case KEY_D: return "D"; case KEY_E: return "E"; case KEY_F: return "F";
    case KEY_G: return "G"; case KEY_H: return "H"; case KEY_I: return "I";
    case KEY_J: return "J"; case KEY_K: return "K"; case KEY_L: return "L";
    case KEY_M: return "M"; case KEY_N: return "N"; case KEY_O: return "O";
    case KEY_P: return "P"; case KEY_Q: return "Q"; case KEY_R: return "R";
    case KEY_S: return "S"; case KEY_T: return "T"; case KEY_U: return "U";
    case KEY_V: return "V"; case KEY_W: return "W"; case KEY_X: return "X";
    case KEY_Y: return "Y"; case KEY_Z: return "Z";
    case KEY_ZERO:  return "0"; case KEY_ONE:   return "1"; case KEY_TWO:   return "2";
    case KEY_THREE: return "3"; case KEY_FOUR:  return "4"; case KEY_FIVE:  return "5";
    case KEY_SIX:   return "6"; case KEY_SEVEN: return "7"; case KEY_EIGHT: return "8";
    case KEY_NINE:  return "9";
    case KEY_SPACE:         return "SPACE";
    case KEY_LEFT_SHIFT:    return "L-SHIFT";
    case KEY_RIGHT_SHIFT:   return "R-SHIFT";
    case KEY_LEFT_CONTROL:  return "L-CTRL";
    case KEY_RIGHT_CONTROL: return "R-CTRL";
    case KEY_LEFT_ALT:      return "L-ALT";
    case KEY_RIGHT_ALT:     return "R-ALT";
    case KEY_TAB:           return "TAB";
    case KEY_ENTER:         return "ENTER";
    case KEY_BACKSPACE:     return "BKSP";
    case KEY_UP:            return "UP";
    case KEY_DOWN:          return "DOWN";
    case KEY_LEFT:          return "LEFT";
    case KEY_RIGHT:         return "RIGHT";
    case KEY_COMMA:         return ",";
    case KEY_PERIOD:        return ".";
    case KEY_SLASH:         return "/";
    case KEY_SEMICOLON:     return ";";
    case KEY_LEFT_BRACKET:  return "[";
    case KEY_RIGHT_BRACKET: return "]";
    case KEY_MINUS:         return "-";
    case KEY_EQUAL:         return "=";
    case KEY_GRAVE:         return "`";
    default:                return "KEY";
    }
}

// 玩家數值
constexpr float PLAYER_SPEED = 320.0f;
constexpr float PLAYER_RADIUS = 16.0f;
constexpr int PLAYER_MAX_HP = 100;
constexpr int PLAYER_MAX_SHIELD_LAYERS = 1;
constexpr float PLAYER_FIRE_COOLDOWN = 0.14f;
constexpr float PLAYER_RAPID_FIRE_COOLDOWN = 0.085f;
constexpr float PLAYER_HURT_INVULN = 0.6f;

// 護盾破裂效果
constexpr float PLAYER_SHIELD_BREAK_INVULN = 1.6f;
constexpr float PLAYER_SHIELD_BREAK_RADIUS = 175.0f;
constexpr float PLAYER_SHIELD_BREAK_KNOCKBACK = 540.0f;
constexpr float PLAYER_SHIELD_BREAK_KNOCK_TIME = 0.30f;
constexpr float PLAYER_SHIELD_BREAK_WAVE_TIME = 0.35f;

// 玩家子彈
constexpr float PLAYER_BULLET_SPEED = 820.0f;
constexpr float PLAYER_RAPID_BULLET_SPEED = 1100.0f;
constexpr float PLAYER_BULLET_RADIUS = 4.5f;
constexpr float PLAYER_BULLET_LENGTH = 18.0f;
constexpr int PLAYER_BULLET_DAMAGE = 20;
constexpr float PLAYER_TWIN_OFFSET = 7.5f;

// Phantom Dash
constexpr float DASH_SPEED = 920.0f;
constexpr float DASH_DURATION = 0.16f;
constexpr float DASH_COOLDOWN = 1.5f;

// 小怪 1：Chaser
constexpr float CHASER_SPEED = 140.0f;
constexpr float CHASER_RADIUS = 18.0f;
constexpr int CHASER_MAX_HP = 40;
constexpr int CHASER_CONTACT_DAMAGE = 15;
constexpr int CHASER_SCORE = 100;
constexpr float CHASER_KNOCKBACK_SPEED = 460.0f;
constexpr float CHASER_KNOCKBACK_DURATION = 0.25f;

// 小怪 2：Sniper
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
constexpr float BOSS_POS_Y = 138.0f;
constexpr float BOSS_RADIUS = 96.0f;
constexpr int BOSS_MAX_HP = 3000;
constexpr int BOSS_CONTACT_DAMAGE = 25;
constexpr int BOSS_SCORE = 5000;
constexpr float BOSS_PATTERN_DURATION = 5.5f;
constexpr int BOSS_BULLET_DAMAGE = 14;
constexpr int BOSS_DROP_HP_STEP = 750;

// 小怪 3：Shielded Guard
constexpr float GUARD_RADIUS = 22.0f;
constexpr int GUARD_MAX_HP = 90;
constexpr int GUARD_SHIELD_MAX_HP = 180;
constexpr float GUARD_SHIELD_REGEN_TIME = 4.5f;
constexpr int GUARD_CONTACT_DAMAGE = 20;
constexpr int GUARD_SCORE = 240;
constexpr float GUARD_TURN_SPEED = 2.2f;
constexpr float GUARD_SHIELD_HALF_ANGLE_DEG = 78.0f;
constexpr float GUARD_ORBIT_RADIUS = BOSS_RADIUS + 58.0f;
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
constexpr float ULT_WHEEL_TIME_SCALE = 0.12f;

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