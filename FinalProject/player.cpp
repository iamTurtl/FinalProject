#include "player.h"
#include "config.h"
#include <algorithm>
#include <cmath>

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

void InitPlayer(Player& player) {
    player.pos = { SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT * 0.78f };
    player.aimDir = { 0.0f, -1.0f };
    player.radius = PLAYER_RADIUS;
    player.hp = PLAYER_MAX_HP;
    player.maxHp = PLAYER_MAX_HP;

    player.shieldLayers = PLAYER_MAX_SHIELD_LAYERS;
    player.maxShieldLayers = PLAYER_MAX_SHIELD_LAYERS;
    player.shieldBreakWaveTimer = 0.0f;
    player.shieldBreakOrigin = player.pos;

    player.fireTimer = 0.0f;
    player.rapidFireTimer = 0.0f;
    player.twinShotTimer = 0.0f;

    player.isDashing = false;
    player.dashDir = { 0.0f, -1.0f };
    player.dashTimer = 0.0f;
    player.dashCooldownTimer = 0.0f;

    player.invulnTimer = 0.0f;
    player.ultInvulnTimer = 0.0f;
    player.ultReadyPulseTimer = 0.0f;
    player.ultReadyColor = GOLD;
    player.ghosts.clear();
}

void UpdatePlayer(Player& player, std::vector<Bullet>& bullets,
    const KeyBindings& keys,
    float moveDt, float skillCdDt, float realDt,
    bool allowShooting, bool ultReady, Color ultColor) {
    // 1. 計算滑鼠瞄準方向（Aim 固定跟隨滑鼠）
    Vector2 mousePos = GetMousePosition();
    Vector2 toMouse = { mousePos.x - player.pos.x, mousePos.y - player.pos.y };
    float aimLen = std::sqrt(toMouse.x * toMouse.x + toMouse.y * toMouse.y);
    if (aimLen > 0.0001f) {
        player.aimDir = { toMouse.x / aimLen, toMouse.y / aimLen };
    }

    // 2. 讀取自訂移動輸入並正規化（支援鍵盤或滑鼠鍵）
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
    if (player.fireTimer > 0.0f) player.fireTimer -= skillCdDt;
    if (player.dashCooldownTimer > 0.0f) player.dashCooldownTimer -= skillCdDt;
    if (player.rapidFireTimer > 0.0f) player.rapidFireTimer -= skillCdDt;
    if (player.twinShotTimer > 0.0f) player.twinShotTimer -= skillCdDt;

    if (player.invulnTimer > 0.0f) player.invulnTimer -= realDt;
    if (player.ultInvulnTimer > 0.0f) player.ultInvulnTimer -= realDt;
    if (player.shieldBreakWaveTimer > 0.0f) player.shieldBreakWaveTimer -= realDt;

    if (player.fireTimer < 0.0f) player.fireTimer = 0.0f;
    if (player.dashCooldownTimer < 0.0f) player.dashCooldownTimer = 0.0f;
    if (player.rapidFireTimer < 0.0f) player.rapidFireTimer = 0.0f;
    if (player.twinShotTimer < 0.0f) player.twinShotTimer = 0.0f;
    if (player.invulnTimer < 0.0f) player.invulnTimer = 0.0f;
    if (player.ultInvulnTimer < 0.0f) player.ultInvulnTimer = 0.0f;

    player.ultReadyColor = ultColor;
    if (ultReady) {
        player.ultReadyPulseTimer += realDt;
    }
    else {
        player.ultReadyPulseTimer = 0.0f;
    }

    // 4. 觸發 Phantom Dash（自訂按鍵）
    if (IsInputPressed(keys.dash) && !player.isDashing && player.dashCooldownTimer <= 0.0f) {
        player.isDashing = true;
        player.dashTimer = DASH_DURATION;
        player.dashCooldownTimer = DASH_COOLDOWN;
        player.dashDir = (moveLen > 0.0001f) ? moveInput : player.aimDir;
    }

    // 5. 位移更新
    if (player.isDashing) {
        player.pos.x += player.dashDir.x * DASH_SPEED * moveDt;
        player.pos.y += player.dashDir.y * DASH_SPEED * moveDt;
        player.ghosts.push_back({ player.pos, player.aimDir, 0.55f });

        player.dashTimer -= moveDt;
        if (player.dashTimer <= 0.0f) {
            player.isDashing = false;
        }
    }
    else {
        player.pos.x += moveInput.x * PLAYER_SPEED * moveDt;
        player.pos.y += moveInput.y * PLAYER_SPEED * moveDt;
    }

    if (player.pos.x < player.radius) player.pos.x = player.radius;
    if (player.pos.x > SCREEN_WIDTH - player.radius) player.pos.x = SCREEN_WIDTH - player.radius;
    if (player.pos.y < player.radius) player.pos.y = player.radius;
    if (player.pos.y > SCREEN_HEIGHT - player.radius) player.pos.y = SCREEN_HEIGHT - player.radius;

    // 6. 自訂射擊按鍵（支援滑鼠鍵或鍵盤鍵）
    if (allowShooting && IsInputDown(keys.shoot) && player.fireTimer <= 0.0f) {
        bool rapid = (player.rapidFireTimer > 0.0f);
        bool twin = (player.twinShotTimer > 0.0f);

        float bulletSpeed = rapid ? PLAYER_RAPID_BULLET_SPEED : PLAYER_BULLET_SPEED;
        float bulletLen = rapid ? (PLAYER_BULLET_LENGTH + 6.0f) : PLAYER_BULLET_LENGTH;
        float fireCd = rapid ? PLAYER_RAPID_FIRE_COOLDOWN : PLAYER_FIRE_COOLDOWN;
        Color bulletColor = twin ? GOLD : (rapid ? YELLOW : SKYBLUE);

        Vector2 baseMuzzle = {
            player.pos.x + player.aimDir.x * (player.radius + 10.0f),
            player.pos.y + player.aimDir.y * (player.radius + 10.0f)
        };

        if (twin) {
            Vector2 perp = { -player.aimDir.y, player.aimDir.x };
            Vector2 leftMuzzle = {
                baseMuzzle.x - perp.x * PLAYER_TWIN_OFFSET,
                baseMuzzle.y - perp.y * PLAYER_TWIN_OFFSET
            };
            Vector2 rightMuzzle = {
                baseMuzzle.x + perp.x * PLAYER_TWIN_OFFSET,
                baseMuzzle.y + perp.y * PLAYER_TWIN_OFFSET
            };
            SpawnBullet(bullets, leftMuzzle, player.aimDir,
                bulletSpeed, PLAYER_BULLET_RADIUS, bulletLen,
                PLAYER_BULLET_DAMAGE, true, bulletColor);
            SpawnBullet(bullets, rightMuzzle, player.aimDir,
                bulletSpeed, PLAYER_BULLET_RADIUS, bulletLen,
                PLAYER_BULLET_DAMAGE, true, bulletColor);
        }
        else {
            SpawnBullet(bullets, baseMuzzle, player.aimDir,
                bulletSpeed, PLAYER_BULLET_RADIUS, bulletLen,
                PLAYER_BULLET_DAMAGE, true, bulletColor);
        }

        player.fireTimer = fireCd;
    }

    // 7. 淡出衝刺殘影
    for (auto& g : player.ghosts) {
        g.alpha -= 3.6f * moveDt;
    }
    player.ghosts.erase(
        std::remove_if(player.ghosts.begin(), player.ghosts.end(),
            [](const DashGhost& g) { return g.alpha <= 0.0f; }),
        player.ghosts.end()
    );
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

static void DrawPlayerOverheadBars(const Player& player) {
    const int barW = 46;
    const int shieldH = 4;
    const int hpH = 5;
    const int dashH = 3;
    const int gap = 2;
    const int totalH = shieldH + hpH + dashH + gap * 2;

    int bx = static_cast<int>(player.pos.x - barW * 0.5f);
    bool flipBelow = (player.pos.y < 76.0f);
    int topY = flipBelow
        ? static_cast<int>(player.pos.y + player.radius + 18.0f)
        : static_cast<int>(player.pos.y - player.radius - 18.0f - totalH);

    DrawRectangle(bx - 2, topY - 2, barW + 4, totalH + 4, Fade(BLACK, 0.58f));

    DrawRectangle(bx, topY, barW, shieldH, Fade(DARKGRAY, 0.85f));
    if (player.shieldLayers > 0) {
        DrawRectangle(bx, topY, barW, shieldH, Color{ 90, 225, 255, 255 });
    }

    int hpY = topY + shieldH + gap;
    float hpRatio = static_cast<float>(player.hp) / static_cast<float>(player.maxHp);
    Color hpColor = (hpRatio > 0.5f) ? GREEN : ((hpRatio > 0.25f) ? YELLOW : RED);
    DrawRectangle(bx, hpY, barW, hpH, Fade(DARKGRAY, 0.85f));
    if (hpRatio > 0.0f) {
        DrawRectangle(bx, hpY, static_cast<int>(barW * hpRatio), hpH, hpColor);
    }

    int dashY = hpY + hpH + gap;
    float dashReady = 1.0f - (player.dashCooldownTimer / DASH_COOLDOWN);
    if (dashReady < 0.0f) dashReady = 0.0f;
    if (dashReady > 1.0f) dashReady = 1.0f;
    DrawRectangle(bx, dashY, barW, dashH, Fade(DARKGRAY, 0.85f));
    DrawRectangle(bx, dashY, static_cast<int>(barW * dashReady), dashH,
        (dashReady >= 1.0f) ? YELLOW : ORANGE);

    if (player.ultInvulnTimer > 0.0f) {
        const char* invText = TextFormat("INVULN %.1fs", player.ultInvulnTimer);
        int tw = MeasureGameText(invText, 12);
        int ty = flipBelow ? (dashY + dashH + 4) : (topY - 15);
        DrawGameText(invText, static_cast<int>(player.pos.x) - tw / 2, ty, 12, Color{ 130, 245, 255, 255 });
    }
}

void DrawPlayer(const Player& player) {
    bool twin = (player.twinShotTimer > 0.0f);
    bool rapid = (player.rapidFireTimer > 0.0f);
    float t = static_cast<float>(GetTime());

    // 0. 大招就緒光圈（每秒擴散一層）
    if (player.ultReadyPulseTimer > 0.0f) {
        float phase = std::fmod(player.ultReadyPulseTimer, 1.0f);
        float ringRadius = player.radius + 8.0f + phase * 42.0f;
        float alpha = (1.0f - phase);
        alpha *= alpha;

        DrawCircleLines(static_cast<int>(player.pos.x), static_cast<int>(player.pos.y),
            ringRadius, Fade(player.ultReadyColor, alpha * 0.9f));
        DrawCircleLines(static_cast<int>(player.pos.x), static_cast<int>(player.pos.y),
            ringRadius - 2.5f, Fade(GOLD, alpha * 0.65f));
    }

    // 破盾衝擊波特效
    if (player.shieldBreakWaveTimer > 0.0f) {
        float progress = 1.0f - (player.shieldBreakWaveTimer / PLAYER_SHIELD_BREAK_WAVE_TIME);
        float radius = player.radius + progress * (PLAYER_SHIELD_BREAK_RADIUS - player.radius);
        float alpha = 1.0f - progress;
        DrawCircleV(player.shieldBreakOrigin, radius, Fade(SKYBLUE, alpha * 0.20f));
        DrawCircleLines(static_cast<int>(player.shieldBreakOrigin.x),
            static_cast<int>(player.shieldBreakOrigin.y),
            radius, Fade(WHITE, alpha * 0.95f));
        DrawCircleLines(static_cast<int>(player.shieldBreakOrigin.x),
            static_cast<int>(player.shieldBreakOrigin.y),
            radius - 4.0f, Fade(SKYBLUE, alpha));
    }

    // 1. 戰機輪廓衝刺殘影
    for (const auto& g : player.ghosts) {
        DrawFighterSilhouette(g.pos, g.dir, Fade(SKYBLUE, g.alpha * 0.38f), Fade(WHITE, g.alpha * 0.55f));
    }

    // 2. 大招無敵光環
    if (player.ultInvulnTimer > 0.0f) {
        float pulse = 2.5f * std::sin(t * 14.0f);
        DrawCircleV(player.pos, player.radius + 17.0f + pulse, Fade(SKYBLUE, 0.22f));
        DrawCircleLines(static_cast<int>(player.pos.x), static_cast<int>(player.pos.y),
            player.radius + 15.0f + pulse, Color{ 120, 245, 255, 255 });
        DrawCircleLines(static_cast<int>(player.pos.x), static_cast<int>(player.pos.y),
            player.radius + 12.0f + pulse * 0.5f, Fade(WHITE, 0.85f));
    }

    // 3. 推進火焰與衝刺矢量推進光束
    if (player.isDashing) {
        Vector2 dDir = player.dashDir;
        Vector2 jetL = LocalToWorld(player.pos, dDir, -8.0f, -8.5f);
        Vector2 jetR = LocalToWorld(player.pos, dDir, -8.0f, 8.5f);
        Vector2 jetTip = LocalToWorld(player.pos, dDir, -56.0f, 0.0f);
        Vector2 coreL = LocalToWorld(player.pos, dDir, -8.0f, -3.5f);
        Vector2 coreR = LocalToWorld(player.pos, dDir, -8.0f, 3.5f);
        Vector2 coreTip = LocalToWorld(player.pos, dDir, -36.0f, 0.0f);

        DrawTriSafe(jetL, jetR, jetTip, Fade(Color{ 80, 225, 255, 255 }, 0.78f));
        DrawTriSafe(coreL, coreR, coreTip, WHITE);

        for (int s = -1; s <= 1; s += 2) {
            Vector2 sStart = LocalToWorld(player.pos, dDir, 8.0f, s * 14.0f);
            Vector2 sEnd = LocalToWorld(player.pos, dDir, -38.0f, s * 14.0f);
            DrawLineEx(sStart, sEnd, 2.0f, Fade(WHITE, 0.75f));
        }
    }
    else {
        float flicker = 4.0f * std::sin(t * 48.0f);
        float flameLen = 22.0f + flicker;
        Vector2 flameBaseL = LocalToWorld(player.pos, player.aimDir, -13.0f, -5.0f);
        Vector2 flameBaseR = LocalToWorld(player.pos, player.aimDir, -13.0f, 5.0f);
        Vector2 flameTip = LocalToWorld(player.pos, player.aimDir, -13.0f - flameLen, 0.0f);
        Vector2 innerL = LocalToWorld(player.pos, player.aimDir, -13.0f, -2.5f);
        Vector2 innerR = LocalToWorld(player.pos, player.aimDir, -13.0f, 2.5f);
        Vector2 innerTip = LocalToWorld(player.pos, player.aimDir, -13.0f - flameLen * 0.55f, 0.0f);

        Color flameOuter = twin ? ORANGE : (rapid ? YELLOW : Color{ 45, 195, 255, 255 });
        DrawTriSafe(flameBaseL, flameBaseR, flameTip, Fade(flameOuter, 0.85f));
        DrawTriSafe(innerL, innerR, innerTip, WHITE);
    }

    // 4. 機體配色
    bool flashingWhite = (player.invulnTimer > 0.0f && static_cast<int>(player.invulnTimer * 18) % 2 == 0);
    Color wingColor = Color{ 32, 92, 195, 255 };
    Color bodyColor = Color{ 70, 165, 255, 255 };
    Color trimColor = twin ? GOLD : (rapid ? YELLOW : Color{ 170, 235, 255, 255 });
    Color canopyColor = Color{ 195, 250, 255, 255 };

    if (player.isDashing) {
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
        Vector2 lStart = LocalToWorld(player.pos, player.aimDir, -1.0f, -PLAYER_TWIN_OFFSET - 1.5f);
        Vector2 lEnd = LocalToWorld(player.pos, player.aimDir, 20.0f, -PLAYER_TWIN_OFFSET - 1.5f);
        Vector2 rStart = LocalToWorld(player.pos, player.aimDir, -1.0f, PLAYER_TWIN_OFFSET + 1.5f);
        Vector2 rEnd = LocalToWorld(player.pos, player.aimDir, 20.0f, PLAYER_TWIN_OFFSET + 1.5f);
        DrawLineEx(lStart, lEnd, 4.0f, flashingWhite ? WHITE : GOLD);
        DrawLineEx(rStart, rEnd, 4.0f, flashingWhite ? WHITE : GOLD);
        DrawCircleV(lEnd, 2.5f, WHITE);
        DrawCircleV(rEnd, 2.5f, WHITE);
    }

    // 6. Phantom 前掠翼戰機主體
    Vector2 nose = LocalToWorld(player.pos, player.aimDir, 22.0f, 0.0f);
    Vector2 shoulderL = LocalToWorld(player.pos, player.aimDir, 4.0f, -6.5f);
    Vector2 shoulderR = LocalToWorld(player.pos, player.aimDir, 4.0f, 6.5f);
    Vector2 wingTipL = LocalToWorld(player.pos, player.aimDir, -9.0f, -20.0f);
    Vector2 wingTipR = LocalToWorld(player.pos, player.aimDir, -9.0f, 20.0f);
    Vector2 wingBackL = LocalToWorld(player.pos, player.aimDir, -14.0f, -15.0f);
    Vector2 wingBackR = LocalToWorld(player.pos, player.aimDir, -14.0f, 15.0f);
    Vector2 rearL = LocalToWorld(player.pos, player.aimDir, -9.0f, -6.0f);
    Vector2 rearR = LocalToWorld(player.pos, player.aimDir, -9.0f, 6.0f);
    Vector2 tail = LocalToWorld(player.pos, player.aimDir, -15.0f, 0.0f);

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

    Vector2 cockF = LocalToWorld(player.pos, player.aimDir, 10.0f, 0.0f);
    Vector2 cockL = LocalToWorld(player.pos, player.aimDir, 1.0f, -3.8f);
    Vector2 cockR = LocalToWorld(player.pos, player.aimDir, 1.0f, 3.8f);
    Vector2 cockB = LocalToWorld(player.pos, player.aimDir, -5.5f, 0.0f);
    DrawTriSafe(cockF, cockL, cockB, canopyColor);
    DrawTriSafe(cockF, cockR, cockB, canopyColor);

    // 7. 1 層實體六邊能量護盾
    if (player.shieldLayers > 0) {
        float shieldRot = t * 38.0f;
        DrawCircleV(player.pos, player.radius + 9.0f, Fade(SKYBLUE, 0.13f));
        DrawPolyLinesEx(player.pos, 6, player.radius + 11.0f, shieldRot, 2.4f, Color{ 95, 230, 255, 255 });
    }

    DrawPlayerOverheadBars(player);
}

bool IsPlayerInvincible(const Player& player) {
    return player.isDashing || player.invulnTimer > 0.0f || player.ultInvulnTimer > 0.0f;
}

bool DamagePlayer(Player& player, int amount) {
    if (IsPlayerInvincible(player) || amount <= 0) return false;

    if (player.shieldLayers > 0) {
        player.shieldLayers -= 1;
        player.invulnTimer = PLAYER_SHIELD_BREAK_INVULN;
        player.shieldBreakWaveTimer = PLAYER_SHIELD_BREAK_WAVE_TIME;
        player.shieldBreakOrigin = player.pos;
        return true;
    }

    player.hp -= amount;
    if (player.hp < 0) player.hp = 0;
    player.invulnTimer = PLAYER_HURT_INVULN;
    return false;
}

void HealPlayer(Player& player, int amount) {
    player.hp += amount;
    if (player.hp > player.maxHp) player.hp = player.maxHp;
}

void AddPlayerShield(Player& player, int layers) {
    player.shieldLayers += layers;
    if (player.shieldLayers > player.maxShieldLayers) {
        player.shieldLayers = player.maxShieldLayers;
    }
}

void ApplyRapidFireBuff(Player& player, float duration) {
    player.rapidFireTimer = duration;
}

void ApplyTwinShotBuff(Player& player, float duration) {
    player.twinShotTimer = duration;
}