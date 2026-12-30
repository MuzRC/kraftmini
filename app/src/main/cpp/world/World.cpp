#include "world/World.h"
#include "world/BlockRegistry.h"
#include "core/AndroidLog.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace km {

namespace {
constexpr int kSeaLevel = 26;

int terrainHeightAt(int wx, int wz) {
    const float fx = static_cast<float>(wx);
    const float fz = static_cast<float>(wz);

    // Gelombang bukit berbilang frekuensi sementara sebelum penjana FastNoiseLite Fasa 4
    const float h1 = std::sin(fx * 0.055f) * std::cos(fz * 0.055f) * 8.5f;
    const float h2 = std::sin((fx + fz) * 0.095f) * 3.5f;
    const float h3 = std::cos((fx * 0.14f) - (fz * 0.11f)) * 2.0f;

    // Ratakan sedikit kawasan tengah berhampiran (0,0) untuk dataran ujian
    const float distCenter = std::sqrt(fx * fx + fz * fz);
    const float centerBlend = std::clamp((distCenter - 6.0f) / 14.0f, 0.0f, 1.0f);

    const float base = 29.0f + (h1 + h2 + h3) * (0.25f + 0.75f * centerBlend);
    return std::clamp(static_cast<int>(std::round(base)), 6, 90);
}
} // namespace

int World::floorDiv16(int v) {
    return (v >= 0) ? (v >> 4) : ((v - 15) >> 4);
}

int World::floorMod16(int v) {
    const int r = v & 15;
    return r;
}

uint32_t World::hash2D(int x, int z) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(z) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

void World::clear() {
    chunks_.clear();
}

void World::generateInitialGrid(int radiusChunks) {
    chunks_.clear();

    // Pas 1: Jana rupa bumi asas untuk semua chunk dalam grid (contoh 5x5 = radius 2)
    for (int cz = -radiusChunks; cz <= radiusChunks; ++cz) {
        for (int cx = -radiusChunks; cx <= radiusChunks; ++cx) {
            auto chunk = std::make_unique<Chunk>(cx, cz);
            populateChunkTerrain(*chunk);
            chunks_[chunk->key()] = std::move(chunk);
        }
    }

    // Pas 2: Tanam pokok oak merentas sempadan chunk (daun boleh masuk chunk jiran dengan lancar)
    const int minW = (-radiusChunks) * kChunkSizeX + 3;
    const int maxW = (radiusChunks + 1) * kChunkSizeX - 4;
    for (int wz = minW; wz <= maxW; wz += 4) {
        for (int wx = minW; wx <= maxW; wx += 4) {
            // Elak pokok bertindih dengan pondok tengah
            if (wx >= -6 && wx <= 10 && wz >= -6 && wz <= 10) {
                continue;
            }
            const uint32_t h = hash2D(wx, wz);
            if ((h % 11u) != 0u) {
                continue;
            }
            const int jx = wx + static_cast<int>((h >> 4) % 3u) - 1;
            const int jz = wz + static_cast<int>((h >> 8) % 3u) - 1;
            const int topY = terrainHeightAt(jx, jz);
            if (topY > kSeaLevel + 1 && getBlockWorld(jx, topY, jz) == BLK_GRASS) {
                placeTreeWorld(jx, topY + 1, jz);
            }
        }
    }

    // Pas 3: Bina mercu tanda pondok ujian berhampiran pusat dunia
    buildSpawnLandmark();
    markAllChunksDirty();

    KM_LOGI(
        "World Fasa 3 siap: %d chunk aktif (%d KB memori blok mentah)",
        activeChunkCount(), chunkMemoryKB()
    );
}

void World::populateChunkTerrain(Chunk& chunk) {
    const int originX = chunk.worldOriginX();
    const int originZ = chunk.worldOriginZ();

    for (int lz = 0; lz < kChunkSizeZ; ++lz) {
        for (int lx = 0; lx < kChunkSizeX; ++lx) {
            const int wx = originX + lx;
            const int wz = originZ + lz;
            const int surfaceY = terrainHeightAt(wx, wz);

            chunk.setBlock(lx, 0, lz, BLK_BEDROCK);

            for (int y = 1; y <= surfaceY; ++y) {
                uint8_t blk = BLK_STONE;
                if (y == surfaceY) {
                    blk = (surfaceY <= kSeaLevel + 1) ? BLK_SAND : BLK_GRASS;
                } else if (y >= surfaceY - 3) {
                    blk = (surfaceY <= kSeaLevel + 1) ? BLK_SAND : BLK_DIRT;
                } else {
                    const uint32_t oreHash = hash2D(wx * 31 + y, wz * 17 - y);
                    if (y < 14 && (oreHash % 53u) == 0u) {
                        blk = BLK_DIAMOND_ORE;
                    } else if (y < 18 && (oreHash % 67u) == 0u) {
                        blk = BLK_GOLD;
                    } else {
                        blk = BLK_STONE;
                    }
                }
                chunk.setBlock(lx, y, lz, blk);
            }

            // Isi lembah rendah dengan air sehingga paras laut
            if (surfaceY < kSeaLevel) {
                for (int y = surfaceY + 1; y <= kSeaLevel; ++y) {
                    chunk.setBlock(lx, y, lz, BLK_WATER);
                }
            }
        }
    }
}

