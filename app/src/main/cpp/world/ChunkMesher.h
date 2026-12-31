#pragma once

#include "world/Chunk.h"

#include <cstdint>
#include <vector>

namespace km {

// Bucu termampat 12-bait (2x lebih jimat berbanding float penuh, selamat pada GPU Mali-400/450):
// Membolehkan shader GLES2 membaca skyLight, blockLight & AO terus tanpa bitshift GLSL ES 1.00
struct alignas(4) ChunkVertex {
    uint8_t lx;          // 0..16
    uint8_t ly;          // 0..128
    uint8_t lz;          // 0..16
    uint8_t shade;       // Arah muka * Ambient Occlusion (0..255 -> 0.0..1.0)
    uint8_t skyLight;    // Cahaya langit (0..255 -> 0.0..1.0)
    uint8_t blockLight;  // Cahaya obor/glowstone (0..255 -> 0.0..1.0)
    uint16_t u;          // 0..65535
    uint16_t v;          // 0..65535
    uint16_t reserved;   // Penjajaran 4-bait
};

static_assert(sizeof(ChunkVertex) == 12, "ChunkVertex mesti tepat 12 bait");

struct TorchPos {
    uint8_t lx;
    uint8_t ly;
    uint8_t lz;
};

struct ChunkNeighbors {
    const Chunk* posX = nullptr;
    const Chunk* negX = nullptr;
    const Chunk* posZ = nullptr;
    const Chunk* negZ = nullptr;
    const Chunk* posXPosZ = nullptr;
    const Chunk* posXNegZ = nullptr;
    const Chunk* negXPosZ = nullptr;
    const Chunk* negXNegZ = nullptr;
};

struct ChunkMeshData {
    int64_t chunkKey = 0;
    int cx = 0;
    int cz = 0;
    int maxY = 0;
    std::vector<ChunkVertex> opaqueVerts; // 4 bucu setiap quad (legap & cutout)
    std::vector<ChunkVertex> transVerts;  // 4 bucu setiap quad (air lutsinar)
    std::vector<TorchPos> torches;        // Kedudukan obor 3D tempatan dalam chunk
    std::vector<TorchPos> lanterns;       // Kedudukan tanglung 3D tempatan dalam chunk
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
