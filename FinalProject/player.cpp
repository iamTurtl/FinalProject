#include "player.h"
#include <algorithm>
#include <cmath>

namespace PhantomDash {

    static Vector2 LocalToWorld(Vector2 origin, Vector2 forward, float fwd, float right) {
        Vector2 rightVec = { -forward.y, forward.x };
        return {
            origin.x + forward.x * fwd + rightVec.x * right,
            origin.y + forward.y * fwd + rightVec.y * right
        };
    }

    static void DrawTriSafe(Vector2 a, Vector2 b, Vector2 c, Color color) {
        float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
        if (cross > 0.0f) {
            DrawTriangle(a, c, b, color);
        }
        else {
            DrawTriangle(a, b, c, color);
        }
    }

    static void DrawFighterSilhouette(Vector2 pos, Vector2 dir, Color fill, Color outline) {
        Vector2 nose = LocalToWorld(pos, dir, 22.0f, 0.0f);
        Vector2 leftTip = LocalToWorld(pos, dir, -10.0f, -19.0f);
        Vector2 rightTip = LocalToWorld(pos, dir, -10.0f, 19.0f);
        Vector2 leftIn = LocalToWorld(pos, dir, -7.0f, -7.5f);
        Vector2 rightIn = LocalToWorld(pos, dir, -7.0f, 7.5f);
        Vector2 tail = LocalToWorld(pos, dir, -15.0f, 0.0f);

        DrawTriSafe(nose, leftTip, leftIn, fill);
        DrawTriSafe(nose, rightTip, rightIn, fill);
        DrawTriSafe(nose, leftIn, tail, fill);
        DrawTriSafe(nose, rightIn, tail, fill);

        DrawLineEx(nose, leftTip, 1.8f, outline);
        DrawLineEx(nose, rightTip, 1.8f, outline);
        DrawLineEx(leftTip, leftIn, 1.8f, outline);
        DrawLineEx(rightTip, rightIn, 1.8f, outline);
        DrawLineEx(leftIn, tail, 1.8f, outline);
        DrawLineEx(rightIn, tail, 1.8f, outline);
    }

    Player::Player() {
        Reset();
    }

    void Player::Reset() {
        pos_ = { SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT * 0.78f };
        radius_ = PLAYER_RADIUS;
        active_ = true;

        aimDir_ = { 0.0f, -1.0f };
        hp_ = PLAYER_MAX_HP;
        maxHp_ = PLAYER_MAX_HP;

        shieldLayers_ = PLAYER_MAX_SHIELD_LAYERS;
        maxShieldLayers_ = PLAYER_MAX_SHIELD_LAYERS;
        shieldBreakWaveTimer_ = 0.0f;
        shieldBreakOrigin_ = pos_;

        fireTimer_ = 0.0f;
        rapidFireTimer_ = 0.0f;
        twinShotTimer_ = 0.0f;

        isDashing_ = false;
        dashDir_ = { 0.0f, -1.0f };
        dashTimer_ = 0.0f;
        dashCooldownTimer_ = 0.0f;

        invulnTimer_ = 0.0f;
        ultInvulnTimer_ = 0.0f;
        ultReadyPulseTimer_ = 0.0f;
        ultReadyColor_ = GOLD;
        ghosts_.clear();
    }

