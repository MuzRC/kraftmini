#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace km {

constexpr int kChunkSizeX = 16;
constexpr int kChunkSizeY = 128;
constexpr int kChunkSizeZ = 16;
constexpr int kChunkVolume = kChunkSizeX * kChunkSizeY * kChunkSizeZ; // 32,768 bait blok
constexpr int kChunkTotalBytes = kChunkVolume * 2; // 32 KB blok + 32 KB cahaya = 64 KB/chunk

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
    bool loadRawBlocks(const uint8_t* data, size_t len);

    // Cahaya 2-saluran mampat 1 bait: tinggi (4-bit) = skyLight 0..15, rendah (4-bit) = blockLight 0..15
    inline uint8_t getSkyLight(int lx, int ly, int lz) const {
        if (lx < 0 || lx >= kChunkSizeX ||
            ly < 0 || ly >= kChunkSizeY ||
            lz < 0 || lz >= kChunkSizeZ) {
            return 15;
        }
        return static_cast<uint8_t>((lights_[indexOf(lx, ly, lz)] >> 4) & 0x0Fu);
    }

    inline uint8_t getBlockLight(int lx, int ly, int lz) const {
        if (lx < 0 || lx >= kChunkSizeX ||
            ly < 0 || ly >= kChunkSizeY ||
            lz < 0 || lz >= kChunkSizeZ) {
            return 0;
        }
        return static_cast<uint8_t>(lights_[indexOf(lx, ly, lz)] & 0x0Fu);
    }

    inline void setSkyLight(int lx, int ly, int lz, uint8_t level) {
        if (lx < 0 || lx >= kChunkSizeX ||
            ly < 0 || ly >= kChunkSizeY ||
            lz < 0 || lz >= kChunkSizeZ) {
            return;
        }
        const int idx = indexOf(lx, ly, lz);
        const uint8_t clamped = (level > 15u) ? 15u : level;
        lights_[idx] = static_cast<uint8_t>((lights_[idx] & 0x0Fu) | (clamped << 4));
    }

    inline void setBlockLight(int lx, int ly, int lz, uint8_t level) {
        if (lx < 0 || lx >= kChunkSizeX ||
            ly < 0 || ly >= kChunkSizeY ||
            lz < 0 || lz >= kChunkSizeZ) {
            return;
        }
        const int idx = indexOf(lx, ly, lz);
        const uint8_t clamped = (level > 15u) ? 15u : level;
        lights_[idx] = static_cast<uint8_t>((lights_[idx] & 0xF0u) | clamped);
    }

    void clearLight();
    void clear();

    int maxNonAirY() const { return maxNonAirY_; }
    bool isDirty() const { return dirty_; }
    void markDirty() { dirty_ = true; }
    void clearDirty() { dirty_ = false; }

    bool isLightDirty() const { return lightDirty_; }
    void markLightDirty() { lightDirty_ = true; }
    void clearLightDirty() { lightDirty_ = false; }

    bool isModified() const { return modified_; }
    void markModified() { modified_ = true; }
    void clearModified() { modified_ = false; }

    const uint8_t* rawData() const { return blocks_.data(); }
    const uint8_t* rawLightData() const { return lights_.data(); }

private:
    static inline int indexOf(int lx, int ly, int lz) {
        return (ly << 8) | (lz << 4) | lx;
    }

    int cx_ = 0;
    int cz_ = 0;
    int maxNonAirY_ = 0;
    bool dirty_ = true;
    bool lightDirty_ = true;
    bool modified_ = false;
    std::array<uint8_t, kChunkVolume> blocks_;
    std::array<uint8_t, kChunkVolume> lights_;
};

} // namespace km
