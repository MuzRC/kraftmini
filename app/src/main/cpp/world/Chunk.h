#pragma once

#include <array>
#include <cstdint>

namespace km {

constexpr int kChunkSizeX = 16;
constexpr int kChunkSizeY = 128;
constexpr int kChunkSizeZ = 16;
constexpr int kChunkVolume = kChunkSizeX * kChunkSizeY * kChunkSizeZ; // 32,768 bait (32 KB)

inline int64_t packChunkKey(int cx, int cz) {
    return (static_cast<int64_t>(cx) << 32) | (static_cast<uint32_t>(cz));
}

class Chunk {
public:
    Chunk(int cx, int cz);

    int cx() const { return cx_; }
    int cz() const { return cz_; }
    int64_t key() const { return packChunkKey(cx_, cz_); }

    int worldOriginX() const { return cx_ * kChunkSizeX; }
    int worldOriginZ() const { return cz_ * kChunkSizeZ; }

    inline uint8_t getBlock(int lx, int ly, int lz) const {
        if (lx < 0 || lx >= kChunkSizeX ||
            ly < 0 || ly >= kChunkSizeY ||
            lz < 0 || lz >= kChunkSizeZ) {
            return 0;
        }
        return blocks_[indexOf(lx, ly, lz)];
    }

    void setBlock(int lx, int ly, int lz, uint8_t blockId);
    void clear();

    int maxNonAirY() const { return maxNonAirY_; }
    bool isDirty() const { return dirty_; }
    void markDirty() { dirty_ = true; }
    void clearDirty() { dirty_ = false; }

    const uint8_t* rawData() const { return blocks_.data(); }

private:
    static inline int indexOf(int lx, int ly, int lz) {
        return (ly << 8) | (lz << 4) | lx;
    }

    int cx_ = 0;
    int cz_ = 0;
    int maxNonAirY_ = 0;
    bool dirty_ = true;
    std::array<uint8_t, kChunkVolume> blocks_;
};

} // namespace km
