#pragma once

#include "world/Chunk.h"
#include "world/ChunkMesher.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <unordered_map>

namespace km {

class World {
public:
    World() = default;

    void generateInitialGrid(int radiusChunks);
    void clear();

    Chunk* findChunk(int cx, int cz);
    const Chunk* findChunk(int cx, int cz) const;

    uint8_t getBlockWorld(int wx, int wy, int wz) const;
    void setBlockWorld(int wx, int wy, int wz, uint8_t blockId);

    void markAllChunksDirty();
    void rebuildDirtyChunks(const std::function<void(const ChunkMeshData&)>& onMeshReady);

    int activeChunkCount() const { return static_cast<int>(chunks_.size()); }
    int chunkMemoryKB() const { return activeChunkCount() * (kChunkVolume / 1024); }

private:
    static int floorDiv16(int v);
    static int floorMod16(int v);
    static uint32_t hash2D(int x, int z);

    void populateChunkTerrain(Chunk& chunk);
    void placeTreeWorld(int wx, int baseY, int wz);
    void buildSpawnLandmark();

    std::unordered_map<int64_t, std::unique_ptr<Chunk>> chunks_;
    ChunkMeshData scratchMesh_;
};

} // namespace km
