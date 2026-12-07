#include "player.h"
#include "config.h"
#include <algorithm>
#include <cmath>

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
    player.ghosts.clear();
}

void UpdatePlayer(Player& player, std::vector<Bullet>& bullets,
    float moveDt, float skillCdDt, float realDt, bool allowShooting) {
    // 1. 計算滑鼠瞄準方向
    Vector2 mousePos = GetMousePosition();
    Vector2 toMouse = { mousePos.x - player.pos.x, mousePos.y - player.pos.y };
    float aimLen = std::sqrt(toMouse.x * toMouse.x + toMouse.y * toMouse.y);
    if (aimLen > 0.0001f) {
        player.aimDir = { toMouse.x / aimLen, toMouse.y / aimLen };
    }

    // 2. 讀取 WASD 移動輸入並正規化
    Vector2 moveInput = { 0.0f, 0.0f };
    if (IsKeyDown(KEY_W)) moveInput.y -= 1.0f;
    if (IsKeyDown(KEY_S)) moveInput.y += 1.0f;
    if (IsKeyDown(KEY_A)) moveInput.x -= 1.0f;
    if (IsKeyDown(KEY_D)) moveInput.x += 1.0f;

    float moveLen = std::sqrt(moveInput.x * moveInput.x + moveInput.y * moveInput.y);
    if (moveLen > 0.0001f) {
        moveInput.x /= moveLen;
        moveInput.y /= moveLen;
    }

    // 3. 更新冷卻與計時器
    // 技能冷卻與 Buff 倒數吃 skillCdDt（大招 1 開啟時會同步變慢）
    if (player.dashCooldownTimer > 0.0f) player.dashCooldownTimer -= skillCdDt;
    if (player.rapidFireTimer > 0.0f) player.rapidFireTimer -= skillCdDt;
    if (player.twinShotTimer > 0.0f) player.twinShotTimer -= skillCdDt;

    // 射擊間隔、無敵時間與破盾特效吃 realDt
    if (player.fireTimer > 0.0f) player.fireTimer -= realDt;
    if (player.invulnTimer > 0.0f) player.invulnTimer -= realDt;
    if (player.ultInvulnTimer > 0.0f) player.ultInvulnTimer -= realDt;
    if (player.shieldBreakWaveTimer > 0.0f) player.shieldBreakWaveTimer -= realDt;

    if (player.dashCooldownTimer < 0.0f) player.dashCooldownTimer = 0.0f;
    if (player.rapidFireTimer < 0.0f) player.rapidFireTimer = 0.0f;
    if (player.twinShotTimer < 0.0f) player.twinShotTimer = 0.0f;
    if (player.invulnTimer < 0.0f) player.invulnTimer = 0.0f;
    if (player.ultInvulnTimer < 0.0f) player.ultInvulnTimer = 0.0f;

    // 4. 觸發 Phantom Dash（空白鍵）
    if (IsKeyPressed(KEY_SPACE) && !player.isDashing && player.dashCooldownTimer <= 0.0f) {
        player.isDashing = true;
        player.dashTimer = DASH_DURATION;
        player.dashCooldownTimer = DASH_COOLDOWN;
        player.dashDir = (moveLen > 0.0001f) ? moveInput : player.aimDir;
    }

    // 5. 位移更新
    if (player.isDashing) {
        player.pos.x += player.dashDir.x * DASH_SPEED * moveDt;
        player.pos.y += player.dashDir.y * DASH_SPEED * moveDt;
        player.ghosts.push_back({ player.pos, 0.6f });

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

    // 6. 滑鼠左鍵射擊
    if (allowShooting && IsMouseButtonDown(MOUSE_BUTTON_LEFT) && player.fireTimer <= 0.0f) {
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
        g.alpha -= 3.5f * moveDt;
    }
    player.ghosts.erase(
        std::remove_if(player.ghosts.begin(), player.ghosts.end(),
            [](const DashGhost& g) { return g.alpha <= 0.0f; }),
        player.ghosts.end()
    );
}

static void DrawPlayerOverheadBars(const Player& player) {
    const int barW = 46;
    const int shieldH = 4;
    const int hpH = 5;
    const int dashH = 3;
    const int gap = 2;
    const int totalH = shieldH + hpH + dashH + gap * 2;

    int bx = static_cast<int>(player.pos.x - barW * 0.5f);
    bool flipBelow = (player.pos.y < 68.0f);
    int topY = flipBelow
        ? static_cast<int>(player.pos.y + player.radius + 14.0f)
        : static_cast<int>(player.pos.y - player.radius - 14.0f - totalH);

    DrawRectangle(bx - 2, topY - 2, barW + 4, totalH + 4, Fade(BLACK, 0.58f));

    // 1. 護盾層數條（1 層滿藍，0 層暗灰）
    DrawRectangle(bx, topY, barW, shieldH, Fade(DARKGRAY, 0.85f));
    if (player.shieldLayers > 0) {
        DrawRectangle(bx, topY, barW, shieldH, Color{ 90, 225, 255, 255 });
    }

    // 2. 血量條
    int hpY = topY + shieldH + gap;
    float hpRatio = static_cast<float>(player.hp) / static_cast<float>(player.maxHp);
    Color hpColor = (hpRatio > 0.5f) ? GREEN : ((hpRatio > 0.25f) ? YELLOW : RED);
    DrawRectangle(bx, hpY, barW, hpH, Fade(DARKGRAY, 0.85f));
    if (hpRatio > 0.0f) {
        DrawRectangle(bx, hpY, static_cast<int>(barW * hpRatio), hpH, hpColor);
    }

    // 3. Dash 冷卻條
    int dashY = hpY + hpH + gap;
    float dashReady = 1.0f - (player.dashCooldownTimer / DASH_COOLDOWN);
    if (dashReady < 0.0f) dashReady = 0.0f;
    if (dashReady > 1.0f) dashReady = 1.0f;
    DrawRectangle(bx, dashY, barW, dashH, Fade(DARKGRAY, 0.85f));
    DrawRectangle(bx, dashY, static_cast<int>(barW * dashReady), dashH,
        (dashReady >= 1.0f) ? YELLOW : ORANGE);

    // 若有大招無敵倒數，顯示在狀態條外側
    if (player.ultInvulnTimer > 0.0f) {
        const char* invText = TextFormat("INVULN %.1fs", player.ultInvulnTimer);
        int tw = MeasureText(invText, 11);
        int ty = flipBelow ? (dashY + dashH + 4) : (topY - 14);
        DrawText(invText, static_cast<int>(player.pos.x) - tw / 2, ty, 11, Color{ 130, 245, 255, 255 });
    }
}

void DrawPlayer(const Player& player) {
    bool twin = (player.twinShotTimer > 0.0f);
    bool rapid = (player.rapidFireTimer > 0.0f);

    // 破盾衝擊波特效（青白擴散環）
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

    for (const auto& g : player.ghosts) {
        DrawCircleV(g.pos, player.radius, Fade(SKYBLUE, g.alpha));
    }

    // 大招無敵光環（Chrono / Restore）
    if (player.ultInvulnTimer > 0.0f) {
        float pulse = 2.5f * std::sin(static_cast<float>(GetTime()) * 14.0f);
        DrawCircleV(player.pos, player.radius + 14.0f + pulse, Fade(SKYBLUE, 0.24f));
        DrawCircleLines(static_cast<int>(player.pos.x), static_cast<int>(player.pos.y),
            player.radius + 12.0f + pulse, Color{ 120, 245, 255, 255 });
        DrawCircleLines(static_cast<int>(player.pos.x), static_cast<int>(player.pos.y),
            player.radius + 9.0f + pulse * 0.5f, Fade(WHITE, 0.85f));
    }

    // 破盾／受擊閃白無敵效果
    bool flashingWhite = (player.invulnTimer > 0.0f && static_cast<int>(player.invulnTimer * 18) % 2 == 0);
    Color bodyColor = BLUE;
    if (player.isDashing) {
        bodyColor = Fade(SKYBLUE, 0.75f);
    }
    else if (flashingWhite) {
        bodyColor = WHITE;
    }

    // 單管或雙管槍管
    Color gunColor = flashingWhite ? WHITE : (twin ? GOLD : (rapid ? YELLOW : LIGHTGRAY));
    if (twin) {
        Vector2 perp = { -player.aimDir.y, player.aimDir.x };
        float gunLen = player.radius + 12.0f;

        Vector2 lStart = { player.pos.x - perp.x * PLAYER_TWIN_OFFSET, player.pos.y - perp.y * PLAYER_TWIN_OFFSET };
        Vector2 lEnd = { lStart.x + player.aimDir.x * gunLen, lStart.y + player.aimDir.y * gunLen };
        Vector2 rStart = { player.pos.x + perp.x * PLAYER_TWIN_OFFSET, player.pos.y + perp.y * PLAYER_TWIN_OFFSET };
        Vector2 rEnd = { rStart.x + player.aimDir.x * gunLen, rStart.y + player.aimDir.y * gunLen };

        DrawLineEx(lStart, lEnd, 4.5f, gunColor);
        DrawLineEx(rStart, rEnd, 4.5f, gunColor);
    }
    else {
        Vector2 gunEnd = {
            player.pos.x + player.aimDir.x * (player.radius + 10.0f),
            player.pos.y + player.aimDir.y * (player.radius + 10.0f)
        };
        DrawLineEx(player.pos, gunEnd, 5.0f, gunColor);
    }

    DrawCircleV(player.pos, player.radius, bodyColor);
    DrawCircleLines(static_cast<int>(player.pos.x), static_cast<int>(player.pos.y), player.radius,
        twin ? GOLD : (rapid ? YELLOW : WHITE));

    // 1 層實體護盾外框（青藍六邊能量盾）
    if (player.shieldLayers > 0) {
        float shieldRot = static_cast<float>(GetTime()) * 35.0f;
        DrawCircleV(player.pos, player.radius + 6.5f, Fade(SKYBLUE, 0.14f));
        DrawPolyLinesEx(player.pos, 6, player.radius + 8.0f, shieldRot, 2.5f, Color{ 95, 225, 255, 255 });
    }

    DrawPlayerOverheadBars(player);
}

bool IsPlayerInvincible(const Player& player) {
    return player.isDashing || player.invulnTimer > 0.0f || player.ultInvulnTimer > 0.0f;
}

bool DamagePlayer(Player& player, int amount) {
    if (IsPlayerInvincible(player) || amount <= 0) return false;

    // 擁有護盾層數：抵擋整次攻擊、護盾碎裂、進入更長閃白無敵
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