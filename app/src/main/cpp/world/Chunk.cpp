#include "world/Chunk.h"

namespace km {

Chunk::Chunk(int cx, int cz)
    : cx_(cx), cz_(cz) {
    blocks_.fill(0);
    lights_.fill(0xF0u); // Lalai langit penuh di udara terbuka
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
}

} // namespace km
