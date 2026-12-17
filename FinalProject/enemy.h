/// @file enemy.h
/// @brief Enemy entity class (Chaser, Sniper, Shielded Guard, Boss) and merged-shield logic.
#pragma once
#include "raylib.h"
#include "config.h"
#include "bullet.h"
#include <vector>

namespace PhantomDash {

    /// @brief Enemy archetypes in the arena.
    enum class EnemyType {
        CHASER,
        SNIPER,
        SHIELDED_GUARD,
        BOSS
    };

    /// @brief Represents any hostile unit in the arena, inheriting base hitbox/position from Entity.
    class Enemy : public Entity {
    private:
        EnemyType type_{ EnemyType::CHASER };
        Vector2 facingDir_{ 0.0f, 1.0f };
        float speed_{ 0.0f };
        int hp_{ 1 };
        int maxHp_{ 1 };
        int contactDamage_{ 10 };
        int scoreValue_{ 100 };

        float shootTimer_{ 0.0f };
        float hitFlashTimer_{ 0.0f };
        float animTime_{ 0.0f };

        // Knockback state
        Vector2 knockbackVel_{ 0.0f, 0.0f };
        float knockbackTimer_{ 0.0f };

        // Shielded Guard orbit and energy shield state
        int shieldHp_{ 0 };
        int maxShieldHp_{ 0 };
        float shieldRegenTimer_{ 0.0f };
        float shieldFlashTimer_{ 0.0f };
        float guardOrbitAngle_{ 0.0f };
        float guardCurrentRadius_{ 0.0f };

        // Sniper charge/lock state
        bool isCharging_{ false };
        bool aimLocked_{ false };

        // Boss phase & pattern state
        int bossPhase_{ 1 };
        int bossPattern_{ 0 };
        float phase2TransitionTimer_{ 0.0f };
        bool phase2ShockwavePending_{ false };
        float patternTimer_{ 0.0f };
        float patternAngle_{ 0.0f };
        float visualAngle_{ 0.0f };

        void StepKnockback(float dt);
        void UpdateSniper(const Vector2& playerPos, std::vector<Bullet>& bullets, float dt);
        void UpdateGuard(const Vector2& playerPos, float targetAngle, float dt);
        void UpdateBoss(const Vector2& playerPos, std::vector<Bullet>& bullets, float dt);

        void DrawShieldArc() const;
        void DrawChaserModel() const;
        void DrawSniperModel() const;
        void DrawGuardModel(bool bossAlive, bool mergedShield) const;
        void DrawBossModel() const;

    public:
        /// @brief Construct an enemy of the specified archetype.
        Enemy(EnemyType type, Vector2 pos, int existingGuards = 0);

        /// @brief Advance AI movement, shooting, shield regeneration, and boss patterns.
        void Update(const Vector2& playerPos, std::vector<Bullet>& bullets,
            float dt, float guardTargetAngle = 0.0f);

        /// @brief Render the enemy model, health bar, and individual shield arc if unmerged.
        void Draw(bool bossAlive, bool mergedShield) const;

        /// @brief Apply knockback impulse away from a source point (affects Chaser and Sniper).
        void ApplyKnockback(Vector2 fromPos,
            float speed = CHASER_KNOCKBACK_SPEED,
            float duration = CHASER_KNOCKBACK_DURATION);

        /// @brief Check whether this enemy is currently immune to damage (Boss transition/dying).
        bool IsInvulnerable() const;

        /// @brief Deal direct hull damage to this enemy.
        /// @return True if a non-boss enemy was destroyed on this hit (Boss clamps HP to 0 for death sequence).
        bool TakeDamage(int damage, float flashDuration = 0.08f);

        /// @brief Attempt to intercept a player projectile with a single Guard's directional arc shield.
        bool TryBlockWithShield(Vector2 bulletPos, int damage);

        /// @brief Apply direct damage to a single Guard's shield (e.g., Hyper Laser).
        void DamageShield(int damage);

        /// @brief Immediately shatter this Guard's shield and start its regeneration timer.
        void BreakShield();

        /// @brief Synchronize shared shield HP pool across linked Guards.
        void SetMergedShieldHp(int hp, bool flash = true);

        /// @brief Force Boss HP to 50% to trigger Phase 2 Overdrive (demo backdoor).
        void ForcePhase2();

        /// @brief Consume the pending Phase 2 transition shockwave trigger flag.
        bool ConsumePhase2Shockwave();

        EnemyType GetType() const { return type_; }
        int GetHp() const { return hp_; }
        int GetMaxHp() const { return maxHp_; }
        int GetContactDamage() const { return contactDamage_; }
        int GetScoreValue() const { return scoreValue_; }
        int GetShieldHp() const { return shieldHp_; }
        int GetMaxShieldHp() const { return maxShieldHp_; }
        float GetShieldFlashTimer() const { return shieldFlashTimer_; }
        float GetGuardOrbitAngle() const { return guardOrbitAngle_; }
        int GetBossPhase() const { return bossPhase_; }
    };

    /// @brief Spawn a melee Chaser enemy at the given position.
    void SpawnChaser(std::vector<Enemy>& enemies, Vector2 pos);

    /// @brief Spawn a ranged Sniper enemy at the given position.
    void SpawnSniper(std::vector<Enemy>& enemies, Vector2 pos);

    /// @brief Spawn a Shielded Guard orbiting the Boss.
    void SpawnBossGuard(std::vector<Enemy>& enemies);

    /// @brief Spawn the Apex Core Boss at the top of the arena.
    void SpawnBoss(std::vector<Enemy>& enemies);

    /// @brief Spawn an enemy of the given type at a random arena edge (or Boss/Guard default anchor).
    void SpawnEnemyAtEdge(std::vector<Enemy>& enemies, EnemyType type);

    /// @brief Check whether two active Shielded Guards currently form a linked mega-shield.
    bool HasMergedGuardShield(const std::vector<Enemy>& enemies);

    /// @brief Deduct damage from the shared merged shield pool; shatters and regens both simultaneously.
    void DamageMergedGuardShield(std::vector<Enemy>& enemies, int damage);

    /// @brief Shatter all active Guard shields simultaneously (e.g., Nova Pulse).
    void BreakMergedGuardShield(std::vector<Enemy>& enemies);

    /// @brief Test and block a player projectile against the merged mega-shield arc.
    bool TryBlockWithMergedShield(std::vector<Enemy>& enemies, Vector2 bulletPos, int damage);

    /// @brief Locate the active Boss instance if present.
    Enemy* FindActiveBoss(std::vector<Enemy>& enemies);
    const Enemy* FindActiveBoss(const std::vector<Enemy>& enemies);

    /// @brief Update all active enemies, balance merged shields, and prune destroyed enemies.
    void UpdateEnemies(std::vector<Enemy>& enemies, const Vector2& playerPos,
        std::vector<Bullet>& bullets, float dt);

    /// @brief Render all active enemies and the linked mega-shield arc when active.
    void DrawEnemies(const std::vector<Enemy>& enemies);

} // namespace PhantomDash