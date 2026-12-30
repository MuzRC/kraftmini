#pragma once

#include "world/Chunk.h"

#include <cstdint>
#include <unordered_set>

namespace km {

class World;

class Lighting {
public:
    // Kira cahaya langit & cahaya obor/glowstone setempat dalam satu chunk (selamat dipanggil dari worker thread)
    static void computeChunkLocalLight(Chunk& chunk);

    // Sebarkan cahaya merentas sempadan apabila chunk baharu berjaya dicantum ke dunia
    static void propagateBordersForNewChunk(
        World& world,
        Chunk& chunk,
        std::unordered_set<int64_t>& outTouchedChunkKeys
    );

    // Kemas kini cahaya langit & blok secara tempatan (BFS tambah + padam) selepas blok dipecah/diletak
    static void updateLightAtBlock(
        World& world,
        int wx, int wy, int wz,
        uint8_t oldBlockId,
        uint8_t newBlockId,
        std::unordered_set<int64_t>& outTouchedChunkKeys
    );
};

} // namespace km
