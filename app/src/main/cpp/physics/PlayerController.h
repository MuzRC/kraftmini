#pragma once

#include "world/World.h"

namespace km {

struct PlayerMotionEvents {
    bool jumped = false;
    bool stepped = false;
    float landedFallDistance = 0.0f;
    float movedHorizontalDist = 0.0f;
};

class PlayerController {
public:
    static constexpr float kHalfWidth = 0.30f;
    static constexpr float kHeight = 1.80f;
    static constexpr float kEyeHeight = 1.62f;

    PlayerController() = default;

    void resetToSpawn(const World& world);
    void setSpawnPoint(float x, float y, float z);
    void clearSpawnPoint();
    void setPosition(float x, float y, float z);
    bool ensureNotStuck(const World& world);
    void setFlying(bool flying);
    bool isFlying() const { return flying_; }
    bool isOnGround() const { return onGround_; }
    bool isInWater() const { return inWater_; }

    PlayerMotionEvents update(
        const World& world,
        float yawRad,
        float forward,
        float strafe,
        float vertical,
        float dt
    );

    bool intersectsBlock(int bx, int by, int bz) const;

    float x() const { return posX_; }
    float y() const { return posY_; }
    float z() const { return posZ_; }
    float eyeX() const { return posX_; }
    float eyeY() const { return posY_ + kEyeHeight; }
    float eyeZ() const { return posZ_; }

private:
    bool resolveAxisX(const World& world, float dx);
    bool resolveAxisZ(const World& world, float dz);
    bool resolveAxisY(const World& world, float dy, bool& hitFloor);
    bool isChunkReadyAt(const World& world, float x, float z) const;
    bool isAabbSolidOverlap(const World& world, float x, float y, float z) const;

    float posX_ = 2.5f;
    float posY_ = 33.0f;
    float posZ_ = 9.5f;

    float velX_ = 0.0f;
    float velY_ = 0.0f;
    float velZ_ = 0.0f;

    bool flying_ = false;
    bool onGround_ = false;
    bool inWater_ = false;
    float fallPeakY_ = 33.0f;
    float stepAccum_ = 0.0f;
    bool hasCustomSpawn_ = false;
    float customSpawnX_ = 2.5f;
    float customSpawnY_ = 33.0f;
    float customSpawnZ_ = 9.5f;
};

} // namespace km
