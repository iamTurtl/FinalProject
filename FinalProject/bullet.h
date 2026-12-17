/// @file bullet.h
/// @brief Projectile entity class and batch bullet management functions.
#pragma once
#include "raylib.h"
#include "config.h"
#include <vector>

namespace PhantomDash {

    /// @brief Represents a single player or enemy projectile in the arena.
    class Bullet : public Entity {
    private:
        Vector2 vel_{ 0.0f, 0.0f }; ///< Velocity vector (pixels/sec).
        float length_{ 12.0f };     ///< Visual bolt length along velocity direction.
        int damage_{ 10 };          ///< Damage dealt on hit.
        bool fromPlayer_{ false };  ///< True if fired by the player fighter.
        Color color_{ WHITE };      ///< Primary glow color.

    public:
        Bullet() = default;

        /// @brief Construct a projectile moving along a normalized direction.
        Bullet(Vector2 origin, Vector2 dir, float speed, float radius,
            float length, int damage, bool fromPlayer, Color color);

        /// @brief Advance projectile position and deactivate if outside screen bounds.
        void Update(float dt);

        /// @brief Render projectile as a glowing energy bolt or orb.
        void Draw() const;

        bool IsFromPlayer() const { return fromPlayer_; }
        int GetDamage() const { return damage_; }
        Color GetColor() const { return color_; }
    };

    /// @brief Spawn a new projectile into the active bullet container.
    void SpawnBullet(std::vector<Bullet>& bullets, Vector2 origin, Vector2 dir,
        float speed, float radius, float length, int damage,
        bool fromPlayer, Color color);

    /// @brief Update all active bullets and remove inactive projectiles.
    void UpdateBullets(std::vector<Bullet>& bullets, float dt);

    /// @brief Render all active bullets.
    void DrawBullets(const std::vector<Bullet>& bullets);

} // namespace PhantomDash