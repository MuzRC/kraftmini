#include "world/Chunk.h"

#include <cstring>

namespace km {

Chunk::Chunk(int cx, int cz)
    : cx_(cx), cz_(cz) {
    blocks_.fill(0);
    lights_.fill(0xF0u);
}

void Chunk::setBlock(int lx, int ly, int lz, uint8_t blockId) {
    if (lx < 0 || lx >= kChunkSizeX ||
        ly < 0 || ly >= kChunkSizeY ||
        lz < 0 || lz >= kChunkSizeZ) {
        return;
    }
    const int idx = indexOf(lx, ly, lz);
    if (blocks_[idx] == blockId) {
        return;
    }
    blocks_[idx] = blockId;
    if (blockId != 0 && ly > maxNonAirY_) {
        maxNonAirY_ = ly;
    }
    dirty_ = true;
    lightDirty_ = true;
}

bool Chunk::loadRawBlocks(const uint8_t* data, size_t len) {
    if (!data || len != static_cast<size_t>(kChunkVolume)) {
        return false;
    }
    std::memcpy(blocks_.data(), data, kChunkVolume);
    maxNonAirY_ = 0;
    for (int ly = kChunkSizeY - 1; ly >= 0; --ly) {
        const int base = ly << 8;
        bool found = false;
        for (int i = 0; i < 256; ++i) {
            if (blocks_[base + i] != 0) {
                maxNonAirY_ = ly;
                found = true;
                break;
            }
        }
        if (found) break;
    }
    dirty_ = true;
    lightDirty_ = true;
    modified_ = false;
    return true;
}

void Chunk::clearLight() {
    lights_.fill(0);
    lightDirty_ = true;
}

void Chunk::clear() {
    blocks_.fill(0);
    lights_.fill(0);
    maxNonAirY_ = 0;
    dirty_ = true;
    lightDirty_ = true;
    modified_ = false;
}

} // namespace km
