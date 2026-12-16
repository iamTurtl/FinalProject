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

    ult.wheelOpen = false;
    ult.wheelCenter = { SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT * 0.5f };
    ult.wheelHoverIndex = -1;

    ult.chronoTimer = 0.0f;
    ult.novaActive = false;
    ult.novaOrigin = { 0.0f, 0.0f };
    ult.novaRadius = 0.0f;
    ult.novaFlashTimer = 0.0f;

    ult.restoreTimer = 0.0f;
    ult.restoreVisualTimer = 0.0f;
    ult.restoreOrigin = { 0.0f, 0.0f };

    ult.laserTimer = 0.0f;
    ult.laserTickTimer = 0.0f;
}

bool IsUltimateActive(const UltimateSystem& ult) {
    return (ult.chronoTimer > 0.0f) || (ult.restoreTimer > 0.0f) || (ult.laserTimer > 0.0f);
}

bool IsUltimateReady(const UltimateSystem& ult) {
    return !IsUltimateActive(ult) && (ult.energy >= ult.maxEnergy) && (ult.castCooldownTimer <= 0.0f);
}

Color GetSelectedUltimateColor(const UltimateSystem& ult) {
    if (ult.selected == UltType::CHRONO_AEGIS) return SKYBLUE;
    if (ult.selected == UltType::NOVA_PULSE) return ORANGE;
    if (ult.selected == UltType::AEGIS_RESTORE) return GREEN;
    return MAGENTA;
}

void AddUltimateEnergy(UltimateSystem& ult, float amount) {
    if (IsUltimateActive(ult)) return;
    ult.energy += amount;
    if (ult.energy > ult.maxEnergy) ult.energy = ult.maxEnergy;
}

void RefillUltimateForTest(UltimateSystem& ult) {
    ult.chronoTimer = 0.0f;
    ult.restoreTimer = 0.0f;
    ult.laserTimer = 0.0f;
    ult.energy = ult.maxEnergy;
    ult.swapCooldownTimer = 0.0f;
    ult.castCooldownTimer = 0.0f;
}

float GetUltimateTimeScale(const UltimateSystem& ult) {
    return (ult.chronoTimer > 0.0f) ? ULT_CHRONO_TIME_SCALE : 1.0f;
}

bool IsUltimateChannelingLaser(const UltimateSystem& ult) {
    return ult.laserTimer > 0.0f;
}

bool IsUltimateWheelOpen(const UltimateSystem& ult) {
    return ult.wheelOpen;
}

void UpdateUltimateWheelInput(UltimateSystem& ult, const KeyBindings& keys) {
    bool active = IsUltimateActive(ult);
    bool wheelPressed = IsInputPressed(keys.ultWheel) ||
        (keys.ultWheel == KEY_LEFT_SHIFT && IsKeyPressed(KEY_RIGHT_SHIFT));
    bool wheelDown = IsInputDown(keys.ultWheel) ||
        (keys.ultWheel == KEY_LEFT_SHIFT && IsKeyDown(KEY_RIGHT_SHIFT));

    if (!ult.wheelOpen) {
        if (!active && wheelPressed) {
            ult.wheelOpen = true;
            Vector2 m = GetMousePosition();
            if (m.x < 175.0f) m.x = 175.0f;
            if (m.x > SCREEN_WIDTH - 175.0f) m.x = SCREEN_WIDTH - 175.0f;
            if (m.y < 145.0f) m.y = 145.0f;
            if (m.y > SCREEN_HEIGHT - 145.0f) m.y = SCREEN_HEIGHT - 145.0f;
            ult.wheelCenter = m;
            ult.wheelHoverIndex = -1;
        }
        return;
    }

    Vector2 m = GetMousePosition();
    float dx = m.x - ult.wheelCenter.x;
    float dy = m.y - ult.wheelCenter.y;
    float dist = std::sqrt(dx * dx + dy * dy);

    if (dist < 22.0f) {
        ult.wheelHoverIndex = -1;
    }
    else if (std::fabs(dy) >= std::fabs(dx)) {
        ult.wheelHoverIndex = (dy < 0.0f) ? 0 : 2;
    }
    else {
        ult.wheelHoverIndex = (dx >= 0.0f) ? 1 : 3;
    }

    if (!wheelDown) {
        if (ult.wheelHoverIndex != -1 && ult.swapCooldownTimer <= 0.0f) {
            if (static_cast<int>(ult.selected) != ult.wheelHoverIndex) {
                ult.selected = static_cast<UltType>(ult.wheelHoverIndex);
                ult.swapCooldownTimer = ULT_SWAP_COOLDOWN;
            }
        }
        ult.wheelOpen = false;
        ult.wheelHoverIndex = -1;
    }
}

