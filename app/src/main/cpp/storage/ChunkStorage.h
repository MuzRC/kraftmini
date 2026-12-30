#pragma once

#include "world/Chunk.h"

#include <mutex>
#include <string>

namespace km {

class ChunkStorage {
public:
    ChunkStorage() = default;
    explicit ChunkStorage(const std::string& chunksDir);

    void setDirectory(const std::string& chunksDir);
    bool isEnabled() const;

    // 100% thread-safe: selamat dipanggil dari render thread & worker thread
    bool saveChunk(const Chunk& chunk);
    bool loadChunk(Chunk& chunk);

private:
    std::string chunkPathLocked(int cx, int cz) const;
    static bool ensureDirExists(const std::string& path);

    mutable std::mutex ioMutex_;
    std::string chunksDir_;
};

} // namespace km
