#include "ultimate.h"
#include <cmath>

namespace PhantomDash {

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

    UltimateSystem::UltimateSystem() {
        Reset();
    }

    void UltimateSystem::Reset() {
        selected_ = UltType::CHRONO_AEGIS;
        energy_ = 0.0f;
        maxEnergy_ = ULT_MAX_ENERGY;
        swapCooldownTimer_ = 0.0f;
        castCooldownTimer_ = 0.0f;

        wheelOpen_ = false;
        wheelCenter_ = { SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT * 0.5f };
        wheelHoverIndex_ = -1;

        chronoTimer_ = 0.0f;
        novaActive_ = false;
        novaOrigin_ = { 0.0f, 0.0f };
        novaRadius_ = 0.0f;
        novaFlashTimer_ = 0.0f;

        restoreTimer_ = 0.0f;
        restoreVisualTimer_ = 0.0f;
        restoreOrigin_ = { 0.0f, 0.0f };

        laserTimer_ = 0.0f;
        laserTickTimer_ = 0.0f;
    }

    void UltimateSystem::ClearVisualEffects() {
        wheelOpen_ = false;
        wheelHoverIndex_ = -1;
        chronoTimer_ = 0.0f;
        novaActive_ = false;
        novaFlashTimer_ = 0.0f;
        restoreTimer_ = 0.0f;
        restoreVisualTimer_ = 0.0f;
        laserTimer_ = 0.0f;
        laserTickTimer_ = 0.0f;
    }

    bool UltimateSystem::IsActive() const {
        return (chronoTimer_ > 0.0f) || (restoreTimer_ > 0.0f) || (laserTimer_ > 0.0f);
    }

    bool UltimateSystem::IsReady() const {
        return !IsActive() && (energy_ >= maxEnergy_) && (castCooldownTimer_ <= 0.0f);
    }

    Color UltimateSystem::GetSelectedColor() const {
        if (selected_ == UltType::CHRONO_AEGIS) return SKYBLUE;
        if (selected_ == UltType::NOVA_PULSE) return ORANGE;
        if (selected_ == UltType::AEGIS_RESTORE) return GREEN;
        return MAGENTA;
    }

    void UltimateSystem::AddEnergy(float amount) {
        if (IsActive()) return;
        energy_ += amount;
        if (energy_ > maxEnergy_) energy_ = maxEnergy_;
    }

    void UltimateSystem::RefillForTest() {
        chronoTimer_ = 0.0f;
        restoreTimer_ = 0.0f;
        laserTimer_ = 0.0f;
        energy_ = maxEnergy_;
        swapCooldownTimer_ = 0.0f;
        castCooldownTimer_ = 0.0f;
    }

    float UltimateSystem::GetTimeScale() const {
        return (chronoTimer_ > 0.0f) ? ULT_CHRONO_TIME_SCALE : 1.0f;
    }

    void UltimateSystem::UpdateWheelInput(const KeyBindings& keys) {
        bool active = IsActive();
        bool wheelPressed = IsInputPressed(keys.ultWheel) ||
            (keys.ultWheel == KEY_LEFT_SHIFT && IsKeyPressed(KEY_RIGHT_SHIFT));
        bool wheelDown = IsInputDown(keys.ultWheel) ||
            (keys.ultWheel == KEY_LEFT_SHIFT && IsKeyDown(KEY_RIGHT_SHIFT));

        if (!wheelOpen_) {
            if (!active && wheelPressed) {
                wheelOpen_ = true;
                Vector2 m = GetMousePosition();
                if (m.x < 175.0f) m.x = 175.0f;
                if (m.x > SCREEN_WIDTH - 175.0f) m.x = SCREEN_WIDTH - 175.0f;
                if (m.y < 145.0f) m.y = 145.0f;
                if (m.y > SCREEN_HEIGHT - 145.0f) m.y = SCREEN_HEIGHT - 145.0f;
                wheelCenter_ = m;
                wheelHoverIndex_ = -1;
            }
            return;
        }

        Vector2 m = GetMousePosition();
        float dx = m.x - wheelCenter_.x;
        float dy = m.y - wheelCenter_.y;
        float dist = std::sqrt(dx * dx + dy * dy);

        if (dist < 22.0f) {
            wheelHoverIndex_ = -1;
        }
        else if (std::fabs(dy) >= std::fabs(dx)) {
            wheelHoverIndex_ = (dy < 0.0f) ? 0 : 2;
        }
        else {
            wheelHoverIndex_ = (dx >= 0.0f) ? 1 : 3;
        }

        if (!wheelDown) {
            if (wheelHoverIndex_ != -1 && swapCooldownTimer_ <= 0.0f) {
                if (static_cast<int>(selected_) != wheelHoverIndex_) {
                    selected_ = static_cast<UltType>(wheelHoverIndex_);
                    swapCooldownTimer_ = ULT_SWAP_COOLDOWN;
                }
            }
            wheelOpen_ = false;
            wheelHoverIndex_ = -1;
        }
    }