static void CastSelectedUltimate(UltimateSystem& ult, Player& player,
    std::vector<Enemy>& enemies, std::vector<Pickup>& pickups,
    int& score) {
    if (ult.selected == UltType::CHRONO_AEGIS) {
        ult.chronoTimer = ULT_CHRONO_DURATION;
        if (player.ultInvulnTimer < ULT_CHRONO_DURATION) {
            player.ultInvulnTimer = ULT_CHRONO_DURATION;
        }
    }
    else if (ult.selected == UltType::NOVA_PULSE) {
        ult.energy = 0.0f;
        ult.castCooldownTimer = ULT_CAST_COOLDOWN;

        ult.novaActive = true;
        ult.novaOrigin = player.pos;
        ult.novaRadius = 20.0f;
        ult.novaFlashTimer = 0.35f;

        for (auto& e : enemies) {
            if (!e.active || IsEnemyInvulnerable(e)) continue;
            float dx = e.pos.x - ult.novaOrigin.x;
            float dy = e.pos.y - ult.novaOrigin.y;
            float dist = std::sqrt(dx * dx + dy * dy);
            if (dist <= ULT_NOVA_BLAST_RADIUS + e.radius) {
                if (e.type == EnemyType::SHIELDED_GUARD && e.shieldHp > 0) {
                    if (HasMergedGuardShield(enemies)) {
                        BreakMergedGuardShield(enemies);
                    }
                    else {
                        e.shieldHp = 0;
                        e.shieldRegenTimer = GUARD_SHIELD_REGEN_TIME;
                        e.shieldFlashTimer = 0.2f;
                    }
                }
                ApplyEnemyKnockback(e, ult.novaOrigin, CHASER_KNOCKBACK_SPEED, CHASER_KNOCKBACK_DURATION);

                e.hp -= ULT_NOVA_DAMAGE;
                e.hitFlashTimer = 0.14f;
                if (e.hp <= 0) {
                    if (e.type == EnemyType::BOSS) {
                        e.hp = 0;
                    }
                    else {
                        e.active = false;
                        score += e.scoreValue;
                        MaybeSpawnEnemyDrop(pickups, e.pos, e.type == EnemyType::SHIELDED_GUARD);
                    }
                }
            }
        }
    }
    else if (ult.selected == UltType::AEGIS_RESTORE) {
        player.hp = player.maxHp;
        player.shieldLayers = player.maxShieldLayers;
        ult.restoreTimer = ULT_RESTORE_INVULN;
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
    const KeyBindings& keys, int& score, float activeDt, float cdDt,
    bool allowCast) {
    if (ult.swapCooldownTimer > 0.0f) ult.swapCooldownTimer -= cdDt;
    if (ult.castCooldownTimer > 0.0f) ult.castCooldownTimer -= cdDt;
    if (ult.swapCooldownTimer < 0.0f) ult.swapCooldownTimer = 0.0f;
    if (ult.castCooldownTimer < 0.0f) ult.castCooldownTimer = 0.0f;

    bool active = IsUltimateActive(ult);
    if (activeDt > 0.0f && !active && ult.castCooldownTimer <= 0.0f) {
        AddUltimateEnergy(ult, ULT_PASSIVE_REGEN * activeDt);
    }

    if (!active && !ult.wheelOpen && ult.swapCooldownTimer <= 0.0f) {
        int requested = -1;
        if (IsInputPressed(keys.ult1)) requested = 0;
        else if (IsInputPressed(keys.ult2)) requested = 1;
        else if (IsInputPressed(keys.ult3)) requested = 2;
        else if (IsInputPressed(keys.ult4)) requested = 3;

        if (requested != -1 && static_cast<int>(ult.selected) != requested) {
            ult.selected = static_cast<UltType>(requested);
            ult.swapCooldownTimer = ULT_SWAP_COOLDOWN;
        }
    }

    bool wantCast = IsInputPressed(keys.ultCastPrimary) || IsInputPressed(keys.ultCastAlt);
    if (allowCast && wantCast && !ult.wheelOpen && IsUltimateReady(ult)) {
        CastSelectedUltimate(ult, player, enemies, pickups, score);
    }

    if (activeDt <= 0.0f) return;

    if (ult.chronoTimer > 0.0f) {
        ult.chronoTimer -= activeDt;
        if (ult.chronoTimer <= 0.0f) {
            ult.chronoTimer = 0.0f;
            ult.energy = 0.0f;
            ult.castCooldownTimer = ULT_CAST_COOLDOWN;
        }
    }

    if (ult.restoreTimer > 0.0f) {
        ult.restoreTimer -= activeDt;
        if (player.ultInvulnTimer < ult.restoreTimer) {
            player.ultInvulnTimer = ult.restoreTimer;
        }
        if (ult.restoreTimer <= 0.0f) {
            ult.restoreTimer = 0.0f;
            player.ultInvulnTimer = 0.0f;
            ult.energy = 0.0f;
            ult.castCooldownTimer = ULT_CAST_COOLDOWN;
        }
    }

    if (ult.novaFlashTimer > 0.0f) {
        ult.novaFlashTimer -= activeDt;
    }

    if (ult.novaActive) {
        ult.novaRadius += ULT_NOVA_EXPAND_SPEED * activeDt;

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
        ult.restoreVisualTimer -= activeDt;
        ult.restoreOrigin = player.pos;
    }

    if (ult.laserTimer > 0.0f) {
        ult.laserTimer -= activeDt;
        ult.laserTickTimer -= activeDt;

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

            bool mergedShieldHitThisTick = false;
            for (auto& e : enemies) {
                if (!e.active || IsEnemyInvulnerable(e)) continue;
                float dist = PointToSegmentDist(e.pos, start, end);
                if (dist <= e.radius + ULT_LASER_HALF_WIDTH) {
                    if (e.type == EnemyType::SHIELDED_GUARD && e.shieldHp > 0) {
                        if (HasMergedGuardShield(enemies)) {
                            if (!mergedShieldHitThisTick) {
                                DamageMergedGuardShield(enemies, ULT_LASER_TICK_DAMAGE);
                                mergedShieldHitThisTick = true;
                            }
                        }
                        else {
                            e.shieldHp -= ULT_LASER_TICK_DAMAGE;
                            e.shieldFlashTimer = 0.1f;
                            if (e.shieldHp <= 0) {
                                e.shieldHp = 0;
                                e.shieldRegenTimer = GUARD_SHIELD_REGEN_TIME;
                            }
                        }
                    }

                    e.hp -= ULT_LASER_TICK_DAMAGE;
                    e.hitFlashTimer = 0.07f;
                    if (e.hp <= 0) {
                        if (e.type == EnemyType::BOSS) {
                            e.hp = 0;
                        }
                        else {
                            e.active = false;
                            score += e.scoreValue;
                            MaybeSpawnEnemyDrop(pickups, e.pos, e.type == EnemyType::SHIELDED_GUARD);
                        }
                    }
                }
            }
        }

        if (ult.laserTimer <= 0.0f) {
            ult.laserTimer = 0.0f;
            ult.energy = 0.0f;
            ult.castCooldownTimer = ULT_CAST_COOLDOWN;
        }
    }
}