    void Player::Update(std::vector<Bullet>& bullets, const KeyBindings& keys,
        float moveDt, float skillCdDt, float realDt,
        bool allowShooting, bool ultReady, Color ultColor) {
        // 1. 滑鼠瞄準方向（Aim 固定跟隨滑鼠）
        Vector2 mousePos = GetMousePosition();
        Vector2 toMouse = { mousePos.x - pos_.x, mousePos.y - pos_.y };
        float aimLen = std::sqrt(toMouse.x * toMouse.x + toMouse.y * toMouse.y);
        if (aimLen > 0.0001f) {
            aimDir_ = { toMouse.x / aimLen, toMouse.y / aimLen };
        }

        // 2. 自訂移動輸入正規化
        Vector2 moveInput = { 0.0f, 0.0f };
        if (IsInputDown(keys.moveUp))    moveInput.y -= 1.0f;
        if (IsInputDown(keys.moveDown))  moveInput.y += 1.0f;
        if (IsInputDown(keys.moveLeft))  moveInput.x -= 1.0f;
        if (IsInputDown(keys.moveRight)) moveInput.x += 1.0f;

        float moveLen = std::sqrt(moveInput.x * moveInput.x + moveInput.y * moveInput.y);
        if (moveLen > 0.0001f) {
            moveInput.x /= moveLen;
            moveInput.y /= moveLen;
        }

        // 3. 更新冷卻與計時器
        if (fireTimer_ > 0.0f) fireTimer_ -= skillCdDt;
        if (dashCooldownTimer_ > 0.0f) dashCooldownTimer_ -= skillCdDt;
        if (rapidFireTimer_ > 0.0f) rapidFireTimer_ -= skillCdDt;
        if (twinShotTimer_ > 0.0f) twinShotTimer_ -= skillCdDt;

        if (invulnTimer_ > 0.0f) invulnTimer_ -= realDt;
        if (ultInvulnTimer_ > 0.0f) ultInvulnTimer_ -= realDt;
        if (shieldBreakWaveTimer_ > 0.0f) shieldBreakWaveTimer_ -= realDt;

        if (fireTimer_ < 0.0f) fireTimer_ = 0.0f;
        if (dashCooldownTimer_ < 0.0f) dashCooldownTimer_ = 0.0f;
        if (rapidFireTimer_ < 0.0f) rapidFireTimer_ = 0.0f;
        if (twinShotTimer_ < 0.0f) twinShotTimer_ = 0.0f;
        if (invulnTimer_ < 0.0f) invulnTimer_ = 0.0f;
        if (ultInvulnTimer_ < 0.0f) ultInvulnTimer_ = 0.0f;

        ultReadyColor_ = ultColor;
        if (ultReady) {
            ultReadyPulseTimer_ += realDt;
        }
        else {
            ultReadyPulseTimer_ = 0.0f;
        }

        // 4. 觸發 Phantom Dash
        if (IsInputPressed(keys.dash) && !isDashing_ && dashCooldownTimer_ <= 0.0f) {
            isDashing_ = true;
            dashTimer_ = DASH_DURATION;
            dashCooldownTimer_ = DASH_COOLDOWN;
            dashDir_ = (moveLen > 0.0001f) ? moveInput : aimDir_;
        }

        // 5. 位移更新與邊界限制
        if (isDashing_) {
            pos_.x += dashDir_.x * DASH_SPEED * moveDt;
            pos_.y += dashDir_.y * DASH_SPEED * moveDt;
            ghosts_.push_back({ pos_, aimDir_, 0.55f });

            dashTimer_ -= moveDt;
            if (dashTimer_ <= 0.0f) {
                isDashing_ = false;
            }
        }
        else {
            pos_.x += moveInput.x * PLAYER_SPEED * moveDt;
            pos_.y += moveInput.y * PLAYER_SPEED * moveDt;
        }

        if (pos_.x < radius_) pos_.x = radius_;
        if (pos_.x > SCREEN_WIDTH - radius_) pos_.x = SCREEN_WIDTH - radius_;
        if (pos_.y < radius_) pos_.y = radius_;
        if (pos_.y > SCREEN_HEIGHT - radius_) pos_.y = SCREEN_HEIGHT - radius_;

        // 6. 自訂射擊輸入
        if (allowShooting && IsInputDown(keys.shoot) && fireTimer_ <= 0.0f) {
            bool rapid = (rapidFireTimer_ > 0.0f);
            bool twin = (twinShotTimer_ > 0.0f);

            float bulletSpeed = rapid ? PLAYER_RAPID_BULLET_SPEED : PLAYER_BULLET_SPEED;
            float bulletLen = rapid ? (PLAYER_BULLET_LENGTH + 6.0f) : PLAYER_BULLET_LENGTH;
            float fireCd = rapid ? PLAYER_RAPID_FIRE_COOLDOWN : PLAYER_FIRE_COOLDOWN;
            Color bulletColor = twin ? GOLD : (rapid ? YELLOW : SKYBLUE);

            Vector2 baseMuzzle = {
                pos_.x + aimDir_.x * (radius_ + 10.0f),
                pos_.y + aimDir_.y * (radius_ + 10.0f)
            };

            if (twin) {
                Vector2 perp = { -aimDir_.y, aimDir_.x };
                Vector2 leftMuzzle = {
                    baseMuzzle.x - perp.x * PLAYER_TWIN_OFFSET,
                    baseMuzzle.y - perp.y * PLAYER_TWIN_OFFSET
                };
                Vector2 rightMuzzle = {
                    baseMuzzle.x + perp.x * PLAYER_TWIN_OFFSET,
                    baseMuzzle.y + perp.y * PLAYER_TWIN_OFFSET
                };
                SpawnBullet(bullets, leftMuzzle, aimDir_,
                    bulletSpeed, PLAYER_BULLET_RADIUS, bulletLen,
                    PLAYER_BULLET_DAMAGE, true, bulletColor);
                SpawnBullet(bullets, rightMuzzle, aimDir_,
                    bulletSpeed, PLAYER_BULLET_RADIUS, bulletLen,
                    PLAYER_BULLET_DAMAGE, true, bulletColor);
            }
            else {
                SpawnBullet(bullets, baseMuzzle, aimDir_,
                    bulletSpeed, PLAYER_BULLET_RADIUS, bulletLen,
                    PLAYER_BULLET_DAMAGE, true, bulletColor);
            }

            fireTimer_ = fireCd;
        }

        // 7. 淡出衝刺殘影
        for (auto& g : ghosts_) {
            g.alpha -= 3.6f * moveDt;
        }
        ghosts_.erase(
            std::remove_if(ghosts_.begin(), ghosts_.end(),
                [](const DashGhost& g) { return g.alpha <= 0.0f; }),
            ghosts_.end()
        );
    }

