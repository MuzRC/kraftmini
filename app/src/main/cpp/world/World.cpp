#include "world/World.h"
#include "world/BlockRegistry.h"
#include "world/Lighting.h"
#include "core/AndroidLog.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace km {

int World::floorDiv16(int v) {
    return (v >= 0) ? (v >> 4) : ((v - 15) >> 4);
}

int World::floorMod16(int v) {
    return v & 15;
}

World::World(uint32_t seed, bool flatWorld, const std::string& chunksDir)
    : generator_(seed, flatWorld),
      storage_(chunksDir) {
    workerThread_ = std::thread(&World::workerLoop, this);
    KM_LOGI(
        "World Fasa 8 dimulakan (seed=%u, flat=%d, storage=%s)",
        seed, flatWorld ? 1 : 0, chunksDir.empty() ? "OFF" : chunksDir.c_str()
    );
}

World::~World() {
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        stopWorker_ = true;
        genQueue_.clear();
    }
    queueCv_.notify_all();
    if (workerThread_.joinable()) {
        workerThread_.join();
    }
    // Pastikan tiada perubahan blok hilang sebelum dunia dilepaskan
    saveAllModifiedChunks();
    chunks_.clear();
    KM_LOGI("World Fasa 8 ditamatkan & disimpan dengan bersih");
}

void World::setRenderDistance(int radiusChunks) {
    const int clamped = std::clamp(radiusChunks, 3, 6);
    if (clamped != renderDistance_) {
        renderDistance_ = clamped;
        needsRescan_ = true;
        KM_LOGI("Jarak pandangan dikemas kini kepada %d chunk", renderDistance_);
    }
}

void World::loadOrGenerateChunk(Chunk& chunk) {
    if (storage_.isEnabled() && storage_.loadChunk(chunk)) {
        Lighting::computeChunkLocalLight(chunk);
        chunk.clearModified();
        chunk.markDirty();
        return;
    }
    generator_.generateChunk(chunk);
    chunk.clearModified();
    chunk.markDirty();
}

void World::primeSpawnArea(int centerCx, int centerCz) {
    for (int dz = -1; dz <= 1; ++dz) {
        for (int dx = -1; dx <= 1; ++dx) {
            const int cx = centerCx + dx;
            const int cz = centerCz + dz;
            const int64_t key = packChunkKey(cx, cz);
            if (chunks_.find(key) != chunks_.end()) {
                continue;
            }
            auto chunk = std::make_unique<Chunk>(cx, cz);
            loadOrGenerateChunk(*chunk);
            chunks_[key] = std::move(chunk);
        }
    }
    std::unordered_set<int64_t> touched;
    for (int dz = -1; dz <= 1; ++dz) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (Chunk* ch = findChunk(centerCx + dx, centerCz + dz)) {
                Lighting::propagateBordersForNewChunk(*this, *ch, touched);
            }
        }
    }
    for (int64_t key : touched) {
        auto it = chunks_.find(key);
        if (it != chunks_.end()) it->second->markDirty();
    }
    needsRescan_ = true;
}

void World::workerLoop() {
    while (true) {
        std::pair<int, int> task{};
        {
            std::unique_lock<std::mutex> lock(queueMutex_);
            queueCv_.wait(lock, [this]() {
                return stopWorker_ || !genQueue_.empty();
            });
            if (stopWorker_) {
                break;
            }
            task = genQueue_.front();
            genQueue_.pop_front();
            pendingGenCount_.store(static_cast<int>(genQueue_.size()));
        }

        auto chunk = std::make_unique<Chunk>(task.first, task.second);
        loadOrGenerateChunk(*chunk);

        {
            std::lock_guard<std::mutex> lock(queueMutex_);
            if (!stopWorker_) {
                readyChunks_.push_back(std::move(chunk));
            }
        }
    }
}

