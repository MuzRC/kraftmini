#pragma once

#include "world/World.h"

#include <cstdint>

namespace km {

struct RaycastHit {
    bool hit = false;
    int bx = 0;
    int by = 0;
    int bz = 0;
    int nx = 0;
    int ny = 0;
    int nz = 0;
    uint8_t blockId = 0;
    float distance = 0.0f;
};

class Raycast {
public:
    static RaycastHit cast(
        const World& world,
        float ox, float oy, float oz,
        float dx, float dy, float dz,
        float maxDist = 5.5f,
        bool hitWater = false
    );
};

} // namespace km