    void Player::DrawOverheadBars() const {
        const int barW = 46;
        const int shieldH = 4;
        const int hpH = 5;
        const int dashH = 3;
        const int gap = 2;
        const int totalH = shieldH + hpH + dashH + gap * 2;

        int bx = static_cast<int>(pos_.x - barW * 0.5f);
        bool flipBelow = (pos_.y < 76.0f);
        int topY = flipBelow
            ? static_cast<int>(pos_.y + radius_ + 18.0f)
            : static_cast<int>(pos_.y - radius_ - 18.0f - totalH);

        DrawRectangle(bx - 2, topY - 2, barW + 4, totalH + 4, Fade(BLACK, 0.58f));

        DrawRectangle(bx, topY, barW, shieldH, Fade(DARKGRAY, 0.85f));
        if (shieldLayers_ > 0) {
            DrawRectangle(bx, topY, barW, shieldH, Color{ 90, 225, 255, 255 });
        }

        int hpY = topY + shieldH + gap;
        float hpRatio = static_cast<float>(hp_) / static_cast<float>(maxHp_);
        Color hpColor = (hpRatio > 0.5f) ? GREEN : ((hpRatio > 0.25f) ? YELLOW : RED);
        DrawRectangle(bx, hpY, barW, hpH, Fade(DARKGRAY, 0.85f));
        if (hpRatio > 0.0f) {
            DrawRectangle(bx, hpY, static_cast<int>(barW * hpRatio), hpH, hpColor);
        }

        int dashY = hpY + hpH + gap;
        float dashReady = 1.0f - (dashCooldownTimer_ / DASH_COOLDOWN);
        if (dashReady < 0.0f) dashReady = 0.0f;
        if (dashReady > 1.0f) dashReady = 1.0f;
        DrawRectangle(bx, dashY, barW, dashH, Fade(DARKGRAY, 0.85f));
        DrawRectangle(bx, dashY, static_cast<int>(barW * dashReady), dashH,
            (dashReady >= 1.0f) ? YELLOW : ORANGE);

        if (ultInvulnTimer_ > 0.0f) {
            const char* invText = TextFormat("INVULN %.1fs", ultInvulnTimer_);
            int tw = MeasureGameText(invText, 12);
            int ty = flipBelow ? (dashY + dashH + 4) : (topY - 15);
            DrawGameText(invText, static_cast<int>(pos_.x) - tw / 2, ty, 12, Color{ 130, 245, 255, 255 });
        }
    }