    void UltimateSystem::CastSelected(Player& player, std::vector<Enemy>& enemies,
        std::vector<Pickup>& pickups, int& score) {
        if (selected_ == UltType::CHRONO_AEGIS) {
            chronoTimer_ = ULT_CHRONO_DURATION;
            player.EnsureUltInvuln(ULT_CHRONO_DURATION);
        }
        else if (selected_ == UltType::NOVA_PULSE) {
            energy_ = 0.0f;
            castCooldownTimer_ = ULT_CAST_COOLDOWN;

            novaActive_ = true;
            novaOrigin_ = player.GetPos();
            novaRadius_ = 20.0f;
            novaFlashTimer_ = 0.35f;

            for (auto& e : enemies) {
                if (!e.IsActive() || e.IsInvulnerable()) continue;
                Vector2 ePos = e.GetPos();
                float dx = ePos.x - novaOrigin_.x;
                float dy = ePos.y - novaOrigin_.y;
                float dist = std::sqrt(dx * dx + dy * dy);
                if (dist <= ULT_NOVA_BLAST_RADIUS + e.GetRadius()) {
                    if (e.GetType() == EnemyType::SHIELDED_GUARD && e.GetShieldHp() > 0) {
                        if (HasMergedGuardShield(enemies)) {
                            BreakMergedGuardShield(enemies);
                        }
                        else {
                            e.BreakShield();
                        }
                    }
                    e.ApplyKnockback(novaOrigin_, CHASER_KNOCKBACK_SPEED, CHASER_KNOCKBACK_DURATION);

                    if (e.TakeDamage(ULT_NOVA_DAMAGE, 0.14f)) {
                        score += e.GetScoreValue();
                        MaybeSpawnEnemyDrop(pickups, e.GetPos(), e.GetType() == EnemyType::SHIELDED_GUARD);
                    }
                }
            }
        }
        else if (selected_ == UltType::AEGIS_RESTORE) {
            player.FullRestore();
            restoreTimer_ = ULT_RESTORE_INVULN;
            player.EnsureUltInvuln(ULT_RESTORE_INVULN);
            restoreVisualTimer_ = 0.8f;
            restoreOrigin_ = player.GetPos();
        }
        else if (selected_ == UltType::HYPER_LASER) {
            laserTimer_ = ULT_LASER_DURATION;
            laserTickTimer_ = 0.0f;
        }
    }

