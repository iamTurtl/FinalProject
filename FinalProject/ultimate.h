/// @file ultimate.h
/// @brief Tactical 4-ability ultimate system with dual-timescale slow-mo wheel.
#pragma once
#include "raylib.h"
#include "config.h"
#include "player.h"
#include "bullet.h"
#include "enemy.h"
#include "pickup.h"
#include <vector>

namespace PhantomDash {

    /// @brief Available tactical ultimate abilities selectable via hotkeys or wheel.
    enum class UltType {
        CHRONO_AEGIS = 0,  ///< 1 (Up): Slow-motion + invulnerability.
        NOVA_PULSE = 1,    ///< 2 (Right): Screen-wide bullet clear & shield shatter.
        AEGIS_RESTORE = 2, ///< 3 (Down): Full HP/shield recovery + invulnerability.
        HYPER_LASER = 3    ///< 4 (Left): Piercing continuous plasma beam.
    };

    /// @brief Manages ultimate energy, cooldowns, tactical slow-mo wheel, and active ability effects.
    class UltimateSystem {
    private:
        UltType selected_{ UltType::CHRONO_AEGIS };
        float energy_{ 0.0f };
        float maxEnergy_{ ULT_MAX_ENERGY };

        float swapCooldownTimer_{ 0.0f };
        float castCooldownTimer_{ 0.0f };

        bool wheelOpen_{ false };
        Vector2 wheelCenter_{ SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT * 0.5f };
        int wheelHoverIndex_{ -1 };

        float chronoTimer_{ 0.0f };

        bool novaActive_{ false };
        Vector2 novaOrigin_{ 0.0f, 0.0f };
        float novaRadius_{ 0.0f };
        float novaFlashTimer_{ 0.0f };

        float restoreTimer_{ 0.0f };
        float restoreVisualTimer_{ 0.0f };
        Vector2 restoreOrigin_{ 0.0f, 0.0f };

        float laserTimer_{ 0.0f };
        float laserTickTimer_{ 0.0f };

        void CastSelected(Player& player, std::vector<Enemy>& enemies,
            std::vector<Pickup>& pickups, int& score);

    public:
        UltimateSystem();

        /// @brief Reset ultimate energy, selection, cooldowns, and active visual effects.
        void Reset();

        /// @brief Add energy toward 100% charge (ignored while a channeled ultimate is active).
        void AddEnergy(float amount);

        /// @brief Instantly refill ultimate energy and clear cooldowns (sandbox/demo backdoor).
        void RefillForTest();

        /// @brief Immediately clear lingering active visuals (used during death/victory transitions).
        void ClearVisualEffects();

        /// @brief Handle hold-to-open tactical slow-mo wheel input and mouse directional selection.
        void UpdateWheelInput(const KeyBindings& keys);

        /// @brief Update cooldowns, passive regen, hotkey switching, casting, and active ability physics.
        void Update(Player& player, std::vector<Bullet>& bullets,
            std::vector<Enemy>& enemies, std::vector<Pickup>& pickups,
            const KeyBindings& keys, int& score, float activeDt, float cdDt,
            bool allowCast = true);

        /// @brief Render full-screen Chrono Aegis slow-motion tint backdrop.
        void DrawBackdrop() const;

        /// @brief Render world-space ability effects (Nova shockwave, Restore rings, Hyper Laser beam).
        void DrawEffects(const Player& player) const;

        /// @brief Render bottom-center energy bar and 4 ultimate ability slots.
        void DrawHUD(const KeyBindings& keys) const;

        /// @brief Render the radial slow-motion selection wheel overlay when open.
        void DrawWheel() const;

        float GetTimeScale() const;
        bool IsActive() const;
        bool IsReady() const;
        bool IsChronoActive() const { return chronoTimer_ > 0.0f; }
        bool IsNovaActive() const { return novaActive_; }
        bool IsRestoreActive() const { return restoreTimer_ > 0.0f; }
        bool IsChannelingLaser() const { return laserTimer_ > 0.0f; }
        bool IsWheelOpen() const { return wheelOpen_; }
        Color GetSelectedColor() const;
    };

} // namespace PhantomDash