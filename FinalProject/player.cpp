#include "player.h"
#include "config.h"
#include <algorithm>
#include <cmath>

void InitPlayer(Player& player) {
    player.pos = { SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT * 0.7f };
    player.aimDir = { 0.0f, -1.0f };
    player.radius = PLAYER_RADIUS;
    player.hp = PLAYER_MAX_HP;
    player.maxHp = PLAYER_MAX_HP;
    player.shield = 30;  // 預設給一點護盾，方便直接測試護盾抵傷
    player.maxShield = PLAYER_MAX_SHIELD;

    player.fireTimer = 0.0f;

    player.isDashing = false;
    player.dashDir = { 0.0f, -1.0f };
    player.dashTimer = 0.0f;
    player.dashCooldownTimer = 0.0f;

    player.invulnTimer = 0.0f;
    player.ghosts.clear();
}

void UpdatePlayer(Player& player, std::vector<Bullet>& bullets, float dt) {
    // 1. 計算滑鼠瞄準方向
    Vector2 mousePos = GetMousePosition();
    Vector2 toMouse = { mousePos.x - player.pos.x, mousePos.y - player.pos.y };
    float aimLen = std::sqrt(toMouse.x * toMouse.x + toMouse.y * toMouse.y);
    if (aimLen > 0.0001f) {
        player.aimDir = { toMouse.x / aimLen, toMouse.y / aimLen };
    }

    // 2. 讀取 WASD 移動輸入並正規化（避免斜走變快）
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

    // 3. 更新冷卻與無敵時間
    if (player.fireTimer > 0.0f) player.fireTimer -= dt;
    if (player.dashCooldownTimer > 0.0f) player.dashCooldownTimer -= dt;
    if (player.invulnTimer > 0.0f) player.invulnTimer -= dt;

    // 4. 觸發 Phantom Dash（空白鍵）
    if (IsKeyPressed(KEY_SPACE) && !player.isDashing && player.dashCooldownTimer <= 0.0f) {
        player.isDashing = true;
        player.dashTimer = DASH_DURATION;
        player.dashCooldownTimer = DASH_COOLDOWN;
        player.dashDir = (moveLen > 0.0001f) ? moveInput : player.aimDir;
    }

    // 5. 位移更新
    if (player.isDashing) {
        player.pos.x += player.dashDir.x * DASH_SPEED * dt;
        player.pos.y += player.dashDir.y * DASH_SPEED * dt;
        player.ghosts.push_back({ player.pos, 0.6f });

        player.dashTimer -= dt;
        if (player.dashTimer <= 0.0f) {
            player.isDashing = false;
        }
    }
    else {
        player.pos.x += moveInput.x * PLAYER_SPEED * dt;
        player.pos.y += moveInput.y * PLAYER_SPEED * dt;
    }

    // 限制在視窗範圍內
    if (player.pos.x < player.radius) player.pos.x = player.radius;
    if (player.pos.x > SCREEN_WIDTH - player.radius) player.pos.x = SCREEN_WIDTH - player.radius;
    if (player.pos.y < player.radius) player.pos.y = player.radius;
    if (player.pos.y > SCREEN_HEIGHT - player.radius) player.pos.y = SCREEN_HEIGHT - player.radius;

    // 6. 滑鼠左鍵射擊
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && player.fireTimer <= 0.0f) {
        Vector2 muzzle = {
            player.pos.x + player.aimDir.x * (player.radius + 6.0f),
            player.pos.y + player.aimDir.y * (player.radius + 6.0f)
        };
        SpawnBullet(bullets, muzzle, player.aimDir,
            PLAYER_BULLET_SPEED, PLAYER_BULLET_RADIUS,
            PLAYER_BULLET_DAMAGE, true, SKYBLUE);
        player.fireTimer = PLAYER_FIRE_COOLDOWN;
    }

    // 7. 淡出衝刺殘影
    for (auto& g : player.ghosts) {
        g.alpha -= 3.5f * dt;
    }
    player.ghosts.erase(
        std::remove_if(player.ghosts.begin(), player.ghosts.end(),
            [](const DashGhost& g) { return g.alpha <= 0.0f; }),
        player.ghosts.end()
    );
}

void DrawPlayer(const Player& player) {
    // 畫殘影
    for (const auto& g : player.ghosts) {
        DrawCircleV(g.pos, player.radius, Fade(SKYBLUE, g.alpha));
    }

    // 決定玩家本體顏色（衝刺為亮藍、受擊無敵閃爍）
    Color bodyColor = BLUE;
    if (player.isDashing) {
        bodyColor = Fade(SKYBLUE, 0.75f);
    }
    else if (player.invulnTimer > 0.0f && static_cast<int>(player.invulnTimer * 20) % 2 == 0) {
        bodyColor = WHITE;
    }

    // 畫瞄準槍管
    Vector2 gunEnd = {
        player.pos.x + player.aimDir.x * (player.radius + 10.0f),
        player.pos.y + player.aimDir.y * (player.radius + 10.0f)
    };
    DrawLineEx(player.pos, gunEnd, 5.0f, LIGHTGRAY);

    // 畫本體與護盾外圈
    DrawCircleV(player.pos, player.radius, bodyColor);
    DrawCircleLines(static_cast<int>(player.pos.x), static_cast<int>(player.pos.y), player.radius, WHITE);

    if (player.shield > 0) {
        DrawCircleLines(static_cast<int>(player.pos.x), static_cast<int>(player.pos.y), player.radius + 5.0f, SKYBLUE);
    }
}

bool IsPlayerInvincible(const Player& player) {
    return player.isDashing || player.invulnTimer > 0.0f;
}

void DamagePlayer(Player& player, int amount) {
    if (IsPlayerInvincible(player) || amount <= 0) return;

    if (player.shield > 0) {
        int absorbed = (player.shield >= amount) ? amount : player.shield;
        player.shield -= absorbed;
        amount -= absorbed;
    }

    player.hp -= amount;
    if (player.hp < 0) player.hp = 0;

    player.invulnTimer = PLAYER_HURT_INVULN;
}