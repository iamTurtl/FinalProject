#include "ultimate.h"
#include "config.h"
#include <cmath>

static float PointToSegmentDist(Vector2 p, Vector2 a, Vector2 b) {
    Vector2 ab = { b.x - a.x, b.y - a.y };
    Vector2 ap = { p.x - a.x, p.y - a.y };
    float abLenSq = ab.x * ab.x + ab.y * ab.y;
    float t = 0.0f;
    if (abLenSq > 0.0001f) {
        t = (ap.x * ab.x + ap.y * ab.y) / abLenSq;
        if (t < 0.0f) t = 0.0f;
        if (t > 1.0f) t = 1.0f;
    }
    Vector2 closest = { a.x + ab.x * t, a.y + ab.y * t };
    float dx = p.x - closest.x;
    float dy = p.y - closest.y;
    return std::sqrt(dx * dx + dy * dy);
}

void InitUltimate(UltimateSystem& ult) {
    ult.selected = UltType::CHRONO_AEGIS;
    ult.energy = 0.0f;
    ult.maxEnergy = ULT_MAX_ENERGY;
    ult.swapCooldownTimer = 0.0f;
    ult.castCooldownTimer = 0.0f;

    ult.chronoTimer = 0.0f;
    ult.novaActive = false;
    ult.novaOrigin = { 0.0f, 0.0f };
    ult.novaRadius = 0.0f;
    ult.novaFlashTimer = 0.0f;

    ult.restoreVisualTimer = 0.0f;
    ult.restoreOrigin = { 0.0f, 0.0f };

    ult.laserTimer = 0.0f;
    ult.laserTickTimer = 0.0f;
}

void AddUltimateEnergy(UltimateSystem& ult, float amount) {
    ult.energy += amount;
    if (ult.energy > ult.maxEnergy) ult.energy = ult.maxEnergy;
}

void RefillUltimateForTest(UltimateSystem& ult) {
    ult.energy = ult.maxEnergy;
    ult.swapCooldownTimer = 0.0f;
    ult.castCooldownTimer = 0.0f;
}

float GetUltimateEnemyTimeScale(const UltimateSystem& ult) {
    return (ult.chronoTimer > 0.0f) ? ULT_CHRONO_TIME_SCALE : 1.0f;
}

bool IsUltimateChannelingLaser(const UltimateSystem& ult) {
    return ult.laserTimer > 0.0f;
}

static void CastSelectedUltimate(UltimateSystem& ult, Player& player,
    std::vector<Enemy>& enemies, std::vector<Pickup>& pickups,
    int& score) {
    ult.energy = 0.0f;
    ult.castCooldownTimer = ULT_CAST_COOLDOWN;

    if (ult.selected == UltType::CHRONO_AEGIS) {
        ult.chronoTimer = ULT_CHRONO_DURATION;
        if (player.ultInvulnTimer < ULT_CHRONO_DURATION) {
            player.ultInvulnTimer = ULT_CHRONO_DURATION;
        }
    }
    else if (ult.selected == UltType::NOVA_PULSE) {
        ult.novaActive = true;
        ult.novaOrigin = player.pos;
        ult.novaRadius = 20.0f;
        ult.novaFlashTimer = 0.35f;

        // 內圈衝擊波傷害：重創敵人、震碎護衛護盾、震退 Chaser
        for (auto& e : enemies) {
            if (!e.active) continue;
            float dx = e.pos.x - ult.novaOrigin.x;
            float dy = e.pos.y - ult.novaOrigin.y;
            float dist = std::sqrt(dx * dx + dy * dy);
            if (dist <= ULT_NOVA_BLAST_RADIUS + e.radius) {
                if (e.type == EnemyType::SHIELDED_GUARD && e.shieldHp > 0) {
                    e.shieldHp = 0;
                    e.shieldRegenTimer = GUARD_SHIELD_REGEN_TIME;
                    e.shieldFlashTimer = 0.2f;
                }
                if (e.type == EnemyType::CHASER) {
                    ApplyChaserKnockback(e, ult.novaOrigin);
                }

                e.hp -= ULT_NOVA_DAMAGE;
                e.hitFlashTimer = 0.14f;
                if (e.hp <= 0) {
                    e.active = false;
                    score += e.scoreValue;
                    if (e.type != EnemyType::BOSS) {
                        MaybeSpawnEnemyDrop(pickups, e.pos, e.type == EnemyType::SHIELDED_GUARD);
                    }
                }
            }
        }
    }
    else if (ult.selected == UltType::AEGIS_RESTORE) {
        player.hp = player.maxHp;
        player.shield = player.maxShield;
        if (player.ultInvulnTimer < ULT_RESTORE_INVULN) {
            player.ultInvulnTimer = ULT_RESTORE_INVULN;
        }
        ult.restoreVisualTimer = 0.8f;
        ult.restoreOrigin = player.pos;
    }
    else if (ult.selected == UltType::HYPER_LASER) {
        ult.laserTimer = ULT_LASER_DURATION;
        ult.laserTickTimer = 0.0f;
    }
}

