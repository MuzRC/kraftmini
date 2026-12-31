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
    return World::floorDiv16(w);
}
} // namespace

void PlayerController::setSpawnPoint(float x, float y, float z) {
    hasCustomSpawn_ = true;
    customSpawnX_ = x;
    customSpawnY_ = std::clamp(y, 1.5f, static_cast<float>(kChunkSizeY - 3));
    customSpawnZ_ = z;
}

void PlayerController::clearSpawnPoint() {
    hasCustomSpawn_ = false;
}

void PlayerController::resetToSpawn(const World& world) {
    if (hasCustomSpawn_ && isChunkReadyAt(world, customSpawnX_, customSpawnZ_)) {
        posX_ = customSpawnX_;
        posY_ = customSpawnY_;
        posZ_ = customSpawnZ_;
        velX_ = 0.0f;
        velY_ = 0.0f;
        velZ_ = 0.0f;
        onGround_ = false;
        inWater_ = false;
        ensureNotStuck(world);
        fallPeakY_ = posY_;
        stepAccum_ = 0.0f;
        return;
    }

    const int spawnWx = 2;
    const int spawnWz = 9;
    int groundY = world.surfaceHeightAt(spawnWx, spawnWz);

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
    const int minCx = chunkCoord(fastFloor(x - kHalfWidth));
    const int maxCx = chunkCoord(fastFloor(x + kHalfWidth));
    const int minCz = chunkCoord(fastFloor(z - kHalfWidth));
    const int maxCz = chunkCoord(fastFloor(z + kHalfWidth));
    for (int cz = minCz; cz <= maxCz; ++cz) {
        for (int cx = minCx; cx <= maxCx; ++cx) {
            if (world.findChunk(cx, cz) == nullptr) {
                return false;
            }
        }
    }
    return true;
}

bool PlayerController::isAabbSolidOverlap(const World& world, float x, float y, float z) const {
    constexpr float kInset = 0.02f;
    const int minX = fastFloor(x - kHalfWidth + kInset);
    const int maxX = fastFloor(x + kHalfWidth - kInset);
    const int minY = fastFloor(y + kInset);
    const int maxY = fastFloor(y + kHeight - kInset);
    const int minZ = fastFloor(z - kHalfWidth + kInset);
    const int maxZ = fastFloor(z + kHalfWidth - kInset);

    for (int by = minY; by <= maxY; ++by) {
        for (int bz = minZ; bz <= maxZ; ++bz) {
            for (int bx = minX; bx <= maxX; ++bx) {
                if (BlockRegistry::isSolid(world.getBlockWorld(bx, by, bz))) {
                    return true;
                }
            }
        }
    }
    return false;
}

bool PlayerController::ensureNotStuck(const World& world) {
    if (!isChunkReadyAt(world, posX_, posZ_)) {
        return false;
    }
    if (!isAabbSolidOverlap(world, posX_, posY_, posZ_)) {
        return false;
    }

    const int startY = std::max(1, fastFloor(posY_) + 1);
    for (int y = startY; y <= kChunkSizeY - 3; ++y) {
        const float candY = static_cast<float>(y) + kEps;
        if (!isAabbSolidOverlap(world, posX_, candY, posZ_)) {
            posY_ = candY;
            velY_ = 0.0f;
            onGround_ = false;
            fallPeakY_ = posY_;
            return true;
        }
    }
    return false;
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

    const int fx = fastFloor(posX_);
    const int fz = fastFloor(posZ_);
    const uint8_t feetBlk = world.getBlockWorld(fx, fastFloor(posY_ + 0.15f), fz);
    const uint8_t waistBlk = world.getBlockWorld(fx, fastFloor(posY_ + 0.95f), fz);
    const bool onLadder = BlockRegistry::isClimbable(feetBlk) || BlockRegistry::isClimbable(waistBlk);
    inWater_ = !onLadder && (feetBlk == BLK_WATER || waistBlk == BLK_WATER);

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

    ensureNotStuck(world);

    const float horizSpeed = onLadder ? 2.0f : (inWater_ ? kSwimSpeed : kWalkSpeed);
    velX_ = moveX * horizSpeed;
    velZ_ = moveZ * horizSpeed;

    if (onLadder) {
        if (vertical > 0.1f) {
            velY_ = 4.2f;
        } else if (forward > 0.35f) {
            velY_ = 3.8f;
        } else if (vertical < -0.1f || forward < -0.35f) {
            velY_ = -3.4f;
        } else {
            velY_ = 0.0f;
        }
        fallPeakY_ = posY_;
    } else if (inWater_) {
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

    if (inWater_ || onLadder) {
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
    float bestX = posX_;
    for (int y = minY; y <= maxY; ++y) {
        for (int z = minZ; z <= maxZ; ++z) {
            for (int x = minX; x <= maxX; ++x) {
                if (!BlockRegistry::isSolid(world.getBlockWorld(x, y, z))) continue;
                if (dx > 0.0f) {
                    bestX = std::min(bestX, static_cast<float>(x) - kHalfWidth - kEps);
                } else {
                    bestX = std::max(bestX, static_cast<float>(x + 1) + kHalfWidth + kEps);
                }
                collided = true;
            }
        }
    }
    if (collided) {
        posX_ = bestX;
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
    float bestZ = posZ_;
    for (int y = minY; y <= maxY; ++y) {
        for (int z = minZ; z <= maxZ; ++z) {
            for (int x = minX; x <= maxX; ++x) {
                if (!BlockRegistry::isSolid(world.getBlockWorld(x, y, z))) continue;
                if (dz > 0.0f) {
                    bestZ = std::min(bestZ, static_cast<float>(z) - kHalfWidth - kEps);
                } else {
                    bestZ = std::max(bestZ, static_cast<float>(z + 1) + kHalfWidth + kEps);
                }
                collided = true;
            }
        }
    }
    if (collided) {
        posZ_ = bestZ;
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
    const int maxY = fastFloor(posY_ + kHeight - kEps);
    const int minZ = fastFloor(posZ_ - kHalfWidth + kEps);
    const int maxZ = fastFloor(posZ_ + kHalfWidth - kEps);

    bool collided = false;
    float bestY = posY_;
    for (int y = minY; y <= maxY; ++y) {
        for (int z = minZ; z <= maxZ; ++z) {
            for (int x = minX; x <= maxX; ++x) {
                if (!BlockRegistry::isSolid(world.getBlockWorld(x, y, z))) continue;
                if (dy > 0.0f) {
                    bestY = std::min(bestY, static_cast<float>(y) - kHeight - kEps);
                } else {
                    bestY = std::max(bestY, static_cast<float>(y + 1) + kEps);
                    hitFloor = true;
                }
                collided = true;
            }
        }
    }
    if (collided) {
        posY_ = bestY;
    }
    return collided;
}

} // namespace km