    void Player::Draw() const {
        bool twin = (twinShotTimer_ > 0.0f);
        bool rapid = (rapidFireTimer_ > 0.0f);
        float t = static_cast<float>(GetTime());

        // 0. 大招就緒光圈
        if (ultReadyPulseTimer_ > 0.0f) {
            float phase = std::fmod(ultReadyPulseTimer_, 1.0f);
            float ringRadius = radius_ + 8.0f + phase * 42.0f;
            float alpha = (1.0f - phase);
            alpha *= alpha;

            DrawCircleLines(static_cast<int>(pos_.x), static_cast<int>(pos_.y),
                ringRadius, Fade(ultReadyColor_, alpha * 0.9f));
            DrawCircleLines(static_cast<int>(pos_.x), static_cast<int>(pos_.y),
                ringRadius - 2.5f, Fade(GOLD, alpha * 0.65f));
        }

        // 破盾衝擊波特效
        if (shieldBreakWaveTimer_ > 0.0f) {
            float progress = 1.0f - (shieldBreakWaveTimer_ / PLAYER_SHIELD_BREAK_WAVE_TIME);
            float waveR = radius_ + progress * (PLAYER_SHIELD_BREAK_RADIUS - radius_);
            float alpha = 1.0f - progress;
            DrawCircleV(shieldBreakOrigin_, waveR, Fade(SKYBLUE, alpha * 0.20f));
            DrawCircleLines(static_cast<int>(shieldBreakOrigin_.x),
                static_cast<int>(shieldBreakOrigin_.y),
                waveR, Fade(WHITE, alpha * 0.95f));
            DrawCircleLines(static_cast<int>(shieldBreakOrigin_.x),
                static_cast<int>(shieldBreakOrigin_.y),
                waveR - 4.0f, Fade(SKYBLUE, alpha));
        }

        // 1. 戰機輪廓衝刺殘影
        for (const auto& g : ghosts_) {
            DrawFighterSilhouette(g.pos, g.dir, Fade(SKYBLUE, g.alpha * 0.38f), Fade(WHITE, g.alpha * 0.55f));
        }

        // 2. 大招無敵光環
        if (ultInvulnTimer_ > 0.0f) {
            float pulse = 2.5f * std::sin(t * 14.0f);
            DrawCircleV(pos_, radius_ + 17.0f + pulse, Fade(SKYBLUE, 0.22f));
            DrawCircleLines(static_cast<int>(pos_.x), static_cast<int>(pos_.y),
                radius_ + 15.0f + pulse, Color{ 120, 245, 255, 255 });
            DrawCircleLines(static_cast<int>(pos_.x), static_cast<int>(pos_.y),
                radius_ + 12.0f + pulse * 0.5f, Fade(WHITE, 0.85f));
        }

        // 3. 推進火焰與衝刺矢量推進光束
        if (isDashing_) {
            Vector2 dDir = dashDir_;
            Vector2 jetL = LocalToWorld(pos_, dDir, -8.0f, -8.5f);
            Vector2 jetR = LocalToWorld(pos_, dDir, -8.0f, 8.5f);
            Vector2 jetTip = LocalToWorld(pos_, dDir, -56.0f, 0.0f);
            Vector2 coreL = LocalToWorld(pos_, dDir, -8.0f, -3.5f);
            Vector2 coreR = LocalToWorld(pos_, dDir, -8.0f, 3.5f);
            Vector2 coreTip = LocalToWorld(pos_, dDir, -36.0f, 0.0f);

            DrawTriSafe(jetL, jetR, jetTip, Fade(Color{ 80, 225, 255, 255 }, 0.78f));
            DrawTriSafe(coreL, coreR, coreTip, WHITE);

            for (int s = -1; s <= 1; s += 2) {
                Vector2 sStart = LocalToWorld(pos_, dDir, 8.0f, s * 14.0f);
                Vector2 sEnd = LocalToWorld(pos_, dDir, -38.0f, s * 14.0f);
                DrawLineEx(sStart, sEnd, 2.0f, Fade(WHITE, 0.75f));
            }
        }
        else {
            float flicker = 4.0f * std::sin(t * 48.0f);
            float flameLen = 22.0f + flicker;
            Vector2 flameBaseL = LocalToWorld(pos_, aimDir_, -13.0f, -5.0f);
            Vector2 flameBaseR = LocalToWorld(pos_, aimDir_, -13.0f, 5.0f);
            Vector2 flameTip = LocalToWorld(pos_, aimDir_, -13.0f - flameLen, 0.0f);
            Vector2 innerL = LocalToWorld(pos_, aimDir_, -13.0f, -2.5f);
            Vector2 innerR = LocalToWorld(pos_, aimDir_, -13.0f, 2.5f);
            Vector2 innerTip = LocalToWorld(pos_, aimDir_, -13.0f - flameLen * 0.55f, 0.0f);

            Color flameOuter = twin ? ORANGE : (rapid ? YELLOW : Color{ 45, 195, 255, 255 });
            DrawTriSafe(flameBaseL, flameBaseR, flameTip, Fade(flameOuter, 0.85f));
            DrawTriSafe(innerL, innerR, innerTip, WHITE);
        }

        // 4. 機體配色
        bool flashingWhite = (invulnTimer_ > 0.0f && static_cast<int>(invulnTimer_ * 18) % 2 == 0);
        Color wingColor = Color{ 32, 92, 195, 255 };
        Color bodyColor = Color{ 70, 165, 255, 255 };
        Color trimColor = twin ? GOLD : (rapid ? YELLOW : Color{ 170, 235, 255, 255 });
        Color canopyColor = Color{ 195, 250, 255, 255 };

        if (isDashing_) {
            wingColor = Fade(SKYBLUE, 0.7f);
            bodyColor = Fade(WHITE, 0.85f);
            trimColor = WHITE;
        }
        else if (flashingWhite) {
            wingColor = WHITE;
            bodyColor = WHITE;
            trimColor = SKYBLUE;
            canopyColor = SKYBLUE;
        }

        // 5. 雙管強化副砲
        if (twin) {
            Vector2 lStart = LocalToWorld(pos_, aimDir_, -1.0f, -PLAYER_TWIN_OFFSET - 1.5f);
            Vector2 lEnd = LocalToWorld(pos_, aimDir_, 20.0f, -PLAYER_TWIN_OFFSET - 1.5f);
            Vector2 rStart = LocalToWorld(pos_, aimDir_, -1.0f, PLAYER_TWIN_OFFSET + 1.5f);
            Vector2 rEnd = LocalToWorld(pos_, aimDir_, 20.0f, PLAYER_TWIN_OFFSET + 1.5f);
            DrawLineEx(lStart, lEnd, 4.0f, flashingWhite ? WHITE : GOLD);
            DrawLineEx(rStart, rEnd, 4.0f, flashingWhite ? WHITE : GOLD);
            DrawCircleV(lEnd, 2.5f, WHITE);
            DrawCircleV(rEnd, 2.5f, WHITE);
        }

        // 6. Phantom 前掠翼戰機主體
        Vector2 nose = LocalToWorld(pos_, aimDir_, 22.0f, 0.0f);
        Vector2 shoulderL = LocalToWorld(pos_, aimDir_, 4.0f, -6.5f);
        Vector2 shoulderR = LocalToWorld(pos_, aimDir_, 4.0f, 6.5f);
        Vector2 wingTipL = LocalToWorld(pos_, aimDir_, -9.0f, -20.0f);
        Vector2 wingTipR = LocalToWorld(pos_, aimDir_, -9.0f, 20.0f);
        Vector2 wingBackL = LocalToWorld(pos_, aimDir_, -14.0f, -15.0f);
        Vector2 wingBackR = LocalToWorld(pos_, aimDir_, -14.0f, 15.0f);
        Vector2 rearL = LocalToWorld(pos_, aimDir_, -9.0f, -6.0f);
        Vector2 rearR = LocalToWorld(pos_, aimDir_, -9.0f, 6.0f);
        Vector2 tail = LocalToWorld(pos_, aimDir_, -15.0f, 0.0f);

        DrawTriSafe(shoulderL, wingTipL, rearL, wingColor);
        DrawTriSafe(wingTipL, wingBackL, rearL, wingColor);
        DrawTriSafe(shoulderR, wingTipR, rearR, wingColor);
        DrawTriSafe(wingTipR, wingBackR, rearR, wingColor);

        DrawTriSafe(nose, shoulderL, tail, bodyColor);
        DrawTriSafe(nose, shoulderR, tail, bodyColor);

        DrawLineEx(nose, shoulderL, 2.0f, trimColor);
        DrawLineEx(shoulderL, wingTipL, 2.0f, trimColor);
        DrawLineEx(wingTipL, wingBackL, 1.8f, trimColor);
        DrawLineEx(wingBackL, rearL, 1.8f, trimColor);
        DrawLineEx(rearL, tail, 1.8f, trimColor);

        DrawLineEx(nose, shoulderR, 2.0f, trimColor);
        DrawLineEx(shoulderR, wingTipR, 2.0f, trimColor);
        DrawLineEx(wingTipR, wingBackR, 1.8f, trimColor);
        DrawLineEx(wingBackR, rearR, 1.8f, trimColor);
        DrawLineEx(rearR, tail, 1.8f, trimColor);

        Vector2 cockF = LocalToWorld(pos_, aimDir_, 10.0f, 0.0f);
        Vector2 cockL = LocalToWorld(pos_, aimDir_, 1.0f, -3.8f);
        Vector2 cockR = LocalToWorld(pos_, aimDir_, 1.0f, 3.8f);
        Vector2 cockB = LocalToWorld(pos_, aimDir_, -5.5f, 0.0f);
        DrawTriSafe(cockF, cockL, cockB, canopyColor);
        DrawTriSafe(cockF, cockR, cockB, canopyColor);

        // 7. 1 層實體六邊能量護盾
        if (shieldLayers_ > 0) {
            float shieldRot = t * 38.0f;
            DrawCircleV(pos_, radius_ + 9.0f, Fade(SKYBLUE, 0.13f));
            DrawPolyLinesEx(pos_, 6, radius_ + 11.0f, shieldRot, 2.4f, Color{ 95, 230, 255, 255 });
        }

        DrawOverheadBars();
    }