void UpdateUltimate(UltimateSystem& ult, Player& player, std::vector<Bullet>& bullets,
    std::vector<Enemy>& enemies, std::vector<Pickup>& pickups,
    int& score, float dt) {
    // 1. 冷卻與被動回能
    if (ult.swapCooldownTimer > 0.0f) ult.swapCooldownTimer -= dt;
    if (ult.castCooldownTimer > 0.0f) ult.castCooldownTimer -= dt;
    if (ult.chronoTimer <= 0.0f && ult.laserTimer <= 0.0f) {
        AddUltimateEnergy(ult, ULT_PASSIVE_REGEN * dt);
    }

    // 2. 數字鍵 1–4 切換大招（觸發短切換 CD）
    bool channeling = (ult.laserTimer > 0.0f);
    if (!channeling && ult.swapCooldownTimer <= 0.0f) {
        int requested = -1;
        if (IsKeyPressed(KEY_ONE)) requested = 0;
        else if (IsKeyPressed(KEY_TWO)) requested = 1;
        else if (IsKeyPressed(KEY_THREE)) requested = 2;
        else if (IsKeyPressed(KEY_FOUR)) requested = 3;

        if (requested != -1 && static_cast<int>(ult.selected) != requested) {
            ult.selected = static_cast<UltType>(requested);
            ult.swapCooldownTimer = ULT_SWAP_COOLDOWN;
        }
    }

    // 3. 滑鼠右鍵或 E 施放大招（需能量滿且施放 CD 就緒）
    bool wantCast = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) || IsKeyPressed(KEY_E);
    if (wantCast && !channeling && ult.energy >= ult.maxEnergy && ult.castCooldownTimer <= 0.0f) {
        CastSelectedUltimate(ult, player, enemies, pickups, score);
    }

    // 4. 更新各招式進行中效果
    if (ult.chronoTimer > 0.0f) {
        ult.chronoTimer -= dt;
        if (ult.chronoTimer < 0.0f) ult.chronoTimer = 0.0f;
    }

    if (ult.novaFlashTimer > 0.0f) {
        ult.novaFlashTimer -= dt;
    }

    if (ult.novaActive) {
        ult.novaRadius += ULT_NOVA_EXPAND_SPEED * dt;

        // 衝擊波掃過之處清除所有敵方子彈
        for (auto& b : bullets) {
            if (!b.active || b.fromPlayer) continue;
            float dx = b.pos.x - ult.novaOrigin.x;
            float dy = b.pos.y - ult.novaOrigin.y;
            if (dx * dx + dy * dy <= ult.novaRadius * ult.novaRadius) {
                b.active = false;
            }
        }

        if (ult.novaRadius >= ULT_NOVA_MAX_RADIUS) {
            ult.novaActive = false;
        }
    }

    if (ult.restoreVisualTimer > 0.0f) {
        ult.restoreVisualTimer -= dt;
        ult.restoreOrigin = player.pos;
    }

    if (ult.laserTimer > 0.0f) {
        ult.laserTimer -= dt;
        ult.laserTickTimer -= dt;

        if (ult.laserTickTimer <= 0.0f) {
            ult.laserTickTimer = ULT_LASER_TICK;

            Vector2 start = {
                player.pos.x + player.aimDir.x * (player.radius + 10.0f),
                player.pos.y + player.aimDir.y * (player.radius + 10.0f)
            };
            Vector2 end = {
                start.x + player.aimDir.x * ULT_LASER_LENGTH,
                start.y + player.aimDir.y * ULT_LASER_LENGTH
            };

            // 雷射無視盾牌、直接穿透路徑上所有敵人
            for (auto& e : enemies) {
                if (!e.active) continue;
                float dist = PointToSegmentDist(e.pos, start, end);
                if (dist <= e.radius + ULT_LASER_HALF_WIDTH) {
                    if (e.type == EnemyType::SHIELDED_GUARD && e.shieldHp > 0) {
                        e.shieldHp -= ULT_LASER_TICK_DAMAGE;
                        e.shieldFlashTimer = 0.1f;
                        if (e.shieldHp <= 0) {
                            e.shieldHp = 0;
                            e.shieldRegenTimer = GUARD_SHIELD_REGEN_TIME;
                        }
                    }

                    e.hp -= ULT_LASER_TICK_DAMAGE;
                    e.hitFlashTimer = 0.07f;
                    if (e.hp <= 0) {
                        e.active = false;
                        score += e.scoreValue;
                        if (e.type != EnemyType::BOSS) {
                            MaybeSpawnEnemyDrop(pickups, e.pos, e.type == EnemyType::SHIELDED_GUARD);
                        }
                    }
                }
            }
        }
    }
}

