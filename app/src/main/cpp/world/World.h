#pragma once

#include "storage/ChunkStorage.h"
#include "world/Chunk.h"
#include "world/ChunkMesher.h"
#include "world/WorldGen.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace km {

class World {
public:
    explicit World(
        uint32_t seed = 20260401u,
        bool flatWorld = false,
        const std::string& chunksDir = ""
    );
    ~World();

    World(const World&) = delete;
    World& operator=(const World&) = delete;

    uint32_t seed() const { return generator_.seed(); }
    bool isFlatWorld() const { return generator_.isFlatWorld(); }

    void setRenderDistance(int radiusChunks);
    int renderDistance() const { return renderDistance_; }

    // Jana / muat 3x3 chunk teras di sekitar titik pemain supaya skrin tidak kosong
    void primeSpawnArea(int centerCx, int centerCz);

    void updateStreaming(
        float playerX,
        float playerZ,
        const std::function<void(const ChunkMeshData&)>& onMeshReady,
        const std::function<void(int64_t)>& onChunkUnloaded
    );

    void markAllChunksDirty();
    void rebuildImmediateBudget(
        float playerX,
        float playerZ,
        int maxChunks,
        const std::function<void(const ChunkMeshData&)>& onMeshReady
    );

    // Simpan semua chunk yang telah diubah oleh pemain ke storan .kmc (zlib)
    int saveAllModifiedChunks();

    // Pembersihan memori agresif bila sistem Android 8 memberi amaran RAM rendah
    int trimMemory(
        float playerX,
        float playerZ,
        const std::function<void(int64_t)>& onChunkUnloaded
    );

    Chunk* findChunk(int cx, int cz);
    const Chunk* findChunk(int cx, int cz) const;

    static int floorDiv16(int v);
    static int floorMod16(int v);

    uint8_t getBlockWorld(int wx, int wy, int wz) const;
    bool setBlockWorld(int wx, int wy, int wz, uint8_t blockId);
    int surfaceHeightAt(int wx, int wz) const { return generator_.surfaceHeightAt(wx, wz); }

    int activeChunkCount() const { return static_cast<int>(chunks_.size()); }
    int chunkMemoryKB() const { return activeChunkCount() * (kChunkVolume / 1024); }
    int pendingGenCount() const { return pendingGenCount_.load(); }

private:

    void loadOrGenerateChunk(Chunk& chunk);
    void workerLoop();
    void enqueueMissingChunks(int centerCx, int centerCz);
    void unloadFarChunks(
        int centerCx,
        int centerCz,
        const std::function<void(int64_t)>& onChunkUnloaded
    );
    void integrateReadyChunks(int centerCx, int centerCz, int maxPerFrame);

    WorldGen generator_;
    ChunkStorage storage_;
    std::unordered_map<int64_t, std::unique_ptr<Chunk>> chunks_;
    struct DirtyRef {
        Chunk* chunk;
        int distSq;
    };

    ChunkMeshData scratchMesh_;
    std::vector<DirtyRef> dirtyListScratch_;
    std::vector<int64_t> unloadKeysScratch_;

    int renderDistance_ = 4;
    int lastPlayerCx_ = 0x7fffffff;
    int lastPlayerCz_ = 0x7fffffff;
    bool needsRescan_ = true;

    std::thread workerThread_;
    std::mutex queueMutex_;
    std::condition_variable queueCv_;
    bool stopWorker_ = false;
    uint64_t workerEpoch_ = 0;
    std::deque<std::pair<int, int>> genQueue_;
    std::unordered_set<int64_t> inFlightKeys_;
    std::deque<std::unique_ptr<Chunk>> readyChunks_;
    std::atomic<int> pendingGenCount_{0};
};

} // namespace km
