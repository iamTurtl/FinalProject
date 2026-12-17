/// @file player.h
/// @brief Player fighter class with movement, Phantom Dash, shield, and weapon buffs.
#pragma once
#include "raylib.h"
#include "config.h"
#include "bullet.h"
#include <vector>

namespace PhantomDash {

    /// @brief Afterimage snapshot left behind during Phantom Dash.
    struct DashGhost {
        Vector2 pos{};
        Vector2 dir{};
        float alpha = 0.0f;
    };

    /// @brief Player-controlled starfighter entity.
    class Player : public Entity {
    private:
        Vector2 aimDir_{ 0.0f, -1.0f };
        int hp_{ PLAYER_MAX_HP };
        int maxHp_{ PLAYER_MAX_HP };

        int shieldLayers_{ PLAYER_MAX_SHIELD_LAYERS };
        int maxShieldLayers_{ PLAYER_MAX_SHIELD_LAYERS };
        float shieldBreakWaveTimer_{ 0.0f };
        Vector2 shieldBreakOrigin_{ 0.0f, 0.0f };

        float fireTimer_{ 0.0f };
        float rapidFireTimer_{ 0.0f };
        float twinShotTimer_{ 0.0f };

        bool isDashing_{ false };
        Vector2 dashDir_{ 0.0f, -1.0f };
        float dashTimer_{ 0.0f };
        float dashCooldownTimer_{ 0.0f };

        float invulnTimer_{ 0.0f };
        float ultInvulnTimer_{ 0.0f };

        float ultReadyPulseTimer_{ 0.0f };
        Color ultReadyColor_{ GOLD };

        std::vector<DashGhost> ghosts_;

        void DrawOverheadBars() const;

    public:
        /// @brief Construct and initialize player to default spawn state.
        Player();

        /// @brief Reset position, health, shield, buffs, and cooldowns for a new run.
        void Reset();

        /// @brief Update player aiming, movement, dashing, shooting, and buff timers.
        /// @param bullets Output bullet container when firing.
        /// @param keys Current customizable input bindings.
        /// @param moveDt Delta time for movement and dash motion.
        /// @param skillCdDt Delta time for weapon/dash cooldowns and buff durations.
        /// @param realDt Real-time delta for invulnerability and visual timers.
        /// @param allowShooting False while ultimate wheel or laser is active.
        /// @param ultReady True when ultimate energy is full and ready to cast.
        /// @param ultColor Accent color of the currently selected ultimate.
        void Update(std::vector<Bullet>& bullets, const KeyBindings& keys,
            float moveDt, float skillCdDt, float realDt,
            bool allowShooting = true, bool ultReady = false, Color ultColor = GOLD);

        /// @brief Render the starfighter, thruster flames, shield, dash ghosts, and overhead bars.
        void Draw() const;

        /// @brief Check whether player is currently immune to damage (dash or invuln frames).
        bool IsInvincible() const;

        /// @brief Apply incoming damage; absorbs hit if shield is active.
        /// @param amount Incoming damage value.
        /// @return True if the energy shield absorbed the hit and broke.
        bool TakeDamage(int amount);

        /// @brief Force-break the active shield (e.g., Boss Phase 2 shockwave).
        /// @return True if a shield layer was active and broken.
        bool ForceBreakShield();

        void Heal(int amount);
        void AddShield(int layers = 1);
        void FullRestore();
        void ApplyRapidFire(float duration);
        void ApplyTwinShot(float duration);

        void SetInvulnTimer(float duration) { invulnTimer_ = duration; }
        void SetUltInvuln(float duration) { ultInvulnTimer_ = duration; }
        void EnsureUltInvuln(float minDuration) {
            if (ultInvulnTimer_ < minDuration) ultInvulnTimer_ = minDuration;
        }

        /// @brief Clear lingering dash ghosts and invulnerability visuals during death/victory transitions.
        void ClearVisualEffects();

        Vector2 GetAimDir() const { return aimDir_; }
        int GetHp() const { return hp_; }
        int GetMaxHp() const { return maxHp_; }
        int GetShieldLayers() const { return shieldLayers_; }
        int GetMaxShieldLayers() const { return maxShieldLayers_; }
        float GetDashCooldownTimer() const { return dashCooldownTimer_; }
        float GetRapidFireTimer() const { return rapidFireTimer_; }
        float GetTwinShotTimer() const { return twinShotTimer_; }
        bool IsDashing() const { return isDashing_; }
        float GetUltInvulnTimer() const { return ultInvulnTimer_; }
    };

} // namespace PhantomDash