void World::placeTreeWorld(int wx, int baseY, int wz) {
    const int trunkH = 4 + static_cast<int>(hash2D(wx, wz) % 2u);
    for (int dy = 0; dy < trunkH; ++dy) {
        setBlockWorld(wx, baseY + dy, wz, BLK_LOG);
    }

    const int canopyStart = baseY + trunkH - 2;
    for (int dy = 0; dy <= 2; ++dy) {
        const int radius = (dy == 2) ? 1 : 2;
        const int y = canopyStart + dy;
        for (int dz = -radius; dz <= radius; ++dz) {
            for (int dx = -radius; dx <= radius; ++dx) {
                if (dx == 0 && dz == 0 && y < baseY + trunkH) continue;
                if (radius == 2 && std::abs(dx) == 2 && std::abs(dz) == 2) continue;
                if (getBlockWorld(wx + dx, y, wz + dz) == BLK_AIR) {
                    setBlockWorld(wx + dx, y, wz + dz, BLK_LEAVES);
                }
            }
        }
    }
    setBlockWorld(wx, canopyStart + 3, wz, BLK_LEAVES);
}

void World::buildSpawnLandmark() {
    const int baseY = terrainHeightAt(2, 2);

    // Lantai dataran batu buntar
    for (int wz = -1; wz <= 5; ++wz) {
        for (int wx = -1; wx <= 5; ++wx) {
            for (int y = baseY - 3; y <= baseY; ++y) {
                setBlockWorld(wx, y, wz, (y == baseY) ? BLK_COBBLE : BLK_DIRT);
            }
            for (int y = baseY + 1; y <= baseY + 6; ++y) {
                setBlockWorld(wx, y, wz, BLK_AIR);
            }
        }
    }

    // Dinding bata + tingkap kaca + bumbung papan kayu
    for (int wz = 0; wz <= 4; ++wz) {
        for (int wx = 0; wx <= 4; ++wx) {
            const bool edge = (wx == 0 || wx == 4 || wz == 0 || wz == 4);
            if (edge) {
                setBlockWorld(wx, baseY + 1, wz, BLK_BRICKS);
                const bool window = ((wx == 0 || wx == 4) && wz == 2) || (wz == 0 && wx == 2);
                setBlockWorld(wx, baseY + 2, wz, window ? BLK_GLASS : BLK_BRICKS);
                setBlockWorld(wx, baseY + 3, wz, BLK_PLANKS);
            }
            setBlockWorld(wx, baseY + 4, wz, BLK_PLANKS);
        }
    }
    // Pintu masuk menghadap +Z
    setBlockWorld(2, baseY + 1, 4, BLK_AIR);
    setBlockWorld(2, baseY + 2, 4, BLK_AIR);
    // Tiang emas penanda tengah
    setBlockWorld(-1, baseY + 1, 5, BLK_GOLD);
    setBlockWorld(5, baseY + 1, 5, BLK_GOLD);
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
    chunk->setBlock(lx, wy, lz, blockId);

    // Tandakan chunk jiran sebagai dirty jika blok di sempadan diubah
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

void World::rebuildDirtyChunks(const std::function<void(const ChunkMeshData&)>& onMeshReady) {
    for (auto& kv : chunks_) {
        Chunk& chunk = *kv.second;
        if (!chunk.isDirty()) {
            continue;
        }
        ChunkNeighbors nb;
        nb.posX = findChunk(chunk.cx() + 1, chunk.cz());
        nb.negX = findChunk(chunk.cx() - 1, chunk.cz());
        nb.posZ = findChunk(chunk.cx(), chunk.cz() + 1);
        nb.negZ = findChunk(chunk.cx(), chunk.cz() - 1);

        ChunkMesher::buildMesh(chunk, nb, scratchMesh_);
        chunk.clearDirty();
        onMeshReady(scratchMesh_);
    }
}

} // namespace km
