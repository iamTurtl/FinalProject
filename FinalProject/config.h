/// @file config.h
/// @brief Global constants, font/input utilities, settings, and base Entity class.
#pragma once
#include "raylib.h"

namespace PhantomDash {

    constexpr int SCREEN_WIDTH = 1280;
    constexpr int SCREEN_HEIGHT = 720;
    constexpr int TARGET_FPS = 60;

    /// @brief High-level finite state machine states for the game loop.
    enum class GameState {
        MENU,
        SETTINGS,
        PLAYING,
        PAUSED,
        WIN,
        GAME_OVER
    };

    // ============================================================
    // Base Entity Class (Inheritance Root)
    // ============================================================

    /// @brief Abstract-style base class shared by all 2D arena game objects.
    class Entity {
    protected:
        Vector2 pos_{ 0.0f, 0.0f }; ///< World-space center position in pixels.
        float radius_{ 0.0f };      ///< Circular hitbox radius in pixels.
        bool active_{ false };      ///< Active flag; inactive objects are pruned each frame.

    public:
        Entity() = default;
        Entity(Vector2 pos, float radius, bool active = true)
            : pos_(pos), radius_(radius), active_(active) {
        }
        virtual ~Entity() = default;

        /// @brief Get current world position.
        Vector2 GetPos() const { return pos_; }
        /// @brief Set world position.
        void SetPos(Vector2 pos) { pos_ = pos; }
        /// @brief Get collision circle radius.
        float GetRadius() const { return radius_; }
        /// @brief Check whether this entity is currently active.
        bool IsActive() const { return active_; }
        /// @brief Mark this entity for removal.
        void Deactivate() { active_ = false; }

        /// @brief Perform circular collision detection against another Entity.
        /// @param other Target entity to test against.
        /// @param extraPadding Optional extra radius margin for forgiving pickup/hit checks.
        /// @return True if the two circles overlap.
        bool CollidesWith(const Entity& other, float extraPadding = 0.0f) const {
            return CheckCollisionCircles(pos_, radius_, other.pos_, other.radius_ + extraPadding);
        }
    };

    // ============================================================
    // Global Smooth System Font Utilities
    // ============================================================

    inline Font& GetGameFont() {
        static Font font{};
        return font;
    }

    inline bool& HasCustomGameFont() {
        static bool loaded = false;
        return loaded;
    }

    /// @brief Load a crisp system TrueType font (fallback to Raylib default font if unavailable).
    inline void InitGameFont() {
        const char* candidates[] = {
            "C:/Windows/Fonts/segoeuib.ttf",
            "C:/Windows/Fonts/segoeui.ttf",
            "C:/Windows/Fonts/arialbd.ttf",
            "C:/Windows/Fonts/arial.ttf"
        };
        for (const char* path : candidates) {
            if (FileExists(path)) {
                Font f = LoadFontEx(path, 64, nullptr, 95);
                if (f.texture.id != 0) {
                    SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
                    GetGameFont() = f;
                    HasCustomGameFont() = true;
                    return;
                }
            }
        }
        GetGameFont() = GetFontDefault();
        HasCustomGameFont() = false;
    }

    /// @brief Release the loaded custom font texture from GPU memory.
    inline void UnloadGameFont() {
        if (HasCustomGameFont()) {
            UnloadFont(GetGameFont());
            HasCustomGameFont() = false;
        }
    }

    /// @brief Render text using the unified game font.
    inline void DrawGameText(const char* text, int posX, int posY, int fontSize, Color color) {
        if (HasCustomGameFont()) {
            float renderSize = static_cast<float>(fontSize) * 1.15f;
            float offsetY = static_cast<float>(fontSize) * 0.08f;
            DrawTextEx(GetGameFont(), text,
                { static_cast<float>(posX), static_cast<float>(posY) - offsetY },
                renderSize, 0.5f, color);
        }
        else {
            DrawText(text, posX, posY, fontSize, color);
        }
    }

    /// @brief Measure pixel width of text rendered with the unified game font.
    inline int MeasureGameText(const char* text, int fontSize) {
        if (HasCustomGameFont()) {
            float renderSize = static_cast<float>(fontSize) * 1.15f;
            Vector2 sz = MeasureTextEx(GetGameFont(), text, renderSize, 0.5f);
            return static_cast<int>(sz.x + 0.5f);
        }
        return MeasureText(text, fontSize);
    }

    // ============================================================
    // Unified Keyboard & Mouse Input Encoding and Settings
    // ============================================================

