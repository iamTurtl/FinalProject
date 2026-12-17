#include "enemy.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace PhantomDash {

    static constexpr float BOSS_PHASE2_TRANSITION_DURATION = 1.8f;

    static Vector2 NormalizeVec(Vector2 v) {
        float len = std::sqrt(v.x * v.x + v.y * v.y);
        if (len < 0.0001f) return { 0.0f, 1.0f };
        return { v.x / len, v.y / len };
    }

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

    static Vector2 RotateTowards(Vector2 current, Vector2 target, float maxDeltaAngle) {
        float curAngle = std::atan2(current.y, current.x);
        float tgtAngle = std::atan2(target.y, target.x);
        float diff = tgtAngle - curAngle;

        while (diff > PI) diff -= 2.0f * PI;
        while (diff < -PI) diff += 2.0f * PI;

        if (diff > maxDeltaAngle) diff = maxDeltaAngle;
        if (diff < -maxDeltaAngle) diff = -maxDeltaAngle;

        float nextAngle = curAngle + diff;
        return { std::cos(nextAngle), std::sin(nextAngle) };
    }

    Enemy::Enemy(EnemyType type, Vector2 pos, int existingGuards)
        : Entity(pos, 18.0f, true), type_(type) {
        if (type_ == EnemyType::CHASER) {
            radius_ = CHASER_RADIUS;
            speed_ = CHASER_SPEED;
            hp_ = CHASER_MAX_HP;
            maxHp_ = CHASER_MAX_HP;
            contactDamage_ = CHASER_CONTACT_DAMAGE;
            scoreValue_ = CHASER_SCORE;
        }
        else if (type_ == EnemyType::SNIPER) {
            radius_ = SNIPER_RADIUS;
            speed_ = SNIPER_SPEED;
            hp_ = SNIPER_MAX_HP;
            maxHp_ = SNIPER_MAX_HP;
            contactDamage_ = SNIPER_CONTACT_DAMAGE;
            scoreValue_ = SNIPER_SCORE;
            shootTimer_ = 1.6f;
        }
        else if (type_ == EnemyType::SHIELDED_GUARD) {
            float startAngle = (existingGuards % 2 == 0) ? (PI * 0.5f - 0.35f) : (PI * 0.5f + 0.35f);
            float startRadius = BOSS_RADIUS + 14.0f;
            pos_ = {
                BOSS_POS_X + std::cos(startAngle) * startRadius,
                BOSS_POS_Y + std::sin(startAngle) * startRadius
            };
            radius_ = GUARD_RADIUS;
            speed_ = 0.0f;
            hp_ = GUARD_MAX_HP;
            maxHp_ = GUARD_MAX_HP;
            shieldHp_ = GUARD_SHIELD_MAX_HP;
            maxShieldHp_ = GUARD_SHIELD_MAX_HP;
            shieldRegenTimer_ = 0.0f;
            guardOrbitAngle_ = startAngle;
            guardCurrentRadius_ = startRadius;
            facingDir_ = { std::cos(startAngle), std::sin(startAngle) };
            contactDamage_ = GUARD_CONTACT_DAMAGE;
            scoreValue_ = GUARD_SCORE;
        }
        else if (type_ == EnemyType::BOSS) {
            pos_ = { BOSS_POS_X, BOSS_POS_Y };
            radius_ = BOSS_RADIUS;
            speed_ = 0.0f;
            hp_ = BOSS_MAX_HP;
            maxHp_ = BOSS_MAX_HP;
            contactDamage_ = BOSS_CONTACT_DAMAGE;
            scoreValue_ = BOSS_SCORE;
            bossPhase_ = 1;
            bossPattern_ = 0;
            shootTimer_ = 1.2f;
            patternTimer_ = BOSS_PATTERN_DURATION;
        }
    }

    void Enemy::ApplyKnockback(Vector2 fromPos, float speed, float duration) {
        if (type_ != EnemyType::CHASER && type_ != EnemyType::SNIPER) return;

        Vector2 away = NormalizeVec({ pos_.x - fromPos.x, pos_.y - fromPos.y });
        knockbackVel_ = { away.x * speed, away.y * speed };
        knockbackTimer_ = duration;

        if (type_ == EnemyType::SNIPER && isCharging_) {
            isCharging_ = false;
            aimLocked_ = false;
            shootTimer_ = 1.2f;
        }
    }

    bool Enemy::IsInvulnerable() const {
        return (type_ == EnemyType::BOSS && (phase2TransitionTimer_ > 0.0f || hp_ <= 0));
    }

    bool Enemy::TakeDamage(int damage, float flashDuration) {
        if (!active_ || IsInvulnerable() || damage <= 0) return false;

        hp_ -= damage;
        hitFlashTimer_ = flashDuration;
        if (hp_ <= 0) {
            if (type_ == EnemyType::BOSS) {
                hp_ = 0;
                return false;
            }
            hp_ = 0;
            active_ = false;
            return true;
        }
        return false;
    }

    bool Enemy::TryBlockWithShield(Vector2 bulletPos, int damage) {
        if (type_ != EnemyType::SHIELDED_GUARD || shieldHp_ <= 0) return false;

        Vector2 arcCenter = {
            pos_.x - facingDir_.x * 10.0f,
            pos_.y - facingDir_.y * 10.0f
        };
        float shieldRadius = radius_ + 22.0f;

        float dx = bulletPos.x - arcCenter.x;
        float dy = bulletPos.y - arcCenter.y;
        float dist = std::sqrt(dx * dx + dy * dy);
        if (dist > shieldRadius + 12.0f || dist < shieldRadius - 22.0f) return false;

        Vector2 toBullet = NormalizeVec({ dx, dy });
        float dot = facingDir_.x * toBullet.x + facingDir_.y * toBullet.y;
        float threshold = std::cos(GUARD_SHIELD_HALF_ANGLE_DEG * DEG2RAD);
        if (dot < threshold) return false;

        DamageShield(damage);
        return true;
    }

    void Enemy::DamageShield(int damage) {
        if (type_ != EnemyType::SHIELDED_GUARD || shieldHp_ <= 0) return;
        shieldHp_ -= damage;
        shieldFlashTimer_ = 0.12f;
        if (shieldHp_ <= 0) {
            shieldHp_ = 0;
            shieldRegenTimer_ = GUARD_SHIELD_REGEN_TIME;
        }
    }

    void Enemy::BreakShield() {
        if (type_ != EnemyType::SHIELDED_GUARD || shieldHp_ <= 0) return;
        shieldHp_ = 0;
        shieldRegenTimer_ = GUARD_SHIELD_REGEN_TIME;
        shieldFlashTimer_ = 0.2f;
    }

    void Enemy::SetMergedShieldHp(int hp, bool flash) {
        if (hp <= 0) {
            shieldHp_ = 0;
            shieldRegenTimer_ = GUARD_SHIELD_REGEN_TIME;
            shieldFlashTimer_ = 0.2f;
        }
        else {
            shieldHp_ = hp;
            if (flash) shieldFlashTimer_ = 0.12f;
        }
    }

    void Enemy::ForcePhase2() {
        if (type_ == EnemyType::BOSS && hp_ > maxHp_ / 2) {
            hp_ = maxHp_ / 2;
        }
    }

    bool Enemy::ConsumePhase2Shockwave() {
        if (!phase2ShockwavePending_) return false;
        phase2ShockwavePending_ = false;
        return true;
    }

    void Enemy::StepKnockback(float dt) {
        knockbackTimer_ -= dt;
        pos_.x += knockbackVel_.x * dt;
        pos_.y += knockbackVel_.y * dt;

        float damp = std::exp(-6.5f * dt);
        knockbackVel_.x *= damp;
        knockbackVel_.y *= damp;

        if (pos_.x < radius_) pos_.x = radius_;
        if (pos_.x > SCREEN_WIDTH - radius_) pos_.x = SCREEN_WIDTH - radius_;
        if (pos_.y < radius_) pos_.y = radius_;
        if (pos_.y > SCREEN_HEIGHT - radius_) pos_.y = SCREEN_HEIGHT - radius_;
    }

    void Enemy::UpdateSniper(const Vector2& playerPos, std::vector<Bullet>& bullets, float dt) {
        if (knockbackTimer_ > 0.0f) {
            StepKnockback(dt);
            return;
        }

        Vector2 toPlayer = { playerPos.x - pos_.x, playerPos.y - pos_.y };
        float dist = std::sqrt(toPlayer.x * toPlayer.x + toPlayer.y * toPlayer.y);
        Vector2 dir = NormalizeVec(toPlayer);

        bool insideArena = (pos_.x > 45.0f && pos_.x < SCREEN_WIDTH - 45.0f &&
            pos_.y > 260.0f && pos_.y < SCREEN_HEIGHT - 45.0f);

        if (!insideArena) {
            Vector2 toCenter = NormalizeVec({ SCREEN_WIDTH * 0.5f - pos_.x, SCREEN_HEIGHT * 0.62f - pos_.y });
            pos_.x += toCenter.x * speed_ * 1.4f * dt;
            pos_.y += toCenter.y * speed_ * 1.4f * dt;
            facingDir_ = dir;
            return;
        }

        shootTimer_ -= dt;
        isCharging_ = (shootTimer_ <= SNIPER_CHARGE_TIME);
        aimLocked_ = (shootTimer_ <= SNIPER_LOCK_TIME);

        if (!isCharging_) {
            if (dist > SNIPER_PREFERRED_DIST + 40.0f) {
                pos_.x += dir.x * speed_ * dt;
                pos_.y += dir.y * speed_ * dt;
            }
            else if (dist < SNIPER_PREFERRED_DIST - 80.0f) {
                pos_.x -= dir.x * speed_ * 0.85f * dt;
                pos_.y -= dir.y * speed_ * 0.85f * dt;
            }
            facingDir_ = dir;
        }
        else if (!aimLocked_) {
            facingDir_ = dir;
        }

        if (pos_.x < 35.0f) pos_.x = 35.0f;
        if (pos_.x > SCREEN_WIDTH - 35.0f) pos_.x = SCREEN_WIDTH - 35.0f;
        if (pos_.y < 260.0f) pos_.y = 260.0f;
        if (pos_.y > SCREEN_HEIGHT - 35.0f) pos_.y = SCREEN_HEIGHT - 35.0f;

        if (shootTimer_ <= 0.0f) {
            Vector2 muzzle = {
                pos_.x + facingDir_.x * (radius_ + 8.0f),
                pos_.y + facingDir_.y * (radius_ + 8.0f)
            };
            SpawnBullet(bullets, muzzle, facingDir_,
                SNIPER_BULLET_SPEED, SNIPER_BULLET_RADIUS, SNIPER_BULLET_LENGTH,
                SNIPER_BULLET_DAMAGE, false, MAGENTA);
            shootTimer_ = SNIPER_FIRE_COOLDOWN;
            isCharging_ = false;
            aimLocked_ = false;
        }
    }

    void Enemy::UpdateGuard(const Vector2& playerPos, float targetAngle, float dt) {
        float angleDiff = targetAngle - guardOrbitAngle_;
        float maxStep = GUARD_ORBIT_SPEED * dt;
        if (angleDiff > maxStep) angleDiff = maxStep;
        if (angleDiff < -maxStep) angleDiff = -maxStep;
        guardOrbitAngle_ += angleDiff;

        if (guardCurrentRadius_ < GUARD_ORBIT_RADIUS) {
            guardCurrentRadius_ += 150.0f * dt;
            if (guardCurrentRadius_ > GUARD_ORBIT_RADIUS) {
                guardCurrentRadius_ = GUARD_ORBIT_RADIUS;
            }
        }

        pos_ = {
            BOSS_POS_X + std::cos(guardOrbitAngle_) * guardCurrentRadius_,
            BOSS_POS_Y + std::sin(guardOrbitAngle_) * guardCurrentRadius_
        };

        Vector2 dirToPlayer = NormalizeVec({ playerPos.x - pos_.x, playerPos.y - pos_.y });
        facingDir_ = RotateTowards(facingDir_, dirToPlayer, GUARD_TURN_SPEED * dt);

        if (shieldHp_ <= 0) {
            shieldRegenTimer_ -= dt;
            if (shieldRegenTimer_ <= 0.0f) {
                shieldHp_ = maxShieldHp_;
                shieldRegenTimer_ = 0.0f;
                shieldFlashTimer_ = 0.2f;
            }
        }
    }

    void Enemy::UpdateBoss(const Vector2& playerPos, std::vector<Bullet>& bullets, float dt) {
        if (hp_ <= 0) {
            visualAngle_ += 18.0f * dt;
            return;
        }

        bool phase2 = (hp_ <= maxHp_ / 2);
        if (phase2 && bossPhase_ == 1) {
            bossPhase_ = 2;
            phase2TransitionTimer_ = BOSS_PHASE2_TRANSITION_DURATION;
            shootTimer_ = 0.5f;
        }

        if (phase2TransitionTimer_ > 0.0f) {
            phase2TransitionTimer_ -= dt;
            if (phase2TransitionTimer_ <= 0.0f) {
                phase2TransitionTimer_ = 0.0f;
                phase2ShockwavePending_ = true;
            }
            visualAngle_ += 190.0f * dt;
            return;
        }

        visualAngle_ += (phase2 ? 44.0f : 22.0f) * dt;

        patternTimer_ -= dt;
        if (patternTimer_ <= 0.0f) {
            bossPattern_ = (bossPattern_ + 1) % 3;
            patternTimer_ = BOSS_PATTERN_DURATION;
            shootTimer_ = 0.45f;
        }

        shootTimer_ -= dt;
        if (shootTimer_ > 0.0f) return;

        float spawnDist = radius_ - 8.0f;

        if (bossPattern_ == 0) {
            Vector2 toPlayer = NormalizeVec({ playerPos.x - pos_.x, playerPos.y - pos_.y });
            float baseAngle = std::atan2(toPlayer.y, toPlayer.x);
            int count = phase2 ? 7 : 5;
            float spreadStep = (phase2 ? 15.0f : 17.0f) * DEG2RAD;
            int half = count / 2;

            float bRadius = phase2 ? 13.5f : 12.0f;
            float bLength = phase2 ? 28.0f : 24.0f;
            float bSpeed = phase2 ? 195.0f : 170.0f;
            Color bColor = phase2 ? RED : ORANGE;

            for (int i = -half; i <= half; ++i) {
                float a = baseAngle + i * spreadStep;
                Vector2 dir = { std::cos(a), std::sin(a) };
                Vector2 origin = { pos_.x + dir.x * spawnDist, pos_.y + dir.y * spawnDist };
                SpawnBullet(bullets, origin, dir, bSpeed, bRadius, bLength, BOSS_BULLET_DAMAGE, false, bColor);
            }
            shootTimer_ = phase2 ? 1.05f : 1.25f;
        }
        else if (bossPattern_ == 1) {
            int count = phase2 ? 18 : 14;
            float step = (2.0f * PI) / static_cast<float>(count);
            for (int i = 0; i < count; ++i) {
                float a = patternAngle_ + i * step;
                Vector2 dir = { std::cos(a), std::sin(a) };
                Vector2 origin = { pos_.x + dir.x * spawnDist, pos_.y + dir.y * spawnDist };

                if (phase2 && (i % 2 == 0)) {
                    SpawnBullet(bullets, origin, dir, 185.0f, 11.0f, 22.0f,
                        BOSS_BULLET_DAMAGE, false, GOLD);
                }
                else if (phase2) {
                    SpawnBullet(bullets, origin, dir, 215.0f, 4.5f, 16.0f,
                        BOSS_BULLET_DAMAGE, false, MAGENTA);
                }
                else {
                    SpawnBullet(bullets, origin, dir, 190.0f, 7.0f, 18.0f,
                        BOSS_BULLET_DAMAGE, false, Color{ 255, 75, 130, 255 });
                }
            }
            patternAngle_ += step * 0.5f;
            shootTimer_ = phase2 ? 1.15f : 1.35f;
        }
        else {
            int arms = phase2 ? 5 : 3;
            float armStep = (2.0f * PI) / static_cast<float>(arms);
            float bSpeed = phase2 ? 220.0f : 200.0f;
            Color bColor = phase2 ? Color{ 255, 60, 210, 255 } : VIOLET;

            for (int i = 0; i < arms; ++i) {
                float a = patternAngle_ + i * armStep;
                Vector2 dir = { std::cos(a), std::sin(a) };
                Vector2 origin = { pos_.x + dir.x * spawnDist, pos_.y + dir.y * spawnDist };
                SpawnBullet(bullets, origin, dir, bSpeed, 4.0f, 17.0f,
                    BOSS_BULLET_DAMAGE, false, bColor);
            }
            patternAngle_ += phase2 ? 0.22f : 0.19f;
            shootTimer_ = phase2 ? 0.16f : 0.20f;
        }
    }

    void Enemy::Update(const Vector2& playerPos, std::vector<Bullet>& bullets,
        float dt, float guardTargetAngle) {
        if (!active_ || dt <= 0.0f) return;

        animTime_ += dt;
        if (hitFlashTimer_ > 0.0f) hitFlashTimer_ -= dt;
        if (shieldFlashTimer_ > 0.0f) shieldFlashTimer_ -= dt;

        if (type_ == EnemyType::CHASER) {
            if (knockbackTimer_ > 0.0f) {
                StepKnockback(dt);
            }
            else {
                Vector2 dir = NormalizeVec({ playerPos.x - pos_.x, playerPos.y - pos_.y });
                facingDir_ = dir;
                pos_.x += dir.x * speed_ * dt;
                pos_.y += dir.y * speed_ * dt;
            }
        }
        else if (type_ == EnemyType::SNIPER) {
            UpdateSniper(playerPos, bullets, dt);
        }
        else if (type_ == EnemyType::SHIELDED_GUARD) {
            UpdateGuard(playerPos, guardTargetAngle, dt);
        }
        else if (type_ == EnemyType::BOSS) {
            UpdateBoss(playerPos, bullets, dt);
        }
    }

    void Enemy::DrawShieldArc() const {
        float centerAngle = std::atan2(facingDir_.y, facingDir_.x);
        float halfRad = GUARD_SHIELD_HALF_ANGLE_DEG * DEG2RAD;
        Vector2 arcCenter = {
            pos_.x - facingDir_.x * 10.0f,
            pos_.y - facingDir_.y * 10.0f
        };
        float shieldRadius = radius_ + 22.0f;
        const int segments = 18;

        if (shieldHp_ > 0) {
            float ratio = static_cast<float>(shieldHp_) / static_cast<float>(maxShieldHp_);
            Color glowColor = SKYBLUE;
            Color coreColor = Color{ 195, 245, 255, 255 };
            if (shieldFlashTimer_ > 0.0f) {
                glowColor = WHITE;
                coreColor = WHITE;
            }
            else if (ratio <= 0.4f) {
                glowColor = ORANGE;
                coreColor = YELLOW;
            }
            float glowThick = (shieldFlashTimer_ > 0.0f) ? 11.0f : 9.0f;
            float coreThick = (shieldFlashTimer_ > 0.0f) ? 4.5f : 3.2f;

            Vector2 prev{};
            Vector2 startPt{};
            Vector2 endPt{};
            for (int i = 0; i <= segments; ++i) {
                float t = static_cast<float>(i) / static_cast<float>(segments);
                float a = (centerAngle - halfRad) + t * (2.0f * halfRad);
                Vector2 pt = { arcCenter.x + std::cos(a) * shieldRadius, arcCenter.y + std::sin(a) * shieldRadius };
                if (i == 0) startPt = pt;
                if (i == segments) endPt = pt;
                if (i > 0) {
                    DrawLineEx(prev, pt, glowThick, Fade(glowColor, 0.35f));
                    DrawLineEx(prev, pt, coreThick, coreColor);
                }
                prev = pt;
            }
            DrawCircleV(startPt, 3.5f, coreColor);
            DrawCircleV(endPt, 3.5f, coreColor);
        }
        else {
            float regenProgress = 1.0f - (shieldRegenTimer_ / GUARD_SHIELD_REGEN_TIME);
            if (regenProgress < 0.0f) regenProgress = 0.0f;
            if (regenProgress > 1.0f) regenProgress = 1.0f;

            Vector2 prev{};
            for (int i = 0; i <= segments; ++i) {
                float t = static_cast<float>(i) / static_cast<float>(segments);
                float a = (centerAngle - halfRad) + t * (2.0f * halfRad);
                Vector2 pt = { arcCenter.x + std::cos(a) * shieldRadius, arcCenter.y + std::sin(a) * shieldRadius };
                if (i > 0) {
                    DrawLineEx(prev, pt, 2.0f, Fade(GRAY, 0.35f));
                    if (t <= regenProgress) {
                        DrawLineEx(prev, pt, 3.5f, Fade(SKYBLUE, 0.7f));
                    }
                }
                prev = pt;
            }
        }
    }

    void Enemy::DrawChaserModel() const {
        Vector2 dir = facingDir_;

        bool hit = (hitFlashTimer_ > 0.0f);
        Color wingCol = hit ? WHITE : Color{ 155, 22, 42, 255 };
        Color bodyCol = hit ? WHITE : Color{ 235, 50, 65, 255 };
        Color edgeCol = hit ? SKYBLUE : Color{ 255, 130, 110, 255 };

        float flame = 12.0f + 3.5f * std::sin(animTime_ * 36.0f + pos_.x * 0.1f);
        Vector2 fL = LocalToWorld(pos_, dir, -7.0f, -4.5f);
        Vector2 fR = LocalToWorld(pos_, dir, -7.0f, 4.5f);
        Vector2 fTip = LocalToWorld(pos_, dir, -7.0f - flame, 0.0f);
        DrawTriSafe(fL, fR, fTip, Fade(ORANGE, 0.85f));

        Vector2 nose = LocalToWorld(pos_, dir, 21.0f, 0.0f);
        Vector2 wingL = LocalToWorld(pos_, dir, -14.0f, -18.0f);
        Vector2 wingR = LocalToWorld(pos_, dir, -14.0f, 18.0f);
        Vector2 midL = LocalToWorld(pos_, dir, -5.0f, -6.5f);
        Vector2 midR = LocalToWorld(pos_, dir, -5.0f, 6.5f);
        Vector2 notch = LocalToWorld(pos_, dir, -9.0f, 0.0f);

        DrawTriSafe(nose, wingL, midL, wingCol);
        DrawTriSafe(nose, wingR, midR, wingCol);
        DrawTriSafe(nose, midL, notch, bodyCol);
        DrawTriSafe(nose, midR, notch, bodyCol);

        DrawLineEx(nose, wingL, 1.8f, edgeCol);
        DrawLineEx(nose, wingR, 1.8f, edgeCol);
        DrawLineEx(wingL, midL, 1.5f, edgeCol);
        DrawLineEx(wingR, midR, 1.5f, edgeCol);
        DrawLineEx(midL, notch, 1.5f, edgeCol);
        DrawLineEx(midR, notch, 1.5f, edgeCol);

        Vector2 eye = LocalToWorld(pos_, dir, 4.0f, 0.0f);
        DrawCircleV(eye, 3.5f, hit ? RED : YELLOW);
    }

    void Enemy::DrawSniperModel() const {
        Vector2 dir = facingDir_;
        Vector2 muzzle = LocalToWorld(pos_, dir, 25.0f, 0.0f);

        if (isCharging_) {
            Vector2 laserEnd = {
                muzzle.x + dir.x * 1400.0f,
                muzzle.y + dir.y * 1400.0f
            };
            float chargeRatio = 1.0f - (shootTimer_ / SNIPER_CHARGE_TIME);
            if (chargeRatio < 0.0f) chargeRatio = 0.0f;
            if (chargeRatio > 1.0f) chargeRatio = 1.0f;

            if (aimLocked_) {
                float pulse = (static_cast<int>(animTime_ * 30.0f) % 2 == 0) ? 1.0f : 0.65f;
                DrawLineEx(muzzle, laserEnd, 6.5f, Fade(RED, 0.28f * pulse));
                DrawLineEx(muzzle, laserEnd, 2.6f, Fade(Color{ 255, 90, 120, 255 }, 0.95f * pulse));
            }
            else {
                DrawLineEx(muzzle, laserEnd, 4.0f, Fade(YELLOW, 0.16f));
                DrawLineEx(muzzle, laserEnd, 1.6f, Fade(YELLOW, 0.55f));
            }

            float ringR = 17.0f * (1.0f - chargeRatio * 0.72f);
            DrawCircleLines(static_cast<int>(muzzle.x), static_cast<int>(muzzle.y),
                ringR, aimLocked_ ? RED : MAGENTA);
            DrawCircleV(muzzle, 3.0f + chargeRatio * 3.0f, aimLocked_ ? WHITE : MAGENTA);
        }

        bool hit = (hitFlashTimer_ > 0.0f);
        Color wingCol = hit ? WHITE : Color{ 85, 28, 130, 255 };
        Color bodyCol = hit ? WHITE : Color{ 150, 50, 215, 255 };
        Color edgeCol = hit ? SKYBLUE : Color{ 235, 135, 255, 255 };

        Vector2 railL0 = LocalToWorld(pos_, dir, 4.0f, -3.5f);
        Vector2 railL1 = LocalToWorld(pos_, dir, 25.0f, -2.5f);
        Vector2 railR0 = LocalToWorld(pos_, dir, 4.0f, 3.5f);
        Vector2 railR1 = LocalToWorld(pos_, dir, 25.0f, 2.5f);
        DrawLineEx(railL0, railL1, 2.8f, hit ? WHITE : LIGHTGRAY);
        DrawLineEx(railR0, railR1, 2.8f, hit ? WHITE : LIGHTGRAY);

        Vector2 wRootL = LocalToWorld(pos_, dir, 2.0f, -7.0f);
        Vector2 wTipL = LocalToWorld(pos_, dir, -11.0f, -22.0f);
        Vector2 wBackL = LocalToWorld(pos_, dir, -15.0f, -8.0f);
        Vector2 wRootR = LocalToWorld(pos_, dir, 2.0f, 7.0f);
        Vector2 wTipR = LocalToWorld(pos_, dir, -11.0f, 22.0f);
        Vector2 wBackR = LocalToWorld(pos_, dir, -15.0f, 8.0f);
        DrawTriSafe(wRootL, wTipL, wBackL, wingCol);
        DrawTriSafe(wRootR, wTipR, wBackR, wingCol);
        DrawLineEx(wRootL, wTipL, 1.8f, edgeCol);
        DrawLineEx(wTipL, wBackL, 1.5f, edgeCol);
        DrawLineEx(wRootR, wTipR, 1.8f, edgeCol);
        DrawLineEx(wTipR, wBackR, 1.5f, edgeCol);

        Vector2 front = LocalToWorld(pos_, dir, 15.0f, 0.0f);
        Vector2 left = LocalToWorld(pos_, dir, -1.0f, -9.5f);
        Vector2 right = LocalToWorld(pos_, dir, -1.0f, 9.5f);
        Vector2 back = LocalToWorld(pos_, dir, -17.0f, 0.0f);
        DrawTriSafe(front, left, back, bodyCol);
        DrawTriSafe(front, right, back, bodyCol);
        DrawLineEx(front, left, 2.0f, edgeCol);
        DrawLineEx(left, back, 2.0f, edgeCol);
        DrawLineEx(back, right, 2.0f, edgeCol);
        DrawLineEx(right, front, 2.0f, edgeCol);

        DrawCircleV(pos_, 4.5f, isCharging_ ? WHITE : MAGENTA);
        DrawCircleLines(static_cast<int>(pos_.x), static_cast<int>(pos_.y), 6.5f, edgeCol);
    }

    void Enemy::DrawGuardModel(bool bossAlive, bool mergedShield) const {
        if (bossAlive) {
            Vector2 bossPos = { BOSS_POS_X, BOSS_POS_Y };
            DrawLineEx(bossPos, pos_, 4.5f, Fade(SKYBLUE, 0.12f));
            DrawLineEx(bossPos, pos_, 1.6f, Fade(SKYBLUE, 0.35f));

            for (int i = 0; i < 3; ++i) {
                float u = std::fmod(animTime_ * 0.75f + i / 3.0f, 1.0f);
                Vector2 dot = {
                    bossPos.x + (pos_.x - bossPos.x) * u,
                    bossPos.y + (pos_.y - bossPos.y) * u
                };
                DrawCircleV(dot, 2.8f, Fade(Color{ 140, 235, 255, 255 }, 0.85f));
            }
        }

        bool hit = (hitFlashTimer_ > 0.0f);
        Vector2 dir = facingDir_;
        float rotDeg = std::atan2(dir.y, dir.x) * RAD2DEG;

        Color podCol = hit ? WHITE : Color{ 85, 65, 50, 255 };
        Color bodyCol = hit ? WHITE : Color{ 225, 125, 35, 255 };
        Color rimCol = hit ? SKYBLUE : GOLD;

        Vector2 lF = LocalToWorld(pos_, dir, 10.0f, -18.0f);
        Vector2 lB = LocalToWorld(pos_, dir, -12.0f, -21.0f);
        Vector2 lI = LocalToWorld(pos_, dir, -4.0f, -10.0f);
        Vector2 rF = LocalToWorld(pos_, dir, 10.0f, 18.0f);
        Vector2 rB = LocalToWorld(pos_, dir, -12.0f, 21.0f);
        Vector2 rI = LocalToWorld(pos_, dir, -4.0f, 10.0f);
        DrawTriSafe(lF, lB, lI, podCol);
        DrawTriSafe(rF, rB, rI, podCol);
        DrawLineEx(lF, lB, 2.0f, rimCol);
        DrawLineEx(rF, rB, 2.0f, rimCol);

        DrawPoly(pos_, 6, radius_, rotDeg, bodyCol);
        DrawPolyLinesEx(pos_, 6, radius_, rotDeg, 2.4f, rimCol);
        DrawPoly(pos_, 6, radius_ * 0.52f, rotDeg + 30.0f, hit ? WHITE : Color{ 45, 52, 70, 255 });
        DrawCircleV(pos_, 6.0f, (shieldHp_ > 0) ? (mergedShield ? GOLD : SKYBLUE) : ORANGE);

        if (!mergedShield) {
            DrawShieldArc();
        }

        float barW = radius_ * 2.2f;
        int bx = static_cast<int>(pos_.x - barW * 0.5f);
        int by = static_cast<int>(pos_.y - radius_ - 20.0f);
        DrawRectangle(bx, by, static_cast<int>(barW), 4, DARKGRAY);
        if (shieldHp_ > 0) {
            float sRatio = static_cast<float>(shieldHp_) / static_cast<float>(maxShieldHp_);
            DrawRectangle(bx, by, static_cast<int>(barW * sRatio), 4, mergedShield ? GOLD : SKYBLUE);
        }
        else {
            float rRatio = 1.0f - (shieldRegenTimer_ / GUARD_SHIELD_REGEN_TIME);
            DrawRectangle(bx, by, static_cast<int>(barW * rRatio), 4, Fade(SKYBLUE, 0.45f));
        }
    }

    void Enemy::DrawBossModel() const {
        bool phase2 = (bossPhase_ == 2);
        bool transitioning = (phase2TransitionTimer_ > 0.0f);
        bool dying = (hp_ <= 0);
        bool hit = (hitFlashTimer_ > 0.0f) || (dying && static_cast<int>(animTime_ * 22.0f) % 2 == 0);
        float t = animTime_;
        float scale = radius_ / 74.0f;

        Color auraCol = phase2 ? Color{ 255, 45, 70, 255 } : Color{ 165, 55, 225, 255 };
        Color rimCol = phase2 ? GOLD : MAGENTA;
        Color accent = phase2 ? RED : SKYBLUE;

        // 1. 軌道要塞外圍能量光暈
        float pulse = 5.5f * std::sin(t * (phase2 ? 7.0f : 3.2f));
        DrawCircleGradient(pos_, radius_ + 54.0f + pulse,
            Fade(auraCol, phase2 ? 0.34f : 0.24f),
            Fade(auraCol, 0.0f));

        // 2. 左右兩側非受擊背景機翼
        Color wingDark = phase2 ? Color{ 28, 13, 22, 225 } : Color{ 18, 17, 34, 225 };
        Color wingMid = phase2 ? Color{ 44, 18, 30, 230 } : Color{ 28, 25, 48, 230 };
        Color wingRim = Fade(rimCol, 0.28f);

        for (int side = -1; side <= 1; side += 2) {
            float sx = static_cast<float>(side) * scale;
            Vector2 w1 = { pos_.x + sx * 58.0f,  pos_.y - 38.0f * scale };
            Vector2 w2 = { pos_.x + sx * 162.0f, pos_.y - 26.0f * scale };
            Vector2 w3 = { pos_.x + sx * 182.0f, pos_.y + 8.0f * scale };
            Vector2 w4 = { pos_.x + sx * 126.0f, pos_.y + 26.0f * scale };
            Vector2 w5 = { pos_.x + sx * 64.0f,  pos_.y + 34.0f * scale };

            DrawTriSafe(w1, w2, w5, wingDark);
            DrawTriSafe(w2, w3, w4, wingDark);
            DrawTriSafe(w2, w4, w5, wingMid);

            DrawLineEx(w1, w2, 2.0f, wingRim);
            DrawLineEx(w2, w3, 2.0f, wingRim);
            DrawLineEx(w3, w4, 1.8f, Fade(wingRim, 0.75f));
            DrawLineEx(w4, w5, 1.8f, Fade(wingRim, 0.75f));

            Vector2 stripA = { pos_.x + sx * 88.0f,  pos_.y - 10.0f * scale };
            Vector2 stripB = { pos_.x + sx * 146.0f, pos_.y - 4.0f * scale };
            DrawLineEx(stripA, stripB, 3.0f, Fade(accent, 0.26f));

            float blink = 0.55f + 0.45f * std::sin(t * 6.0f + side);
            DrawCircleV({ pos_.x + sx * 166.0f, pos_.y + 4.0f * scale }, 4.2f, Fade(accent, 0.35f * blink));
        }

        // 3. 中央八角要塞主體
        Color outerColor = hit ? WHITE : (phase2 ? Color{ 175, 24, 56, 255 } : Color{ 96, 32, 130, 255 });
        Color midColor = hit ? WHITE : (phase2 ? Color{ 105, 16, 36, 255 } : Color{ 54, 22, 86, 255 });

        DrawPoly(pos_, 8, radius_, visualAngle_, outerColor);
        DrawPolyLinesEx(pos_, 8, radius_, visualAngle_, 4.2f, rimCol);

        for (int i = 0; i < 8; ++i) {
            float a = (visualAngle_ + i * 45.0f) * DEG2RAD;
            Vector2 pIn = { pos_.x + std::cos(a) * (radius_ * 0.52f), pos_.y + std::sin(a) * (radius_ * 0.52f) };
            Vector2 pOut = { pos_.x + std::cos(a) * (radius_ * 0.92f), pos_.y + std::sin(a) * (radius_ * 0.92f) };
            DrawLineEx(pIn, pOut, 2.8f, Fade(rimCol, 0.72f));
            DrawCircleV(pOut, 4.0f, phase2 ? YELLOW : WHITE);
        }

        // 4. 中層反向旋轉六角裝甲環
        DrawPoly(pos_, 6, radius_ * 0.66f, -visualAngle_ * 1.45f, midColor);
        DrawPolyLinesEx(pos_, 6, radius_ * 0.66f, -visualAngle_ * 1.45f, 2.8f, Fade(WHITE, 0.85f));

        // 5. 內層脈動反應爐核心
        float coreR = radius_ * 0.34f + 3.0f * std::sin(t * (phase2 ? 12.0f : 5.0f));
        DrawCircleV(pos_, coreR * 1.25f, Fade(phase2 ? RED : MAGENTA, 0.38f));
        DrawCircleV(pos_, coreR, phase2 ? Color{ 255, 55, 70, 255 } : Color{ 195, 80, 255, 255 });
        DrawCircleV(pos_, coreR * 0.52f, phase2 ? YELLOW : WHITE);
        DrawCircleLines(static_cast<int>(pos_.x), static_cast<int>(pos_.y), coreR, WHITE);

        // 6. 第二階段高壓電弧
        if (phase2 && !transitioning && !dying) {
            for (int i = 0; i < 4; ++i) {
                float baseA = t * 3.8f + i * (PI * 0.5f);
                float jitter = 0.25f * std::sin(t * 27.0f + i * 2.1f);
                Vector2 p0 = { pos_.x + std::cos(baseA) * (coreR + 2.0f),
                               pos_.y + std::sin(baseA) * (coreR + 2.0f) };
                Vector2 p1 = { pos_.x + std::cos(baseA + jitter) * (radius_ * 0.62f),
                               pos_.y + std::sin(baseA + jitter) * (radius_ * 0.62f) };
                Vector2 p2 = { pos_.x + std::cos(baseA - jitter * 0.6f) * (radius_ * 0.96f),
                               pos_.y + std::sin(baseA - jitter * 0.6f) * (radius_ * 0.96f) };
                DrawLineEx(p0, p1, 2.6f, GOLD);
                DrawLineEx(p1, p2, 2.2f, WHITE);
            }
        }

        // 7. 二階無敵蓄能動畫
        if (transitioning) {
            float progress = 1.0f - (phase2TransitionTimer_ / BOSS_PHASE2_TRANSITION_DURATION);
            float shieldPulse = 4.0f * std::sin(t * 24.0f);

            DrawCircleV(pos_, radius_ + 18.0f + shieldPulse, Fade(GOLD, 0.16f));
            DrawCircleLines(static_cast<int>(pos_.x), static_cast<int>(pos_.y),
                radius_ + 18.0f + shieldPulse, GOLD);
            DrawCircleLines(static_cast<int>(pos_.x), static_cast<int>(pos_.y),
                radius_ + 14.0f + shieldPulse * 0.5f, WHITE);

            for (int i = 0; i < 3; ++i) {
                float p = std::fmod(progress * 2.5f + i / 3.0f, 1.0f);
                float ringR = (radius_ + 95.0f) * (1.0f - p) + radius_ * 0.35f * p;
                DrawCircleLines(static_cast<int>(pos_.x), static_cast<int>(pos_.y),
                    ringR, Fade((i % 2 == 0) ? GOLD : RED, (1.0f - p) * 0.9f));
            }

            const char* invLabel = "OVERDRIVE CHARGING [INVULNERABLE]";
            int tw = MeasureGameText(invLabel, 15);
            DrawGameText(invLabel, static_cast<int>(pos_.x) - tw / 2,
                static_cast<int>(pos_.y + radius_ + 26.0f), 15, GOLD);
        }
    }

    void Enemy::Draw(bool bossAlive, bool mergedShield) const {
        if (!active_) return;

        if (type_ == EnemyType::CHASER) {
            DrawChaserModel();
        }
        else if (type_ == EnemyType::SNIPER) {
            DrawSniperModel();
        }
        else if (type_ == EnemyType::SHIELDED_GUARD) {
            DrawGuardModel(bossAlive, mergedShield);
        }
        else if (type_ == EnemyType::BOSS) {
            DrawBossModel();
        }

        if (type_ != EnemyType::BOSS && hp_ < maxHp_) {
            float barW = radius_ * 2.2f;
            float barH = 5.0f;
            float ratio = static_cast<float>(hp_) / static_cast<float>(maxHp_);
            int bx = static_cast<int>(pos_.x - barW * 0.5f);
            int by = static_cast<int>(pos_.y - radius_ - 12.0f);
            DrawRectangle(bx, by, static_cast<int>(barW), static_cast<int>(barH), DARKGRAY);
            DrawRectangle(bx, by, static_cast<int>(barW * ratio), static_cast<int>(barH), RED);
        }
    }

    // ============================================================
    // Enemy Spawning, Merged Shield & Batch Update/Render Functions
    // ============================================================

    void SpawnChaser(std::vector<Enemy>& enemies, Vector2 pos) {
        enemies.emplace_back(EnemyType::CHASER, pos);
    }

    void SpawnSniper(std::vector<Enemy>& enemies, Vector2 pos) {
        enemies.emplace_back(EnemyType::SNIPER, pos);
    }

    void SpawnBossGuard(std::vector<Enemy>& enemies) {
        int existingGuards = 0;
        for (const auto& existing : enemies) {
            if (existing.IsActive() && existing.GetType() == EnemyType::SHIELDED_GUARD) {
                ++existingGuards;
            }
        }
        enemies.emplace_back(EnemyType::SHIELDED_GUARD, Vector2{ BOSS_POS_X, BOSS_POS_Y }, existingGuards);
    }

    void SpawnBoss(std::vector<Enemy>& enemies) {
        enemies.emplace_back(EnemyType::BOSS, Vector2{ BOSS_POS_X, BOSS_POS_Y });
    }

    void SpawnEnemyAtEdge(std::vector<Enemy>& enemies, EnemyType type) {
        if (type == EnemyType::BOSS) {
            SpawnBoss(enemies);
            return;
        }
        if (type == EnemyType::SHIELDED_GUARD) {
            SpawnBossGuard(enemies);
            return;
        }

        int side = GetRandomValue(0, 2);
        Vector2 pos = { 0.0f, 0.0f };
        const float offset = 28.0f;

        if (side == 0) {
            pos = { -offset, static_cast<float>(GetRandomValue(260, SCREEN_HEIGHT - 80)) };
        }
        else if (side == 1) {
            pos = { SCREEN_WIDTH + offset, static_cast<float>(GetRandomValue(260, SCREEN_HEIGHT - 80)) };
        }
        else {
            pos = { static_cast<float>(GetRandomValue(80, SCREEN_WIDTH - 80)), SCREEN_HEIGHT + offset };
        }

        if (type == EnemyType::CHASER) {
            SpawnChaser(enemies, pos);
        }
        else if (type == EnemyType::SNIPER) {
            SpawnSniper(enemies, pos);
        }
    }

    bool HasMergedGuardShield(const std::vector<Enemy>& enemies) {
        int count = 0;
        for (const auto& e : enemies) {
            if (e.IsActive() && e.GetType() == EnemyType::SHIELDED_GUARD && e.GetShieldHp() > 0) {
                ++count;
            }
        }
        return count >= 2;
    }

    void DamageMergedGuardShield(std::vector<Enemy>& enemies, int damage) {
        Enemy* g[2] = { nullptr, nullptr };
        int count = 0;
        for (auto& e : enemies) {
            if (e.IsActive() && e.GetType() == EnemyType::SHIELDED_GUARD && e.GetShieldHp() > 0) {
                if (count < 2) g[count] = &e;
                ++count;
            }
        }
        if (count < 2) return;

        int total = g[0]->GetShieldHp() + g[1]->GetShieldHp() - damage;
        if (total <= 0) {
            g[0]->SetMergedShieldHp(0, true);
            g[1]->SetMergedShieldHp(0, true);
        }
        else {
            int hp0 = (total + 1) / 2;
            int hp1 = std::max(1, total / 2);
            g[0]->SetMergedShieldHp(hp0, true);
            g[1]->SetMergedShieldHp(hp1, true);
        }
    }

    void BreakMergedGuardShield(std::vector<Enemy>& enemies) {
        for (auto& e : enemies) {
            if (e.IsActive() && e.GetType() == EnemyType::SHIELDED_GUARD && e.GetShieldHp() > 0) {
                e.BreakShield();
            }
        }
    }

    bool TryBlockWithMergedShield(std::vector<Enemy>& enemies, Vector2 bulletPos, int damage) {
        Enemy* g[2] = { nullptr, nullptr };
        int count = 0;
        for (auto& e : enemies) {
            if (e.IsActive() && e.GetType() == EnemyType::SHIELDED_GUARD && e.GetShieldHp() > 0) {
                if (count < 2) g[count] = &e;
                ++count;
            }
        }
        if (count < 2) return false;

        float dx = bulletPos.x - BOSS_POS_X;
        float dy = bulletPos.y - BOSS_POS_Y;
        float dist = std::sqrt(dx * dx + dy * dy);
        float megaRadius = GUARD_ORBIT_RADIUS + GUARD_RADIUS + 14.0f;
        if (dist > megaRadius + 14.0f || dist < megaRadius - 22.0f) return false;

        float angle = std::atan2(dy, dx);
        float minA = std::min(g[0]->GetGuardOrbitAngle(), g[1]->GetGuardOrbitAngle()) - 0.24f;
        float maxA = std::max(g[0]->GetGuardOrbitAngle(), g[1]->GetGuardOrbitAngle()) + 0.24f;
        if (angle < minA || angle > maxA) return false;

        DamageMergedGuardShield(enemies, damage);
        return true;
    }

    Enemy* FindActiveBoss(std::vector<Enemy>& enemies) {
        for (auto& e : enemies) {
            if (e.IsActive() && e.GetType() == EnemyType::BOSS) return &e;
        }
        return nullptr;
    }

    const Enemy* FindActiveBoss(const std::vector<Enemy>& enemies) {
        for (const auto& e : enemies) {
            if (e.IsActive() && e.GetType() == EnemyType::BOSS) return &e;
        }
        return nullptr;
    }

    void UpdateEnemies(std::vector<Enemy>& enemies, const Vector2& playerPos,
        std::vector<Bullet>& bullets, float dt) {
        if (dt <= 0.0f) return;

        int totalGuards = 0;
        for (const auto& e : enemies) {
            if (e.IsActive() && e.GetType() == EnemyType::SHIELDED_GUARD) ++totalGuards;
        }
        int guardIndex = 0;
        float bossToPlayerAngle = std::atan2(playerPos.y - BOSS_POS_Y, playerPos.x - BOSS_POS_X);
        if (bossToPlayerAngle < 0.2f) bossToPlayerAngle = 0.2f;
        if (bossToPlayerAngle > PI - 0.2f) bossToPlayerAngle = PI - 0.2f;

        for (auto& e : enemies) {
            if (!e.IsActive()) continue;

            float targetAngle = 0.0f;
            if (e.GetType() == EnemyType::SHIELDED_GUARD) {
                float slotOffset = 0.0f;
                if (totalGuards == 2) {
                    slotOffset = (guardIndex == 0) ? -0.21f : 0.21f;
                }
                else if (totalGuards >= 3) {
                    float step = 0.36f;
                    slotOffset = (guardIndex - (totalGuards - 1) * 0.5f) * step;
                }
                ++guardIndex;

                targetAngle = bossToPlayerAngle + slotOffset;
                if (targetAngle < 0.18f) targetAngle = 0.18f;
                if (targetAngle > PI - 0.18f) targetAngle = PI - 0.18f;
            }

            e.Update(playerPos, bullets, dt, targetAngle);
        }

        // 若場上 2 隻護衛皆持有護盾（合體狀態），自動平衡成共享血池
        Enemy* sg[2] = { nullptr, nullptr };
        int shieldedCount = 0;
        for (auto& e : enemies) {
            if (e.IsActive() && e.GetType() == EnemyType::SHIELDED_GUARD && e.GetShieldHp() > 0) {
                if (shieldedCount < 2) sg[shieldedCount] = &e;
                ++shieldedCount;
            }
        }
        if (shieldedCount >= 2 && std::abs(sg[0]->GetShieldHp() - sg[1]->GetShieldHp()) > 1) {
            int total = sg[0]->GetShieldHp() + sg[1]->GetShieldHp();
            sg[0]->SetMergedShieldHp((total + 1) / 2, false);
            sg[1]->SetMergedShieldHp(std::max(1, total / 2), false);
        }

        enemies.erase(
            std::remove_if(enemies.begin(), enemies.end(),
                [](const Enemy& e) { return !e.IsActive(); }),
            enemies.end()
        );
    }

    void DrawEnemies(const std::vector<Enemy>& enemies) {
        bool bossAlive = (FindActiveBoss(enemies) != nullptr);

        const Enemy* sg[2] = { nullptr, nullptr };
        int shieldedGuards = 0;
        for (const auto& e : enemies) {
            if (e.IsActive() && e.GetType() == EnemyType::SHIELDED_GUARD && e.GetShieldHp() > 0) {
                if (shieldedGuards < 2) sg[shieldedGuards] = &e;
                ++shieldedGuards;
            }
        }
        bool hasMergedShield = (shieldedGuards >= 2);

        for (const auto& e : enemies) {
            e.Draw(bossAlive, hasMergedShield);
        }

        // 雙護衛合體連攜巨盾
        if (hasMergedShield) {
            float sharedRatio = static_cast<float>(sg[0]->GetShieldHp() + sg[1]->GetShieldHp()) /
                static_cast<float>(sg[0]->GetMaxShieldHp() + sg[1]->GetMaxShieldHp());
            bool flashed = (sg[0]->GetShieldFlashTimer() > 0.0f || sg[1]->GetShieldFlashTimer() > 0.0f);
            Color glowCol = flashed ? WHITE : (sharedRatio <= 0.4f ? ORANGE : Color{ 80, 220, 255, 255 });
            Color coreCol = flashed ? WHITE : (sharedRatio <= 0.4f ? YELLOW : GOLD);

            DrawLineEx(sg[0]->GetPos(), sg[1]->GetPos(), 3.0f, Fade(coreCol, 0.55f));

            float minA = std::min(sg[0]->GetGuardOrbitAngle(), sg[1]->GetGuardOrbitAngle()) - 0.24f;
            float maxA = std::max(sg[0]->GetGuardOrbitAngle(), sg[1]->GetGuardOrbitAngle()) + 0.24f;
            float megaR = GUARD_ORBIT_RADIUS + GUARD_RADIUS + 14.0f;

            const int segs = 26;
            Vector2 prev{};
            Vector2 startPt{};
            Vector2 endPt{};
            for (int i = 0; i <= segs; ++i) {
                float t = static_cast<float>(i) / static_cast<float>(segs);
                float a = minA + t * (maxA - minA);
                Vector2 pt = { BOSS_POS_X + std::cos(a) * megaR, BOSS_POS_Y + std::sin(a) * megaR };
                if (i == 0) startPt = pt;
                if (i == segs) endPt = pt;
                if (i > 0) {
                    DrawLineEx(prev, pt, flashed ? 14.0f : 11.0f, Fade(glowCol, 0.42f));
                    DrawLineEx(prev, pt, flashed ? 5.5f : 4.0f, coreCol);
                }
                prev = pt;
            }
            DrawCircleV(startPt, 4.5f, coreCol);
            DrawCircleV(endPt, 4.5f, coreCol);
        }
    }

} // namespace PhantomDash