void World::enqueueMissingChunks(int centerCx, int centerCz) {
    struct Candidate {
        int cx;
        int cz;
        int distSq;
    };

    const int rd = renderDistance_;
    const int maxDistSq = rd * rd + 2;
    std::vector<Candidate> missing;
    missing.reserve(static_cast<size_t>((rd * 2 + 1) * (rd * 2 + 1)));

    std::lock_guard<std::mutex> lock(queueMutex_);

    std::deque<std::pair<int, int>> filtered;
    const int keepDistSq = (rd + 1) * (rd + 1) + 2;
    for (const auto& item : genQueue_) {
        const int dx = item.first - centerCx;
        const int dz = item.second - centerCz;
        if (dx * dx + dz * dz <= keepDistSq) {
            filtered.push_back(item);
        } else {
            inFlightKeys_.erase(packChunkKey(item.first, item.second));
        }
    }
    genQueue_.swap(filtered);

    for (int dz = -rd; dz <= rd; ++dz) {
        for (int dx = -rd; dx <= rd; ++dx) {
            const int d2 = dx * dx + dz * dz;
            if (d2 > maxDistSq) continue;

            const int cx = centerCx + dx;
            const int cz = centerCz + dz;
            const int64_t key = packChunkKey(cx, cz);
            if (chunks_.find(key) != chunks_.end()) continue;
            if (inFlightKeys_.find(key) != inFlightKeys_.end()) continue;

            missing.push_back({cx, cz, d2});
        }
    }

    if (!missing.empty()) {
        std::sort(missing.begin(), missing.end(), [](const Candidate& a, const Candidate& b) {
            return a.distSq < b.distSq;
        });
        for (const auto& c : missing) {
            const int64_t key = packChunkKey(c.cx, c.cz);
            inFlightKeys_.insert(key);
            genQueue_.emplace_back(c.cx, c.cz);
        }
        pendingGenCount_.store(static_cast<int>(genQueue_.size()));
        queueCv_.notify_one();
    } else {
        pendingGenCount_.store(static_cast<int>(genQueue_.size()));
    }
}

void World::unloadFarChunks(
    int centerCx,
    int centerCz,
    const std::function<void(int64_t)>& onChunkUnloaded
) {
    const int unloadRadius = renderDistance_ + 1;
    const int maxKeepSq = unloadRadius * unloadRadius + 3;

    std::vector<int64_t> toRemove;
    for (auto& kv : chunks_) {
        Chunk& c = *kv.second;
        const int dx = c.cx() - centerCx;
        const int dz = c.cz() - centerCz;
        if (dx * dx + dz * dz > maxKeepSq) {
            // Simpan dahulu ke disk sebelum buang dari RAM jika pernah diubah pemain
            if (c.isModified() && storage_.isEnabled()) {
                if (storage_.saveChunk(c)) {
                    c.clearModified();
                }
            }
            toRemove.push_back(kv.first);
        }
    }

    for (int64_t key : toRemove) {
        chunks_.erase(key);
        if (onChunkUnloaded) {
            onChunkUnloaded(key);
        }
    }
}

int World::saveAllModifiedChunks() {
    if (!storage_.isEnabled()) {
        return 0;
    }
    int savedCount = 0;
    for (auto& kv : chunks_) {
        Chunk& c = *kv.second;
        if (c.isModified()) {
            if (storage_.saveChunk(c)) {
                c.clearModified();
                ++savedCount;
            }
        }
    }
    if (savedCount > 0) {
        KM_LOGI("Berjaya simpan %d chunk terubah ke storan", savedCount);
    }
    return savedCount;
}

void World::integrateReadyChunks(int centerCx, int centerCz, int maxPerFrame) {
    const int maxKeepSq = (renderDistance_ + 1) * (renderDistance_ + 1) + 3;

    for (int i = 0; i < maxPerFrame; ++i) {
        std::unique_ptr<Chunk> ready;
        {
            std::lock_guard<std::mutex> lock(queueMutex_);
            if (readyChunks_.empty()) {
                break;
            }
            ready = std::move(readyChunks_.front());
            readyChunks_.pop_front();
            inFlightKeys_.erase(ready->key());
        }

        const int cx = ready->cx();
        const int cz = ready->cz();
        const int dx = cx - centerCx;
        const int dz = cz - centerCz;
        if (dx * dx + dz * dz > maxKeepSq) {
            continue;
        }

        const int64_t key = ready->key();
        ready->markDirty();
        Chunk* inserted = ready.get();
        chunks_[key] = std::move(ready);

        std::unordered_set<int64_t> touched;
        Lighting::propagateBordersForNewChunk(*this, *inserted, touched);
        for (int64_t tk : touched) {
            auto it = chunks_.find(tk);
            if (it != chunks_.end()) it->second->markDirty();
        }

        if (Chunk* n = findChunk(cx + 1, cz)) n->markDirty();
        if (Chunk* n = findChunk(cx - 1, cz)) n->markDirty();
        if (Chunk* n = findChunk(cx, cz + 1)) n->markDirty();
        if (Chunk* n = findChunk(cx, cz - 1)) n->markDirty();
    }
}

void World::updateStreaming(
    float playerX,
    float playerZ,
    const std::function<void(const ChunkMeshData&)>& onMeshReady,
    const std::function<void(int64_t)>& onChunkUnloaded
) {
    const int pcx = floorDiv16(static_cast<int>(std::floor(playerX)));
    const int pcz = floorDiv16(static_cast<int>(std::floor(playerZ)));

    if (pcx != lastPlayerCx_ || pcz != lastPlayerCz_ || needsRescan_) {
        lastPlayerCx_ = pcx;
        lastPlayerCz_ = pcz;
        needsRescan_ = false;
        unloadFarChunks(pcx, pcz, onChunkUnloaded);
        enqueueMissingChunks(pcx, pcz);
    }

    integrateReadyChunks(pcx, pcz, 3);
    rebuildImmediateBudget(playerX, playerZ, 2, onMeshReady);
}