    constexpr int INPUT_MOUSE_BASE = 1000;
    constexpr int INPUT_MOUSE_LEFT = INPUT_MOUSE_BASE + MOUSE_BUTTON_LEFT;
    constexpr int INPUT_MOUSE_RIGHT = INPUT_MOUSE_BASE + MOUSE_BUTTON_RIGHT;
    constexpr int INPUT_MOUSE_MIDDLE = INPUT_MOUSE_BASE + MOUSE_BUTTON_MIDDLE;
    constexpr int INPUT_MOUSE_SIDE = INPUT_MOUSE_BASE + MOUSE_BUTTON_SIDE;
    constexpr int INPUT_MOUSE_EXTRA = INPUT_MOUSE_BASE + MOUSE_BUTTON_EXTRA;

    constexpr int KEYBIND_COUNT = 24;

    /// @brief Customizable key/mouse bindings for gameplay, ultimates, and demo backdoor keys.
    struct KeyBindings {
        int moveUp = KEY_W;
        int moveDown = KEY_S;
        int moveLeft = KEY_A;
        int moveRight = KEY_D;
        int shoot = INPUT_MOUSE_LEFT;
        int dash = KEY_SPACE;

        int ultWheel = KEY_LEFT_SHIFT;
        int ultCastPrimary = INPUT_MOUSE_RIGHT;
        int ultCastAlt = KEY_E;
        int ult1 = KEY_ONE;
        int ult2 = KEY_TWO;
        int ult3 = KEY_THREE;
        int ult4 = KEY_FOUR;

        int mute = KEY_M;
        int debug = KEY_F10;

        int demoSpawnChaser = KEY_F1;
        int demoGodMode = KEY_F2;
        int demoSpawnSniper = KEY_F3;
        int demoSpawnGuard = KEY_F4;
        int demoBossPhase2 = KEY_F5;
        int demoFullHealOrGuard = KEY_F6;
        int demoSpawnPickups = KEY_F7;
        int demoFullUlt = KEY_F8;
        int demoClearArena = KEY_F9;
    };

    /// @brief Persistent runtime audio, gameplay assist, and input configuration.
    struct GameSettings {
        float masterVolume = 0.80f;
        float musicVolume = 0.55f;
        float sfxVolume = 0.80f;
        bool muted = false;
        bool magnetAssist = false;
        KeyBindings keys{};
    };

    /// @brief Check whether a unified keyboard or mouse input is currently held down.
    inline bool IsInputDown(int code) {
        if (code <= 0) return false;
        if (code >= INPUT_MOUSE_BASE) {
            return IsMouseButtonDown(code - INPUT_MOUSE_BASE);
        }
        return IsKeyDown(code);
    }

    /// @brief Check whether a unified keyboard or mouse input was pressed this frame.
    inline bool IsInputPressed(int code) {
        if (code <= 0) return false;
        if (code >= INPUT_MOUSE_BASE) {
            return IsMouseButtonPressed(code - INPUT_MOUSE_BASE);
        }
        return IsKeyPressed(code);
    }

    /// @brief Convert a unified keyboard/mouse code into a short human-readable label.
    inline const char* GetInputDisplayName(int code) {
        switch (code) {
        case INPUT_MOUSE_LEFT:   return "LMB";
        case INPUT_MOUSE_RIGHT:  return "RMB";
        case INPUT_MOUSE_MIDDLE: return "MMB";
        case INPUT_MOUSE_SIDE:   return "MOUSE 4";
        case INPUT_MOUSE_EXTRA:  return "MOUSE 5";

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
        case KEY_KP_0: return "NUM 0"; case KEY_KP_1: return "NUM 1"; case KEY_KP_2: return "NUM 2";
        case KEY_KP_3: return "NUM 3"; case KEY_KP_4: return "NUM 4"; case KEY_KP_5: return "NUM 5";
        case KEY_KP_6: return "NUM 6"; case KEY_KP_7: return "NUM 7"; case KEY_KP_8: return "NUM 8";
        case KEY_KP_9: return "NUM 9";

        case KEY_F1:  return "F1";  case KEY_F2:  return "F2";  case KEY_F3:  return "F3";
        case KEY_F4:  return "F4";  case KEY_F5:  return "F5";  case KEY_F6:  return "F6";
        case KEY_F7:  return "F7";  case KEY_F8:  return "F8";  case KEY_F9:  return "F9";
        case KEY_F10: return "F10"; case KEY_F11: return "F11"; case KEY_F12: return "F12";

        case KEY_ESCAPE:        return "ESC";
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
        case KEY_CAPS_LOCK:     return "CAPS";
        case KEY_INSERT:        return "INS";
        case KEY_DELETE:        return "DEL";
        case KEY_HOME:          return "HOME";
        case KEY_END:           return "END";
        case KEY_PAGE_UP:       return "PGUP";
        case KEY_PAGE_DOWN:     return "PGDN";
        case KEY_UP:            return "UP";
        case KEY_DOWN:          return "DOWN";
        case KEY_LEFT:          return "LEFT";
        case KEY_RIGHT:         return "RIGHT";

        case KEY_COMMA:         return ",";
        case KEY_PERIOD:        return ".";
        case KEY_SLASH:         return "/";
        case KEY_SEMICOLON:     return ";";
        case KEY_APOSTROPHE:    return "'";
        case KEY_LEFT_BRACKET:  return "[";
        case KEY_RIGHT_BRACKET: return "]";
        case KEY_BACKSLASH:     return "\\";
        case KEY_MINUS:         return "-";
        case KEY_EQUAL:         return "=";
        case KEY_GRAVE:         return "`";
        default:                return "KEY";
        }
    }

