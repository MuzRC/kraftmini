#include "physics/PlayerController.h"
#include "world/BlockRegistry.h"

#include <algorithm>
#include <cmath>

namespace km {

namespace {
constexpr float kEps = 0.001f;
constexpr float kWalkSpeed = 4.8f;
constexpr float kSwimSpeed = 3.1f;
constexpr float kFlySpeed = 10.5f;
constexpr float kFlyVertSpeed = 7.5f;
constexpr float kGravity = 26.0f;
constexpr float kJumpVel = 8.4f;
constexpr float kWaterGravity = 6.5f;
constexpr float kSwimUpVel = 4.4f;
constexpr float kMaxFallSpeed = 32.0f;

inline int fastFloor(float v) {
    const int i = static_cast<int>(v);
    return (v < static_cast<float>(i)) ? (i - 1) : i;
}

inline int chunkCoord(int w) {
    return (w >= 0) ? (w >> 4) : ((w - 15) >> 4);
}
} // namespace

void PlayerController::resetToSpawn(const World& world) {
    const int spawnWx = 2;
    const int spawnWz = 9;
    int groundY = world.surfaceHeightAt(spawnWx, spawnWz);

    // Cari blok pepejal tertinggi sebenar pada kolum spawn supaya tidak tersekat
    for (int y = std::min(groundY + 10, kChunkSizeY - 3); y >= 1; --y) {
        if (BlockRegistry::isSolid(world.getBlockWorld(spawnWx, y, spawnWz))) {
            groundY = y;
            break;
        }
    }

    posX_ = static_cast<float>(spawnWx) + 0.5f;
    posY_ = static_cast<float>(groundY + 1) + 0.05f;
    posZ_ = static_cast<float>(spawnWz) + 0.5f;
    velX_ = 0.0f;
    velY_ = 0.0f;
    velZ_ = 0.0f;
    onGround_ = false;
    inWater_ = false;
    fallPeakY_ = posY_;
    stepAccum_ = 0.0f;
}

void PlayerController::setPosition(float x, float y, float z) {
    posX_ = x;
    posY_ = std::clamp(y, 1.5f, static_cast<float>(kChunkSizeY - 3));
    posZ_ = z;
    velX_ = 0.0f;
    velY_ = 0.0f;
    velZ_ = 0.0f;
    onGround_ = false;
    inWater_ = false;
    fallPeakY_ = posY_;
    stepAccum_ = 0.0f;
}

void PlayerController::setFlying(bool flying) {
    flying_ = flying;
    if (flying_) {
        velY_ = 0.0f;
        onGround_ = false;
        fallPeakY_ = posY_;
    }
}

bool PlayerController::isChunkReadyAt(const World& world, float x, float z) const {
    const int cx = chunkCoord(fastFloor(x));
    const int cz = chunkCoord(fastFloor(z));
    return world.findChunk(cx, cz) != nullptr;
}

bool PlayerController::intersectsBlock(int bx, int by, int bz) const {
    const float minX = posX_ - kHalfWidth;
    const float maxX = posX_ + kHalfWidth;
    const float minY = posY_;
    const float maxY = posY_ + kHeight;
    const float minZ = posZ_ - kHalfWidth;
    const float maxZ = posZ_ + kHalfWidth;

    return (maxX > static_cast<float>(bx) + kEps) &&
           (minX < static_cast<float>(bx + 1) - kEps) &&
           (maxY > static_cast<float>(by) + kEps) &&
           (minY < static_cast<float>(by + 1) - kEps) &&
           (maxZ > static_cast<float>(bz) + kEps) &&
           (minZ < static_cast<float>(bz + 1) - kEps);
}

PlayerMotionEvents PlayerController::update(
    const World& world,
    float yawRad,
    float forward,
    float strafe,
    float vertical,
    float dt
) {
    PlayerMotionEvents ev{};
    if (dt <= 0.0f) return ev;

    const float startX = posX_;
    const float startZ = posZ_;
    const bool wasOnGround = onGround_;

    // Arah mendatar atas satah XZ
    const float fwdX = std::sin(yawRad);
    const float fwdZ = -std::cos(yawRad);
    const float rightX = std::cos(yawRad);
    const float rightZ = std::sin(yawRad);

    float moveX = fwdX * forward + rightX * strafe;
    float moveZ = fwdZ * forward + rightZ * strafe;
    const float horizLenSq = moveX * moveX + moveZ * moveZ;
    if (horizLenSq > 1.0f) {
        const float inv = 1.0f / std::sqrt(horizLenSq);
        moveX *= inv;
        moveZ *= inv;
    }

    // Semak sama ada pemain berada dalam air
    const int fx = fastFloor(posX_);
    const int fz = fastFloor(posZ_);
    const uint8_t feetBlk = world.getBlockWorld(fx, fastFloor(posY_ + 0.15f), fz);
    const uint8_t waistBlk = world.getBlockWorld(fx, fastFloor(posY_ + 0.95f), fz);
    inWater_ = (feetBlk == BLK_WATER || waistBlk == BLK_WATER);

    if (flying_) {
        velX_ = moveX * kFlySpeed;
        velZ_ = moveZ * kFlySpeed;
        velY_ = vertical * kFlyVertSpeed;

        // Kekalkan perlanggaran AABB lembut supaya tidak menembusi tanah/dinding bila terbang
        resolveAxisX(world, velX_ * dt);
        resolveAxisZ(world, velZ_ * dt);
        bool hitFloor = false;
        resolveAxisY(world, velY_ * dt, hitFloor);
        onGround_ = false;
        fallPeakY_ = posY_;
        posY_ = std::clamp(posY_, 1.5f, static_cast<float>(kChunkSizeY - 3));
        return ev;
    }

    // Elak jatuh ke ruang kosong jika chunk di bawah kaki belum selesai dijana oleh worker
    if (!isChunkReadyAt(world, posX_, posZ_)) {
        velY_ = 0.0f;
        return ev;
    }

    const float horizSpeed = inWater_ ? kSwimSpeed : kWalkSpeed;
    velX_ = moveX * horizSpeed;
    velZ_ = moveZ * horizSpeed;

    if (inWater_) {
        if (vertical > 0.1f) {
            velY_ = kSwimUpVel;
        } else if (vertical < -0.1f) {
            velY_ = -kSwimUpVel * 0.8f;
        } else {
            velY_ -= kWaterGravity * dt;
            velY_ = std::clamp(velY_, -3.2f, 4.5f);
        }
    } else {
        if (onGround_ && vertical > 0.1f) {
            velY_ = kJumpVel;
            onGround_ = false;
            ev.jumped = true;
        }
        velY_ -= kGravity * dt;
        if (velY_ < -kMaxFallSpeed) {
            velY_ = -kMaxFallSpeed;
        }
    }

    // Pecahkan langkah jika dt agak besar pada tablet lama supaya tidak melepasi dinding tipis
    const int subSteps = (dt > 0.035f) ? 2 : 1;
    const float subDt = dt / static_cast<float>(subSteps);

    for (int s = 0; s < subSteps; ++s) {
        const float dx = velX_ * subDt;
        const float dz = velZ_ * subDt;
        const float dy = velY_ * subDt;

        // Jangan biarkan berjalan melangkah keluar ke chunk yang belum sedia
        if (isChunkReadyAt(world, posX_ + dx, posZ_)) {
            resolveAxisX(world, dx);
        }
        if (isChunkReadyAt(world, posX_, posZ_ + dz)) {
            resolveAxisZ(world, dz);
        }

        bool hitFloor = false;
        if (resolveAxisY(world, dy, hitFloor)) {
            velY_ = 0.0f;
        }
        onGround_ = hitFloor;
    }

    if (posY_ < 1.1f) {
        posY_ = 1.1f;
        velY_ = 0.0f;
        onGround_ = true;
    }

    const float movedX = posX_ - startX;
    const float movedZ = posZ_ - startZ;
    ev.movedHorizontalDist = std::sqrt(movedX * movedX + movedZ * movedZ);

    if (inWater_) {
        fallPeakY_ = posY_;
    } else if (!onGround_) {
        if (posY_ > fallPeakY_) fallPeakY_ = posY_;
    } else {
        if (!wasOnGround) {
            const float drop = fallPeakY_ - posY_;
            if (drop > 0.5f) {
                ev.landedFallDistance = drop;
            }
        }
        fallPeakY_ = posY_;
        stepAccum_ += ev.movedHorizontalDist;
        if (stepAccum_ >= 1.65f) {
            stepAccum_ = 0.0f;
            ev.stepped = true;
        }
    }

    return ev;
}

bool PlayerController::resolveAxisX(const World& world, float dx) {
    if (std::fabs(dx) < 1e-6f) return false;
    posX_ += dx;

    const int minX = fastFloor(posX_ - kHalfWidth);
    const int maxX = fastFloor(posX_ + kHalfWidth);
    const int minY = fastFloor(posY_ + kEps);
    const int maxY = fastFloor(posY_ + kHeight - kEps);
    const int minZ = fastFloor(posZ_ - kHalfWidth + kEps);
    const int maxZ = fastFloor(posZ_ + kHalfWidth - kEps);

    bool collided = false;
    for (int y = minY; y <= maxY; ++y) {
        for (int z = minZ; z <= maxZ; ++z) {
            for (int x = minX; x <= maxX; ++x) {
                if (!BlockRegistry::isSolid(world.getBlockWorld(x, y, z))) continue;
                if (dx > 0.0f) {
                    posX_ = static_cast<float>(x) - kHalfWidth - kEps;
                } else {
                    posX_ = static_cast<float>(x + 1) + kHalfWidth + kEps;
                }
                collided = true;
            }
        }
    }
    return collided;
}

bool PlayerController::resolveAxisZ(const World& world, float dz) {
    if (std::fabs(dz) < 1e-6f) return false;
    posZ_ += dz;

    const int minX = fastFloor(posX_ - kHalfWidth + kEps);
    const int maxX = fastFloor(posX_ + kHalfWidth - kEps);
    const int minY = fastFloor(posY_ + kEps);
    const int maxY = fastFloor(posY_ + kHeight - kEps);
    const int minZ = fastFloor(posZ_ - kHalfWidth);
    const int maxZ = fastFloor(posZ_ + kHalfWidth);

    bool collided = false;
    for (int y = minY; y <= maxY; ++y) {
        for (int z = minZ; z <= maxZ; ++z) {
            for (int x = minX; x <= maxX; ++x) {
                if (!BlockRegistry::isSolid(world.getBlockWorld(x, y, z))) continue;
                if (dz > 0.0f) {
                    posZ_ = static_cast<float>(z) - kHalfWidth - kEps;
                } else {
                    posZ_ = static_cast<float>(z + 1) + kHalfWidth + kEps;
                }
                collided = true;
            }
        }
    }
    return collided;
}

bool PlayerController::resolveAxisY(const World& world, float dy, bool& hitFloor) {
    hitFloor = false;
    if (std::fabs(dy) < 1e-6f) {
        // Semak sentuhan lantai ringan bila kelajuan menegak 0
        const int yBelow = fastFloor(posY_ - 0.03f);
        const int minX = fastFloor(posX_ - kHalfWidth + kEps);
        const int maxX = fastFloor(posX_ + kHalfWidth - kEps);
        const int minZ = fastFloor(posZ_ - kHalfWidth + kEps);
        const int maxZ = fastFloor(posZ_ + kHalfWidth - kEps);
        for (int z = minZ; z <= maxZ; ++z) {
            for (int x = minX; x <= maxX; ++x) {
                if (BlockRegistry::isSolid(world.getBlockWorld(x, yBelow, z))) {
                    hitFloor = true;
                    return false;
                }
            }
        }
        return false;
    }

    posY_ += dy;

    const int minX = fastFloor(posX_ - kHalfWidth + kEps);
    const int maxX = fastFloor(posX_ + kHalfWidth - kEps);
    const int minY = fastFloor(posY_);
    const int maxY = fastFloor(posY_ + kHeight);
    const int minZ = fastFloor(posZ_ - kHalfWidth + kEps);
    const int maxZ = fastFloor(posZ_ + kHalfWidth - kEps);

    bool collided = false;
    for (int y = minY; y <= maxY; ++y) {
        for (int z = minZ; z <= maxZ; ++z) {
            for (int x = minX; x <= maxX; ++x) {
                if (!BlockRegistry::isSolid(world.getBlockWorld(x, y, z))) continue;
                if (dy > 0.0f) {
                    posY_ = static_cast<float>(y) - kHeight - kEps;
                } else {
                    posY_ = static_cast<float>(y + 1) + kEps;
                    hitFloor = true;
                }
                collided = true;
            }
        }
    }
    return collided;
}

} // namespace km