void World::rebuildImmediateBudget(
    float playerX,
    float playerZ,
    int maxChunks,
    const std::function<void(const ChunkMeshData&)>& onMeshReady
) {
    if (maxChunks <= 0) return;

    const int pcx = floorDiv16(static_cast<int>(std::floor(playerX)));
    const int pcz = floorDiv16(static_cast<int>(std::floor(playerZ)));

    struct DirtyRef {
        Chunk* chunk;
        int distSq;
    };
    std::vector<DirtyRef> dirtyList;
    dirtyList.reserve(16);

    for (auto& kv : chunks_) {
        Chunk* c = kv.second.get();
        if (!c->isDirty()) continue;
        const int dx = c->cx() - pcx;
        const int dz = c->cz() - pcz;
        dirtyList.push_back({c, dx * dx + dz * dz});
    }

    if (dirtyList.empty()) {
        return;
    }

    const int count = std::min(maxChunks, static_cast<int>(dirtyList.size()));
    std::partial_sort(
        dirtyList.begin(),
        dirtyList.begin() + count,
        dirtyList.end(),
        [](const DirtyRef& a, const DirtyRef& b) {
            return a.distSq < b.distSq;
        }
    );

    for (int i = 0; i < count; ++i) {
        Chunk& chunk = *dirtyList[i].chunk;
        ChunkNeighbors nb;
        nb.posX = findChunk(chunk.cx() + 1, chunk.cz());
        nb.negX = findChunk(chunk.cx() - 1, chunk.cz());
        nb.posZ = findChunk(chunk.cx(), chunk.cz() + 1);
        nb.negZ = findChunk(chunk.cx(), chunk.cz() - 1);

        ChunkMesher::buildMesh(chunk, nb, scratchMesh_);
        chunk.clearDirty();
        if (onMeshReady) {
            onMeshReady(scratchMesh_);
        }
    }
}

Chunk* World::findChunk(int cx, int cz) {
    auto it = chunks_.find(packChunkKey(cx, cz));
    return (it != chunks_.end()) ? it->second.get() : nullptr;
}

const Chunk* World::findChunk(int cx, int cz) const {
    auto it = chunks_.find(packChunkKey(cx, cz));
    return (it != chunks_.end()) ? it->second.get() : nullptr;
}

uint8_t World::getBlockWorld(int wx, int wy, int wz) const {
    if (wy < 0 || wy >= kChunkSizeY) {
        return BLK_AIR;
    }
    const Chunk* chunk = findChunk(floorDiv16(wx), floorDiv16(wz));
    if (!chunk) {
        return BLK_AIR;
    }
    return chunk->getBlock(floorMod16(wx), wy, floorMod16(wz));
}

void World::setBlockWorld(int wx, int wy, int wz, uint8_t blockId) {
    if (wy < 0 || wy >= kChunkSizeY) {
        return;
    }
    const int cx = floorDiv16(wx);
    const int cz = floorDiv16(wz);
    Chunk* chunk = findChunk(cx, cz);
    if (!chunk) {
        return;
    }
    const int lx = floorMod16(wx);
    const int lz = floorMod16(wz);
    const uint8_t oldBlockId = chunk->getBlock(lx, wy, lz);
    if (oldBlockId == blockId) {
        return;
    }
    chunk->setBlock(lx, wy, lz, blockId);
    chunk->markModified();

    std::unordered_set<int64_t> touched;
    Lighting::updateLightAtBlock(*this, wx, wy, wz, oldBlockId, blockId, touched);
    for (int64_t tk : touched) {
        auto it = chunks_.find(tk);
        if (it != chunks_.end()) it->second->markDirty();
    }

    if (lx == 0) {
        if (Chunk* nb = findChunk(cx - 1, cz)) nb->markDirty();
    } else if (lx == kChunkSizeX - 1) {
        if (Chunk* nb = findChunk(cx + 1, cz)) nb->markDirty();
    }
    if (lz == 0) {
        if (Chunk* nb = findChunk(cx, cz - 1)) nb->markDirty();
    } else if (lz == kChunkSizeZ - 1) {
        if (Chunk* nb = findChunk(cx, cz + 1)) nb->markDirty();
    }
}

void World::markAllChunksDirty() {
    for (auto& kv : chunks_) {
        kv.second->markDirty();
    }
}

} // namespace km
