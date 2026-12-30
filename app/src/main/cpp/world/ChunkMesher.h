#pragma once

#include "world/Chunk.h"

#include <cstdint>
#include <vector>

namespace km {

// Bucu termampat 8-bait (3x lebih jimat RAM & jalur lebar GPU berbanding 6 float = 24 bait)
struct alignas(4) ChunkVertex {
    uint8_t lx;       // 0..16
    uint8_t ly;       // 0..128
    uint8_t lz;       // 0..16
    uint8_t shade;    // 0..255 dinormalisasi ke 0.0..1.0 dalam shader
    uint16_t u;       // 0..65535 dinormalisasi ke 0.0..1.0
    uint16_t v;       // 0..65535 dinormalisasi ke 0.0..1.0
};

static_assert(sizeof(ChunkVertex) == 8, "ChunkVertex mesti tepat 8 bait");

struct ChunkNeighbors {
    const Chunk* posX = nullptr;
    const Chunk* negX = nullptr;
    const Chunk* posZ = nullptr;
    const Chunk* negZ = nullptr;
};

struct ChunkMeshData {
    int64_t chunkKey = 0;
    int cx = 0;
    int cz = 0;
    int maxY = 0;
    std::vector<ChunkVertex> opaqueVerts; // 4 bucu setiap muka (quad)
    std::vector<ChunkVertex> transVerts;  // 4 bucu setiap muka (air lutsinar)
};

class ChunkMesher {
public:
    static void buildMesh(
        const Chunk& chunk,
        const ChunkNeighbors& neighbors,
        ChunkMeshData& outMesh
    );
};

} // namespace km
