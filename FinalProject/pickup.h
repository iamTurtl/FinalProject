/// @file pickup.h
/// @brief Collectible field drop entity class and spawning utilities.
#pragma once
#include "raylib.h"
#include "config.h"
#include "player.h"
#include <vector>

namespace PhantomDash {

    /// @brief Categories of temporary buffs and recovery drops in the arena.
    enum class PickupType {
        HEAL = 0,
        SHIELD = 1,
        RAPID_FIRE = 2,
        TWIN_SHOT = 3
    };

    /// @brief Collectible power-up entity dropped by defeated enemies or boss milestones.
    class Pickup : public Entity {
    private:
        PickupType type_{ PickupType::HEAL };
        float lifeTimer_{ PICKUP_LIFETIME };
        float animTime_{ 0.0f };

    public:
        Pickup() = default;

        /// @brief Construct a pickup clamped inside the playable arena.
        Pickup(PickupType type, Vector2 pos);

        /// @brief Update lifetime, optional magnetic pull, and player collection.
        /// @param player Reference to the player fighter.
        /// @param dt Frame delta time.
        /// @param magnetAssist True in Easy Mode to pull nearby drops toward the player.
        /// @return True if collected by the player on this frame.
        bool Update(Player& player, float dt, bool magnetAssist);

        /// @brief Render the glowing icon and tag for this drop.
        void Draw() const;

        PickupType GetType() const { return type_; }
        float GetLifeTimer() const { return lifeTimer_; }
    };

    /// @brief Spawn a specific pickup type at the given coordinates.
    void SpawnPickup(std::vector<Pickup>& pickups, PickupType type, Vector2 pos);

    /// @brief Spawn a uniformly random pickup at the given coordinates.
    void SpawnRandomPickup(std::vector<Pickup>& pickups, Vector2 pos);

    /// @brief Probabilistically drop a random pickup upon enemy defeat.
    void MaybeSpawnEnemyDrop(std::vector<Pickup>& pickups, Vector2 pos, bool isGuard = false);

    /// @brief Spawn all four pickup types spaced apart in a row for sandbox/demo showcase.
    void SpawnAllPickupsForTest(std::vector<Pickup>& pickups, Vector2 center);

    /// @brief Update all active pickups and prune expired/collected entries.
    /// @return Number of pickups collected by the player on this frame.
    int UpdatePickups(std::vector<Pickup>& pickups, Player& player, float dt, bool magnetAssist);

    /// @brief Render all active pickups.
    void DrawPickups(const std::vector<Pickup>& pickups);

} // namespace PhantomDash