    bool Player::IsInvincible() const {
        return isDashing_ || invulnTimer_ > 0.0f || ultInvulnTimer_ > 0.0f;
    }

    bool Player::TakeDamage(int amount) {
        if (IsInvincible() || amount <= 0) return false;

        if (shieldLayers_ > 0) {
            shieldLayers_ -= 1;
            invulnTimer_ = PLAYER_SHIELD_BREAK_INVULN;
            shieldBreakWaveTimer_ = PLAYER_SHIELD_BREAK_WAVE_TIME;
            shieldBreakOrigin_ = pos_;
            return true;
        }

        hp_ -= amount;
        if (hp_ < 0) hp_ = 0;
        invulnTimer_ = PLAYER_HURT_INVULN;
        return false;
    }

    bool Player::ForceBreakShield() {
        if (shieldLayers_ <= 0) return false;
        shieldLayers_ = 0;
        invulnTimer_ = PLAYER_SHIELD_BREAK_INVULN;
        shieldBreakWaveTimer_ = PLAYER_SHIELD_BREAK_WAVE_TIME;
        shieldBreakOrigin_ = pos_;
        return true;
    }

    void Player::Heal(int amount) {
        hp_ += amount;
        if (hp_ > maxHp_) hp_ = maxHp_;
    }

    void Player::AddShield(int layers) {
        shieldLayers_ += layers;
        if (shieldLayers_ > maxShieldLayers_) {
            shieldLayers_ = maxShieldLayers_;
        }
    }

    void Player::FullRestore() {
        hp_ = maxHp_;
        shieldLayers_ = maxShieldLayers_;
    }

    void Player::ApplyRapidFire(float duration) {
        rapidFireTimer_ = duration;
    }

    void Player::ApplyTwinShot(float duration) {
        twinShotTimer_ = duration;
    }

    void Player::ClearVisualEffects() {
        ultInvulnTimer_ = 0.0f;
        shieldBreakWaveTimer_ = 0.0f;
        ghosts_.clear();
    }

} // namespace PhantomDash