void DrawUltimateBackdrop(const UltimateSystem& ult) {
    if (ult.chronoTimer > 0.0f) {
        DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(Color{ 40, 150, 255, 255 }, 0.15f));
        DrawRectangleLinesEx({ 4, 4, SCREEN_WIDTH - 8.0f, SCREEN_HEIGHT - 8.0f }, 5.0f, Fade(SKYBLUE, 0.75f));
    }
}

void DrawUltimateEffects(const UltimateSystem& ult, const Player& player) {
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

void DrawUltimateHUD(const UltimateSystem& ult, const KeyBindings& keys) {
    const int ultKeys[4] = { keys.ult1, keys.ult2, keys.ult3, keys.ult4 };
    const char* shortNames[4] = { "CHRONO", "NOVA", "RESTORE", "LASER" };
    const Color colors[4] = { SKYBLUE, ORANGE, GREEN, MAGENTA };

    const int slotW = 124;
    const int slotH = 34;
    const int gap = 8;
    const int totalW = slotW * 4 + gap * 3;
    const int startX = (SCREEN_WIDTH - totalW) / 2;
    const int slotY = SCREEN_HEIGHT - 54;

    const int barH = 16;
    const int barY = slotY - 24;

    bool active = IsUltimateActive(ult);
    bool ready = IsUltimateReady(ult);

    float eRatio = ult.energy / ult.maxEnergy;
    Color barColor = ready ? GOLD : Color{ 95, 175, 255, 255 };
    const char* statusText = nullptr;

    if (ult.chronoTimer > 0.0f) {
        eRatio = ult.chronoTimer / ULT_CHRONO_DURATION;
        barColor = SKYBLUE;
        statusText = TextFormat("CHRONO ACTIVE: %.1fs", ult.chronoTimer);
    }
    else if (ult.restoreTimer > 0.0f) {
        eRatio = ult.restoreTimer / ULT_RESTORE_INVULN;
        barColor = GREEN;
        statusText = TextFormat("RESTORE INVULN: %.1fs", ult.restoreTimer);
    }
    else if (ult.laserTimer > 0.0f) {
        eRatio = ult.laserTimer / ULT_LASER_DURATION;
        barColor = MAGENTA;
        statusText = TextFormat("HYPER LASER: %.1fs", ult.laserTimer);
    }
    else if (ult.castCooldownTimer > 0.0f) {
        statusText = TextFormat("ULTIMATE ENERGY %d%%  |  CAST CD: %.1fs",
            static_cast<int>(ult.energy), ult.castCooldownTimer);
    }
    else if (ready) {
        statusText = TextFormat("ULT READY! [%s / %s] Cast  |  [Hold %s] Wheel",
            GetInputDisplayName(keys.ultCastPrimary),
            GetInputDisplayName(keys.ultCastAlt),
            GetInputDisplayName(keys.ultWheel));
    }
    else {
        statusText = TextFormat("ULT ENERGY: %d / 100  |  [Hold %s] Wheel",
            static_cast<int>(ult.energy),
            GetInputDisplayName(keys.ultWheel));
    }

    if (eRatio < 0.0f) eRatio = 0.0f;
    if (eRatio > 1.0f) eRatio = 1.0f;

    DrawRectangle(startX, barY, totalW, barH, DARKGRAY);
    DrawRectangle(startX, barY, static_cast<int>(totalW * eRatio), barH, barColor);
    DrawRectangleLines(startX, barY, totalW, barH, WHITE);

    int stW = MeasureGameText(statusText, 12);
    Color textCol = (ready || active) ? BLACK : WHITE;
    if (active && eRatio < 0.35f) textCol = WHITE;
    DrawGameText(statusText, startX + (totalW - stW) / 2, barY + 2, 12, textCol);

    for (int i = 0; i < 4; ++i) {
        int sx = startX + i * (slotW + gap);
        bool isSelected = (static_cast<int>(ult.selected) == i);

        Color bg = isSelected ? Fade(colors[i], 0.35f) : Fade(BLACK, 0.55f);
        DrawRectangle(sx, slotY, slotW, slotH, bg);
        DrawRectangleLinesEx({ static_cast<float>(sx), static_cast<float>(slotY),
                               static_cast<float>(slotW), static_cast<float>(slotH) },
            isSelected ? 2.5f : 1.0f,
            isSelected ? colors[i] : GRAY);

        const char* label = TextFormat("%s:%s", GetInputDisplayName(ultKeys[i]), shortNames[i]);
        int fontSize = 13;
        int tw = MeasureGameText(label, fontSize);
        if (tw > slotW - 10) {
            fontSize = 11;
            tw = MeasureGameText(label, fontSize);
        }
        DrawGameText(label, sx + (slotW - tw) / 2, slotY + (slotH - fontSize) / 2,
            fontSize, isSelected ? WHITE : LIGHTGRAY);

        if (!isSelected && (ult.swapCooldownTimer > 0.0f || active)) {
            float ratio = active ? 1.0f : (ult.swapCooldownTimer / ULT_SWAP_COOLDOWN);
            DrawRectangle(sx, slotY, slotW, static_cast<int>(slotH * ratio), Fade(BLACK, 0.65f));
        }
    }

    if (ult.swapCooldownTimer > 0.0f && !active) {
        DrawGameText(TextFormat("SWAP CD: %.1fs", ult.swapCooldownTimer), startX, slotY - 40, 13, LIGHTGRAY);
    }
}

void DrawUltimateWheel(const UltimateSystem& ult) {
    if (!ult.wheelOpen) return;

    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(BLACK, 0.28f));

    const Vector2 c = ult.wheelCenter;
    const Vector2 offsets[4] = {
        { 0.0f, -84.0f },
        { 112.0f, 0.0f },
        { 0.0f, 84.0f },
        { -112.0f, 0.0f }
    };
    const char* titles[4] = { "CHRONO", "NOVA", "RESTORE", "LASER" };
    const char* subs[4] = { "Slow-Mo", "Clear Wave", "Heal+Invuln", "Pierce Beam" };
    const Color colors[4] = { SKYBLUE, ORANGE, GREEN, MAGENTA };

    Vector2 m = GetMousePosition();
    Color pointerColor = (ult.wheelHoverIndex >= 0) ? colors[ult.wheelHoverIndex] : GRAY;
    DrawLineEx(c, m, 2.5f, Fade(pointerColor, 0.8f));

    DrawCircleLines(static_cast<int>(c.x), static_cast<int>(c.y), 86.0f, Fade(WHITE, 0.22f));

    const int cardW = 112;
    const int cardH = 44;
    for (int i = 0; i < 4; ++i) {
        Vector2 pos = { c.x + offsets[i].x, c.y + offsets[i].y };
        bool hovered = (ult.wheelHoverIndex == i);
        bool current = (static_cast<int>(ult.selected) == i);

        DrawLineEx(c, pos, hovered ? 3.0f : 1.5f, hovered ? colors[i] : Fade(GRAY, 0.35f));

        int rx = static_cast<int>(pos.x - cardW * 0.5f);
        int ry = static_cast<int>(pos.y - cardH * 0.5f);
        Color bg = hovered ? Fade(colors[i], 0.45f) : (current ? Fade(colors[i], 0.22f) : Fade(Color{ 18, 22, 32, 255 }, 0.92f));
        Color border = hovered ? WHITE : (current ? colors[i] : GRAY);

        DrawRectangle(rx, ry, cardW, cardH, bg);
        DrawRectangleLinesEx({ static_cast<float>(rx), static_cast<float>(ry),
                               static_cast<float>(cardW), static_cast<float>(cardH) },
            hovered ? 3.0f : 1.5f, border);

        int tw = MeasureGameText(titles[i], 15);
        DrawGameText(titles[i], static_cast<int>(pos.x) - tw / 2, ry + 5, 15, WHITE);
        int sw = MeasureGameText(subs[i], 11);
        DrawGameText(subs[i], static_cast<int>(pos.x) - sw / 2, ry + 25, 11, hovered ? WHITE : LIGHTGRAY);
    }

    DrawCircleV(c, 26.0f, Fade(Color{ 18, 22, 32, 255 }, 0.95f));
    DrawCircleLines(static_cast<int>(c.x), static_cast<int>(c.y), 26.0f,
        (ult.swapCooldownTimer > 0.0f) ? RED : WHITE);

    if (ult.swapCooldownTimer > 0.0f) {
        const char* cdTxt = TextFormat("%.1fs", ult.swapCooldownTimer);
        int w = MeasureGameText(cdTxt, 13);
        DrawGameText(cdTxt, static_cast<int>(c.x) - w / 2, static_cast<int>(c.y) - 7, 13, RED);
    }
    else {
        const char* label = (ult.wheelHoverIndex == -1) ? "CANCEL" : "SELECT";
        int w = MeasureGameText(label, 11);
        DrawGameText(label, static_cast<int>(c.x) - w / 2, static_cast<int>(c.y) - 6, 11,
            (ult.wheelHoverIndex == -1) ? LIGHTGRAY : YELLOW);
    }
}