void DrawUltimateBackdrop(const UltimateSystem& ult) {
    if (ult.chronoTimer > 0.0f) {
        DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(Color{ 40, 150, 255, 255 }, 0.14f));
        DrawRectangleLinesEx({ 4, 4, SCREEN_WIDTH - 8.0f, SCREEN_HEIGHT - 8.0f }, 5.0f, Fade(SKYBLUE, 0.7f));
    }
}

void DrawUltimateEffects(const UltimateSystem& ult, const Player& player) {
    // 1. Nova Pulse 內圈閃光與外擴清彈環
    if (ult.novaFlashTimer > 0.0f) {
        float alpha = (ult.novaFlashTimer / 0.35f) * 0.25f;
        DrawCircleV(ult.novaOrigin, ULT_NOVA_BLAST_RADIUS, Fade(ORANGE, alpha));
    }
    if (ult.novaActive) {
        DrawCircleLines(static_cast<int>(ult.novaOrigin.x), static_cast<int>(ult.novaOrigin.y),
            ult.novaRadius, GOLD);
        DrawCircleLines(static_cast<int>(ult.novaOrigin.x), static_cast<int>(ult.novaOrigin.y),
            ult.novaRadius - 5.0f, WHITE);
    }

    // 2. Aegis Restore 回復光環
    if (ult.restoreVisualTimer > 0.0f) {
        float progress = 1.0f - (ult.restoreVisualTimer / 0.8f);
        float ringR = player.radius + progress * 110.0f;
        float alpha = 1.0f - progress;
        DrawCircleV(ult.restoreOrigin, ringR * 0.55f, Fade(GREEN, alpha * 0.22f));
        DrawCircleLines(static_cast<int>(ult.restoreOrigin.x), static_cast<int>(ult.restoreOrigin.y),
            ringR, Fade(GREEN, alpha));
        DrawCircleLines(static_cast<int>(ult.restoreOrigin.x), static_cast<int>(ult.restoreOrigin.y),
            ringR * 0.75f, Fade(SKYBLUE, alpha));
    }

    // 3. Hyper Laser 穿透光束
    if (ult.laserTimer > 0.0f) {
        Vector2 start = {
            player.pos.x + player.aimDir.x * (player.radius + 10.0f),
            player.pos.y + player.aimDir.y * (player.radius + 10.0f)
        };
        Vector2 end = {
            start.x + player.aimDir.x * ULT_LASER_LENGTH,
            start.y + player.aimDir.y * ULT_LASER_LENGTH
        };

        float flicker = 4.0f * std::sin(static_cast<float>(GetTime()) * 55.0f);
        DrawLineEx(start, end, ULT_LASER_HALF_WIDTH * 2.5f + flicker, Fade(Color{ 60, 180, 255, 255 }, 0.38f));
        DrawLineEx(start, end, ULT_LASER_HALF_WIDTH * 1.4f + flicker * 0.5f, Color{ 100, 235, 255, 255 });
        DrawLineEx(start, end, ULT_LASER_HALF_WIDTH * 0.65f, WHITE);

        DrawCircleV(start, ULT_LASER_HALF_WIDTH * 1.15f, Fade(SKYBLUE, 0.75f));
        DrawCircleV(start, ULT_LASER_HALF_WIDTH * 0.6f, WHITE);
    }
}

