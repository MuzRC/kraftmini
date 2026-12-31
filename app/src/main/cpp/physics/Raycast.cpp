#include "physics/Raycast.h"
#include "world/BlockRegistry.h"

#include <cmath>

namespace km {

namespace {
constexpr float kLargeT = 1.0e30f;

inline int fastFloor(float v) {
    const int i = static_cast<int>(v);
    return (v < static_cast<float>(i)) ? (i - 1) : i;
}
} // namespace

RaycastHit Raycast::cast(
    const World& world,
    float ox, float oy, float oz,
    float dx, float dy, float dz,
    float maxDist,
    bool hitWater
) {
    RaycastHit result{};

    const float lenSq = dx * dx + dy * dy + dz * dz;
    if (lenSq < 1e-8f || maxDist <= 0.0f) {
        return result;
    }
    const float invLen = 1.0f / std::sqrt(lenSq);
    dx *= invLen;
    dy *= invLen;
    dz *= invLen;

    int vx = fastFloor(ox);
    int vy = fastFloor(oy);
    int vz = fastFloor(oz);

    const int stepX = (dx > 0.0f) ? 1 : ((dx < 0.0f) ? -1 : 0);
    const int stepY = (dy > 0.0f) ? 1 : ((dy < 0.0f) ? -1 : 0);
    const int stepZ = (dz > 0.0f) ? 1 : ((dz < 0.0f) ? -1 : 0);

    auto initAxis = [](float origin, float dir, int voxel, int step, float& tMax, float& tDelta) {
        if (std::fabs(dir) < 1e-6f) {
            tMax = kLargeT;
            tDelta = kLargeT;
            return;
        }
        const float nextBoundary = static_cast<float>(voxel + (step > 0 ? 1 : 0));
        tMax = (nextBoundary - origin) / dir;
        if (tMax < 0.0f) tMax = 0.0f;
        tDelta = std::fabs(1.0f / dir);
    };

    float tMaxX = 0.0f, tDeltaX = 0.0f;
    float tMaxY = 0.0f, tDeltaY = 0.0f;
    float tMaxZ = 0.0f, tDeltaZ = 0.0f;

    initAxis(ox, dx, vx, stepX, tMaxX, tDeltaX);
    initAxis(oy, dy, vy, stepY, tMaxY, tDeltaY);
    initAxis(oz, dz, vz, stepZ, tMaxZ, tDeltaZ);

    int lastNx = 0;
    int lastNy = 0;
    int lastNz = 0;
    float t = 0.0f;

    // Semak blok pada titik permulaan juga (jika mata menyentuh blok)
    for (int iter = 0; iter < 64 && t <= maxDist; ++iter) {
        if (vy >= 0 && vy < kChunkSizeY) {
            const uint8_t blk = world.getBlockWorld(vx, vy, vz);
            if (blk != BLK_AIR && (hitWater || blk != BLK_WATER)) {
                result.hit = true;
                result.bx = vx;
                result.by = vy;
                result.bz = vz;
                result.nx = lastNx;
                result.ny = lastNy;
                result.nz = lastNz;
                result.blockId = blk;
                result.distance = t;
                return result;
            }
        }

        if (tMaxX <= tMaxY && tMaxX <= tMaxZ) {
            vx += stepX;
            t = tMaxX;
            tMaxX += tDeltaX;
            lastNx = -stepX;
            lastNy = 0;
            lastNz = 0;
        } else if (tMaxY <= tMaxZ) {
            vy += stepY;
            t = tMaxY;
            tMaxY += tDeltaY;
            lastNx = 0;
            lastNy = -stepY;
            lastNz = 0;
        } else {
            vz += stepZ;
            t = tMaxZ;
            tMaxZ += tDeltaZ;
            lastNx = 0;
            lastNy = 0;
            lastNz = -stepZ;
        }
    }

    return result;
}

} // namespace km