    void UltimateSystem::Update(Player& player, std::vector<Bullet>& bullets,
        std::vector<Enemy>& enemies, std::vector<Pickup>& pickups,
        const KeyBindings& keys, int& score, float activeDt, float cdDt,
        bool allowCast) {
        if (swapCooldownTimer_ > 0.0f) swapCooldownTimer_ -= cdDt;
        if (castCooldownTimer_ > 0.0f) castCooldownTimer_ -= cdDt;
        if (swapCooldownTimer_ < 0.0f) swapCooldownTimer_ = 0.0f;
        if (castCooldownTimer_ < 0.0f) castCooldownTimer_ = 0.0f;

        bool active = IsActive();
        if (activeDt > 0.0f && !active && castCooldownTimer_ <= 0.0f) {
            AddEnergy(ULT_PASSIVE_REGEN * activeDt);
        }

        if (!active && !wheelOpen_ && swapCooldownTimer_ <= 0.0f) {
            int requested = -1;
            if (IsInputPressed(keys.ult1)) requested = 0;
            else if (IsInputPressed(keys.ult2)) requested = 1;
            else if (IsInputPressed(keys.ult3)) requested = 2;
            else if (IsInputPressed(keys.ult4)) requested = 3;

            if (requested != -1 && static_cast<int>(selected_) != requested) {
                selected_ = static_cast<UltType>(requested);
                swapCooldownTimer_ = ULT_SWAP_COOLDOWN;
            }
        }

        bool wantCast = IsInputPressed(keys.ultCastPrimary) || IsInputPressed(keys.ultCastAlt);
        if (allowCast && wantCast && !wheelOpen_ && IsReady()) {
            CastSelected(player, enemies, pickups, score);
        }

        if (activeDt <= 0.0f) return;

        if (chronoTimer_ > 0.0f) {
            chronoTimer_ -= activeDt;
            if (chronoTimer_ <= 0.0f) {
                chronoTimer_ = 0.0f;
                energy_ = 0.0f;
                castCooldownTimer_ = ULT_CAST_COOLDOWN;
            }
        }

        if (restoreTimer_ > 0.0f) {
            restoreTimer_ -= activeDt;
            player.EnsureUltInvuln(restoreTimer_);
            if (restoreTimer_ <= 0.0f) {
                restoreTimer_ = 0.0f;
                player.SetUltInvuln(0.0f);
                energy_ = 0.0f;
                castCooldownTimer_ = ULT_CAST_COOLDOWN;
            }
        }

        if (novaFlashTimer_ > 0.0f) {
            novaFlashTimer_ -= activeDt;
        }

        if (novaActive_) {
            novaRadius_ += ULT_NOVA_EXPAND_SPEED * activeDt;

            for (auto& b : bullets) {
                if (!b.IsActive() || b.IsFromPlayer()) continue;
                Vector2 bPos = b.GetPos();
                float dx = bPos.x - novaOrigin_.x;
                float dy = bPos.y - novaOrigin_.y;
                if (dx * dx + dy * dy <= novaRadius_ * novaRadius_) {
                    b.Deactivate();
                }
            }

            if (novaRadius_ >= ULT_NOVA_MAX_RADIUS) {
                novaActive_ = false;
            }
        }

        if (restoreVisualTimer_ > 0.0f) {
            restoreVisualTimer_ -= activeDt;
            restoreOrigin_ = player.GetPos();
        }

        if (laserTimer_ > 0.0f) {
            laserTimer_ -= activeDt;
            laserTickTimer_ -= activeDt;

            if (laserTickTimer_ <= 0.0f) {
                laserTickTimer_ = ULT_LASER_TICK;

                Vector2 pPos = player.GetPos();
                Vector2 aimDir = player.GetAimDir();
                Vector2 start = {
                    pPos.x + aimDir.x * (player.GetRadius() + 10.0f),
                    pPos.y + aimDir.y * (player.GetRadius() + 10.0f)
                };
                Vector2 end = {
                    start.x + aimDir.x * ULT_LASER_LENGTH,
                    start.y + aimDir.y * ULT_LASER_LENGTH
                };

                bool mergedShieldHitThisTick = false;
                for (auto& e : enemies) {
                    if (!e.IsActive() || e.IsInvulnerable()) continue;
                    float dist = PointToSegmentDist(e.GetPos(), start, end);
                    if (dist <= e.GetRadius() + ULT_LASER_HALF_WIDTH) {
                        if (e.GetType() == EnemyType::SHIELDED_GUARD && e.GetShieldHp() > 0) {
                            if (HasMergedGuardShield(enemies)) {
                                if (!mergedShieldHitThisTick) {
                                    DamageMergedGuardShield(enemies, ULT_LASER_TICK_DAMAGE);
                                    mergedShieldHitThisTick = true;
                                }
                            }
                            else {
                                e.DamageShield(ULT_LASER_TICK_DAMAGE);
                            }
                        }

                        if (e.TakeDamage(ULT_LASER_TICK_DAMAGE, 0.07f)) {
                            score += e.GetScoreValue();
                            MaybeSpawnEnemyDrop(pickups, e.GetPos(), e.GetType() == EnemyType::SHIELDED_GUARD);
                        }
                    }
                }
            }

            if (laserTimer_ <= 0.0f) {
                laserTimer_ = 0.0f;
                energy_ = 0.0f;
                castCooldownTimer_ = ULT_CAST_COOLDOWN;
            }
        }
    }