void DrawUltimateHUD(const UltimateSystem& ult) {
    const char* names[4] = { "1:CHRONO", "2:NOVA", "3:RESTORE", "4:LASER" };
    const Color colors[4] = { SKYBLUE, ORANGE, GREEN, MAGENTA };

    const int slotW = 104;
    const int slotH = 34;
    const int gap = 8;
    const int totalW = slotW * 4 + gap * 3;
    const int startX = (SCREEN_WIDTH - totalW) / 2;
    const int slotY = SCREEN_HEIGHT - 54;

    // 能量條（在大招欄位正上方）
    const int barH = 14;
    const int barY = slotY - 22;
    float eRatio = ult.energy / ult.maxEnergy;
    bool ready = (ult.energy >= ult.maxEnergy && ult.castCooldownTimer <= 0.0f);

    DrawRectangle(startX, barY, totalW, barH, DARKGRAY);
    DrawRectangle(startX, barY, static_cast<int>(totalW * eRatio), barH,
        ready ? GOLD : Color{ 95, 175, 255, 255 });
    DrawRectangleLines(startX, barY, totalW, barH, WHITE);

    const char* statusText = nullptr;
    if (ult.castCooldownTimer > 0.0f) {
        statusText = TextFormat("ULTIMATE ENERGY %d%%  |  CAST CD: %.1fs",
            static_cast<int>(ult.energy), ult.castCooldownTimer);
    }
    else if (ready) {
        statusText = "ULTIMATE READY!  [Right-Click / E] to Cast";
    }
    else {
        statusText = TextFormat("ULTIMATE ENERGY: %d / 100", static_cast<int>(ult.energy));
    }
    int stW = MeasureText(statusText, 12);
    DrawText(statusText, startX + (totalW - stW) / 2, barY + 1, 12, ready ? BLACK : WHITE);

    // 4 個大招槽位
    for (int i = 0; i < 4; ++i) {
        int sx = startX + i * (slotW + gap);
        bool isSelected = (static_cast<int>(ult.selected) == i);

        Color bg = isSelected ? Fade(colors[i], 0.35f) : Fade(BLACK, 0.55f);
        DrawRectangle(sx, slotY, slotW, slotH, bg);
        DrawRectangleLinesEx({ static_cast<float>(sx), static_cast<float>(slotY),
                               static_cast<float>(slotW), static_cast<float>(slotH) },
            isSelected ? 2.5f : 1.0f,
            isSelected ? colors[i] : GRAY);

        int tw = MeasureText(names[i], 14);
        DrawText(names[i], sx + (slotW - tw) / 2, slotY + 10, 14, isSelected ? WHITE : LIGHTGRAY);

        // 切換 CD 遮罩（顯示在其他未選中槽位上）
        if (!isSelected && ult.swapCooldownTimer > 0.0f) {
            float ratio = ult.swapCooldownTimer / ULT_SWAP_COOLDOWN;
            DrawRectangle(sx, slotY, slotW, static_cast<int>(slotH * ratio), Fade(BLACK, 0.65f));
        }
    }

    if (ult.swapCooldownTimer > 0.0f) {
        DrawText(TextFormat("SWAP CD: %.1fs", ult.swapCooldownTimer), startX, slotY - 38, 13, LIGHTGRAY);
    }
}