    inline const char* GetKeyDisplayName(int code) {
        return GetInputDisplayName(code);
    }

    // ============================================================
    // Gameplay Balance Constants
    // ============================================================

    // Player stats
    constexpr float PLAYER_SPEED = 320.0f;
    constexpr float PLAYER_RADIUS = 16.0f;
    constexpr int PLAYER_MAX_HP = 100;
    constexpr int PLAYER_MAX_SHIELD_LAYERS = 1;
    constexpr float PLAYER_FIRE_COOLDOWN = 0.14f;
    constexpr float PLAYER_RAPID_FIRE_COOLDOWN = 0.085f;
    constexpr float PLAYER_HURT_INVULN = 0.6f;

    // Shield break blast
    constexpr float PLAYER_SHIELD_BREAK_INVULN = 1.6f;
    constexpr float PLAYER_SHIELD_BREAK_RADIUS = 175.0f;
    constexpr float PLAYER_SHIELD_BREAK_KNOCKBACK = 540.0f;
    constexpr float PLAYER_SHIELD_BREAK_KNOCK_TIME = 0.30f;
    constexpr float PLAYER_SHIELD_BREAK_WAVE_TIME = 0.35f;

    // Player bullets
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

    // Enemy 1: Chaser
    constexpr float CHASER_SPEED = 140.0f;
    constexpr float CHASER_RADIUS = 18.0f;
    constexpr int CHASER_MAX_HP = 40;
    constexpr int CHASER_CONTACT_DAMAGE = 15;
    constexpr int CHASER_SCORE = 100;
    constexpr float CHASER_KNOCKBACK_SPEED = 460.0f;
    constexpr float CHASER_KNOCKBACK_DURATION = 0.25f;

    // Enemy 2: Sniper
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

    // Boss: Apex Core
    constexpr float BOSS_POS_X = SCREEN_WIDTH * 0.5f;
    constexpr float BOSS_POS_Y = 138.0f;
    constexpr float BOSS_RADIUS = 96.0f;
    constexpr int BOSS_MAX_HP = 3000;
    constexpr int BOSS_CONTACT_DAMAGE = 25;
    constexpr int BOSS_SCORE = 5000;
    constexpr float BOSS_PATTERN_DURATION = 5.5f;
    constexpr int BOSS_BULLET_DAMAGE = 14;
    constexpr int BOSS_DROP_HP_STEP = 750;

    // Enemy 3: Shielded Guard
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

    // Field drops (Pickups)
    constexpr float PICKUP_RADIUS = 14.0f;
    constexpr float PICKUP_LIFETIME = 12.0f;
    constexpr int PICKUP_DROP_CHANCE_NORMAL = 25;
    constexpr int PICKUP_DROP_CHANCE_GUARD = 50;
    constexpr float PICKUP_MAGNET_RADIUS = 140.0f;
    constexpr float PICKUP_MAGNET_SPEED = 360.0f;
    constexpr int PICKUP_HEAL_AMOUNT = 20;
    constexpr float PICKUP_BUFF_DURATION = 8.0f;

    // Ultimate system
    constexpr float ULT_MAX_ENERGY = 100.0f;
    constexpr float ULT_ENERGY_ON_HIT = 2.2f;
    constexpr float ULT_ENERGY_ON_KILL = 12.0f;
    constexpr float ULT_PASSIVE_REGEN = 1.5f;
    constexpr float ULT_SWAP_COOLDOWN = 1.2f;
    constexpr float ULT_CAST_COOLDOWN = 6.0f;
    constexpr float ULT_WHEEL_TIME_SCALE = 0.12f;

    // Individual ultimate tuning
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

} // namespace PhantomDash