    void UltimateSystem::DrawBackdrop() const {
        if (chronoTimer_ > 0.0f) {
            DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(Color{ 40, 150, 255, 255 }, 0.15f));
            DrawRectangleLinesEx({ 4, 4, SCREEN_WIDTH - 8.0f, SCREEN_HEIGHT - 8.0f }, 5.0f, Fade(SKYBLUE, 0.75f));
        }
    }

    void UltimateSystem::DrawEffects(const Player& player) const {
        if (novaFlashTimer_ > 0.0f) {
            float alpha = (novaFlashTimer_ / 0.35f) * 0.25f;
            DrawCircleV(novaOrigin_, ULT_NOVA_BLAST_RADIUS, Fade(ORANGE, alpha));
        }
        if (novaActive_) {
            DrawCircleLines(static_cast<int>(novaOrigin_.x), static_cast<int>(novaOrigin_.y),
                novaRadius_, GOLD);
            DrawCircleLines(static_cast<int>(novaOrigin_.x), static_cast<int>(novaOrigin_.y),
                novaRadius_ - 5.0f, WHITE);
        }

        if (restoreVisualTimer_ > 0.0f) {
            float progress = 1.0f - (restoreVisualTimer_ / 0.8f);
            float ringR = player.GetRadius() + progress * 110.0f;
            float alpha = 1.0f - progress;
            DrawCircleV(restoreOrigin_, ringR * 0.55f, Fade(GREEN, alpha * 0.22f));
            DrawCircleLines(static_cast<int>(restoreOrigin_.x), static_cast<int>(restoreOrigin_.y),
                ringR, Fade(GREEN, alpha));
            DrawCircleLines(static_cast<int>(restoreOrigin_.x), static_cast<int>(restoreOrigin_.y),
                ringR * 0.75f, Fade(SKYBLUE, alpha));
        }

        if (laserTimer_ > 0.0f) {
            Vector2 pPos = player.GetPos();
            Vector2 aimDir = player.GetAimDir();
            Vector2 start = {
                pPos.x + aimDir.x * (player.GetRadius() + 10.0f),
                pPos.y + aimDir.y * (player.GetRadius() + 10.0f)
            };
            Vector2 end = {
                start.x + aimDir.x * ULT_LASER_LENGTH,
                start.y + aimDir.y * ULT_LASER_LENGTH
            };

            float flicker = 4.0f * std::sin(static_cast<float>(GetTime()) * 55.0f);
            DrawLineEx(start, end, ULT_LASER_HALF_WIDTH * 2.5f + flicker, Fade(Color{ 60, 180, 255, 255 }, 0.38f));
            DrawLineEx(start, end, ULT_LASER_HALF_WIDTH * 1.4f + flicker * 0.5f, Color{ 100, 235, 255, 255 });
            DrawLineEx(start, end, ULT_LASER_HALF_WIDTH * 0.65f, WHITE);

            DrawCircleV(start, ULT_LASER_HALF_WIDTH * 1.15f, Fade(SKYBLUE, 0.75f));
            DrawCircleV(start, ULT_LASER_HALF_WIDTH * 0.6f, WHITE);
        }
    }

    void UltimateSystem::DrawHUD(const KeyBindings& keys) const {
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

        bool active = IsActive();
        bool ready = IsReady();

        float eRatio = energy_ / maxEnergy_;
        Color barColor = ready ? GOLD : Color{ 95, 175, 255, 255 };
        const char* statusText = nullptr;

        if (chronoTimer_ > 0.0f) {
            eRatio = chronoTimer_ / ULT_CHRONO_DURATION;
            barColor = SKYBLUE;
            statusText = TextFormat("CHRONO ACTIVE: %.1fs", chronoTimer_);
        }
        else if (restoreTimer_ > 0.0f) {
            eRatio = restoreTimer_ / ULT_RESTORE_INVULN;
            barColor = GREEN;
            statusText = TextFormat("RESTORE INVULN: %.1fs", restoreTimer_);
        }
        else if (laserTimer_ > 0.0f) {
            eRatio = laserTimer_ / ULT_LASER_DURATION;
            barColor = MAGENTA;
            statusText = TextFormat("HYPER LASER: %.1fs", laserTimer_);
        }
        else if (castCooldownTimer_ > 0.0f) {
            statusText = TextFormat("ULTIMATE ENERGY %d%%  |  CAST CD: %.1fs",
                static_cast<int>(energy_), castCooldownTimer_);
        }
        else if (ready) {
            statusText = TextFormat("ULT READY! [%s / %s] Cast  |  [Hold %s] Wheel",
                GetInputDisplayName(keys.ultCastPrimary),
                GetInputDisplayName(keys.ultCastAlt),
                GetInputDisplayName(keys.ultWheel));
        }
        else {
            statusText = TextFormat("ULT ENERGY: %d / 100  |  [Hold %s] Wheel",
                static_cast<int>(energy_),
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
            bool isSelected = (static_cast<int>(selected_) == i);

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

            if (!isSelected && (swapCooldownTimer_ > 0.0f || active)) {
                float ratio = active ? 1.0f : (swapCooldownTimer_ / ULT_SWAP_COOLDOWN);
                DrawRectangle(sx, slotY, slotW, static_cast<int>(slotH * ratio), Fade(BLACK, 0.65f));
            }
        }

        if (swapCooldownTimer_ > 0.0f && !active) {
            DrawGameText(TextFormat("SWAP CD: %.1fs", swapCooldownTimer_), startX, slotY - 40, 13, LIGHTGRAY);
        }
    }

    void UltimateSystem::DrawWheel() const {
        if (!wheelOpen_) return;

        DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(BLACK, 0.28f));

        const Vector2 c = wheelCenter_;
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
        Color pointerColor = (wheelHoverIndex_ >= 0) ? colors[wheelHoverIndex_] : GRAY;
        DrawLineEx(c, m, 2.5f, Fade(pointerColor, 0.8f));

        DrawCircleLines(static_cast<int>(c.x), static_cast<int>(c.y), 86.0f, Fade(WHITE, 0.22f));

        const int cardW = 112;
        const int cardH = 44;
        for (int i = 0; i < 4; ++i) {
            Vector2 pos = { c.x + offsets[i].x, c.y + offsets[i].y };
            bool hovered = (wheelHoverIndex_ == i);
            bool current = (static_cast<int>(selected_) == i);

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
            (swapCooldownTimer_ > 0.0f) ? RED : WHITE);

        if (swapCooldownTimer_ > 0.0f) {
            const char* cdTxt = TextFormat("%.1fs", swapCooldownTimer_);
            int w = MeasureGameText(cdTxt, 13);
            DrawGameText(cdTxt, static_cast<int>(c.x) - w / 2, static_cast<int>(c.y) - 7, 13, RED);
        }
        else {
            const char* label = (wheelHoverIndex_ == -1) ? "CANCEL" : "SELECT";
            int w = MeasureGameText(label, 11);
            DrawGameText(label, static_cast<int>(c.x) - w / 2, static_cast<int>(c.y) - 6, 11,
                (wheelHoverIndex_ == -1) ? LIGHTGRAY : YELLOW);
        }
    }

} // namespace PhantomDash