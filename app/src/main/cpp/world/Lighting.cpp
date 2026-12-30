#include "world/Lighting.h"
#include "world/BlockRegistry.h"
#include "world/World.h"

#include <algorithm>
#include <deque>
#include <vector>

namespace km {

namespace {

struct LocalNode {
    uint8_t x;
    uint8_t y;
    uint8_t z;
};

struct WorldNode {
    int x;
    int y;
    int z;
};

struct WorldRemoveNode {
    int x;
    int y;
    int z;
    uint8_t oldVal;
};

constexpr int kDirs[6][3] = {
    { 1,  0,  0},
    {-1,  0,  0},
    { 0,  1,  0},
    { 0, -1,  0},
    { 0,  0,  1},
    { 0,  0, -1}
};

// Had keselamatan untuk elak gelung panjang pada tablet RAM kecil
constexpr size_t kMaxWorldBfsSteps = 4096;

inline int floorDiv16(int v) {
    return (v >= 0) ? (v >> 4) : ((v - 15) >> 4);
}

inline int floorMod16(int v) {
    return v & 15;
}

inline void touchVoxelChunks(int wx, int wz, std::unordered_set<int64_t>& outKeys) {
    const int cx = floorDiv16(wx);
    const int cz = floorDiv16(wz);
    const int lx = floorMod16(wx);
    const int lz = floorMod16(wz);
    outKeys.insert(packChunkKey(cx, cz));
    if (lx == 0) outKeys.insert(packChunkKey(cx - 1, cz));
    if (lx == kChunkSizeX - 1) outKeys.insert(packChunkKey(cx + 1, cz));
    if (lz == 0) outKeys.insert(packChunkKey(cx, cz - 1));
    if (lz == kChunkSizeZ - 1) outKeys.insert(packChunkKey(cx, cz + 1));
}

inline bool isBlockOpaqueForLight(uint8_t blk) {
    return !BlockRegistry::isTransparent(blk);
}

inline int stepAttenuation(uint8_t targetBlk) {
    const uint8_t att = BlockRegistry::lightAttenuation(targetBlk);
    return (att == 0) ? 1 : static_cast<int>(att);
}

void runWorldSkyBfs(
    World& world,
    std::deque<WorldRemoveNode>& remQ,
    std::deque<WorldNode>& addQ,
    std::unordered_set<int64_t>& outTouched
) {
    size_t steps = 0;
    while (!remQ.empty() && steps < kMaxWorldBfsSteps) {
        ++steps;
        const WorldRemoveNode cur = remQ.front();
        remQ.pop_front();

        for (int i = 0; i < 6; ++i) {
            const int nx = cur.x + kDirs[i][0];
            const int ny = cur.y + kDirs[i][1];
            const int nz = cur.z + kDirs[i][2];
            if (ny < 0 || ny >= kChunkSizeY) continue;

            Chunk* nbChunk = world.findChunk(floorDiv16(nx), floorDiv16(nz));
            if (!nbChunk) continue;
            const int nlx = floorMod16(nx);
            const int nlz = floorMod16(nz);

            const uint8_t nbVal = nbChunk->getSkyLight(nlx, ny, nlz);
            if (nbVal == 0) continue;

            const bool goingDownFromFullSky = (kDirs[i][1] == -1 && cur.oldVal == 15);
            if (nbVal < cur.oldVal || goingDownFromFullSky) {
                nbChunk->setSkyLight(nlx, ny, nlz, 0);
                touchVoxelChunks(nx, nz, outTouched);
                remQ.push_back({nx, ny, nz, nbVal});
            } else {
                addQ.push_back({nx, ny, nz});
            }
        }
    }

    steps = 0;
    while (!addQ.empty() && steps < kMaxWorldBfsSteps) {
        ++steps;
        const WorldNode cur = addQ.front();
        addQ.pop_front();

        const Chunk* curChunk = world.findChunk(floorDiv16(cur.x), floorDiv16(cur.z));
        if (!curChunk) continue;
        const int curVal = static_cast<int>(curChunk->getSkyLight(floorMod16(cur.x), cur.y, floorMod16(cur.z)));
        if (curVal <= 1) continue;

        for (int i = 0; i < 6; ++i) {
            const int nx = cur.x + kDirs[i][0];
            const int ny = cur.y + kDirs[i][1];
            const int nz = cur.z + kDirs[i][2];
            if (ny < 0 || ny >= kChunkSizeY) continue;

            Chunk* nbChunk = world.findChunk(floorDiv16(nx), floorDiv16(nz));
            if (!nbChunk) continue;
            const int nlx = floorMod16(nx);
            const int nlz = floorMod16(nz);

            const uint8_t nbBlk = nbChunk->getBlock(nlx, ny, nlz);
            if (isBlockOpaqueForLight(nbBlk)) continue;

            int nextVal = 0;
            if (kDirs[i][1] == -1 && curVal == 15 && nbBlk == BLK_AIR) {
                nextVal = 15;
            } else {
                nextVal = curVal - stepAttenuation(nbBlk);
            }

            if (nextVal > static_cast<int>(nbChunk->getSkyLight(nlx, ny, nlz))) {
                nbChunk->setSkyLight(nlx, ny, nlz, static_cast<uint8_t>(nextVal));
                touchVoxelChunks(nx, nz, outTouched);
                addQ.push_back({nx, ny, nz});
            }
        }
    }
}

void runWorldBlockBfs(
    World& world,
    std::deque<WorldRemoveNode>& remQ,
    std::deque<WorldNode>& addQ,
    std::unordered_set<int64_t>& outTouched
) {
    size_t steps = 0;
    while (!remQ.empty() && steps < kMaxWorldBfsSteps) {
        ++steps;
        const WorldRemoveNode cur = remQ.front();
        remQ.pop_front();

        for (int i = 0; i < 6; ++i) {
            const int nx = cur.x + kDirs[i][0];
            const int ny = cur.y + kDirs[i][1];
            const int nz = cur.z + kDirs[i][2];
            if (ny < 0 || ny >= kChunkSizeY) continue;

            Chunk* nbChunk = world.findChunk(floorDiv16(nx), floorDiv16(nz));
            if (!nbChunk) continue;
            const int nlx = floorMod16(nx);
            const int nlz = floorMod16(nz);

            const uint8_t nbVal = nbChunk->getBlockLight(nlx, ny, nlz);
            if (nbVal == 0) continue;

            const uint8_t nbEmit = BlockRegistry::lightEmission(nbChunk->getBlock(nlx, ny, nlz));
            if (nbVal < cur.oldVal && nbEmit == 0) {
                nbChunk->setBlockLight(nlx, ny, nlz, 0);
                touchVoxelChunks(nx, nz, outTouched);
                remQ.push_back({nx, ny, nz, nbVal});
            } else if (nbVal >= cur.oldVal || nbEmit > 0) {
                addQ.push_back({nx, ny, nz});
            }
        }
    }

    steps = 0;
    while (!addQ.empty() && steps < kMaxWorldBfsSteps) {
        ++steps;
        const WorldNode cur = addQ.front();
        addQ.pop_front();

        const Chunk* curChunk = world.findChunk(floorDiv16(cur.x), floorDiv16(cur.z));
        if (!curChunk) continue;
        const int curVal = static_cast<int>(curChunk->getBlockLight(floorMod16(cur.x), cur.y, floorMod16(cur.z)));
        if (curVal <= 1) continue;

        for (int i = 0; i < 6; ++i) {
            const int nx = cur.x + kDirs[i][0];
            const int ny = cur.y + kDirs[i][1];
            const int nz = cur.z + kDirs[i][2];
            if (ny < 0 || ny >= kChunkSizeY) continue;

            Chunk* nbChunk = world.findChunk(floorDiv16(nx), floorDiv16(nz));
            if (!nbChunk) continue;
            const int nlx = floorMod16(nx);
            const int nlz = floorMod16(nz);

            const uint8_t nbBlk = nbChunk->getBlock(nlx, ny, nlz);
            if (isBlockOpaqueForLight(nbBlk)) continue;

            const int nextVal = curVal - 1;
            if (nextVal > static_cast<int>(nbChunk->getBlockLight(nlx, ny, nlz))) {
                nbChunk->setBlockLight(nlx, ny, nlz, static_cast<uint8_t>(nextVal));
                touchVoxelChunks(nx, nz, outTouched);
                addQ.push_back({nx, ny, nz});
            }
        }
    }
}

} // namespace

void Lighting::computeChunkLocalLight(Chunk& chunk) {
    chunk.clearLight();

    std::vector<LocalNode> skyQ;
    std::vector<LocalNode> blkQ;
    skyQ.reserve(4096);
    blkQ.reserve(256);

    const int topY = std::min(chunk.maxNonAirY() + 1, kChunkSizeY - 1);

    // 1. Tembak cahaya langit menegak dari atas dunia ke bawah untuk setiap kolum (x, z)
    for (int lz = 0; lz < kChunkSizeZ; ++lz) {
        for (int lx = 0; lx < kChunkSizeX; ++lx) {
            int sun = 15;
            bool inDirectSky = true;

            for (int ly = kChunkSizeY - 1; ly >= 0; --ly) {
                const uint8_t blk = chunk.getBlock(lx, ly, lz);
                const uint8_t emit = BlockRegistry::lightEmission(blk);

                if (emit > 0) {
                    chunk.setBlockLight(lx, ly, lz, emit);
                    blkQ.push_back({
                        static_cast<uint8_t>(lx),
                        static_cast<uint8_t>(ly),
                        static_cast<uint8_t>(lz)
                    });
                }

                if (inDirectSky) {
                    if (isBlockOpaqueForLight(blk)) {
                        inDirectSky = false;
                        sun = 0;
                        chunk.setSkyLight(lx, ly, lz, 0);
                    } else {
                        if (blk == BLK_WATER) {
                            sun = std::max(0, sun - 2);
                        } else if (blk == BLK_LEAVES) {
                            sun = std::max(0, sun - 1);
                        }
                        chunk.setSkyLight(lx, ly, lz, static_cast<uint8_t>(sun));
                    }
                }
            }
        }
    }

    // 1b. Masukkan hanya sempadan langit yang bersebelahan sel lebih gelap (jauh lebih ringan di ARMv7)
    for (int ly = topY; ly >= 0; --ly) {
        for (int lz = 0; lz < kChunkSizeZ; ++lz) {
            for (int lx = 0; lx < kChunkSizeX; ++lx) {
                const uint8_t s = chunk.getSkyLight(lx, ly, lz);
                if (s <= 1) continue;
                bool borderDark = false;
                if (lx > 0 && !isBlockOpaqueForLight(chunk.getBlock(lx - 1, ly, lz)) &&
                    chunk.getSkyLight(lx - 1, ly, lz) + 1 < s) borderDark = true;
                else if (lx + 1 < kChunkSizeX && !isBlockOpaqueForLight(chunk.getBlock(lx + 1, ly, lz)) &&
                    chunk.getSkyLight(lx + 1, ly, lz) + 1 < s) borderDark = true;
                else if (lz > 0 && !isBlockOpaqueForLight(chunk.getBlock(lx, ly, lz - 1)) &&
                    chunk.getSkyLight(lx, ly, lz - 1) + 1 < s) borderDark = true;
                else if (lz + 1 < kChunkSizeZ && !isBlockOpaqueForLight(chunk.getBlock(lx, ly, lz + 1)) &&
                    chunk.getSkyLight(lx, ly, lz + 1) + 1 < s) borderDark = true;
                else if (ly > 0 && !isBlockOpaqueForLight(chunk.getBlock(lx, ly - 1, lz)) &&
                    chunk.getSkyLight(lx, ly - 1, lz) + 1 < s) borderDark = true;
                if (borderDark) {
                    skyQ.push_back({
                        static_cast<uint8_t>(lx),
                        static_cast<uint8_t>(ly),
                        static_cast<uint8_t>(lz)
                    });
                }
            }
        }
    }

    // 2. Sebarkan cahaya langit ke tepi (bawah pokok, pintu pondok & pintu gua)
    size_t head = 0;
    while (head < skyQ.size()) {
        const LocalNode cur = skyQ[head++];
        const int curVal = static_cast<int>(chunk.getSkyLight(cur.x, cur.y, cur.z));
        if (curVal <= 1) continue;

        for (int i = 0; i < 6; ++i) {
            const int nx = static_cast<int>(cur.x) + kDirs[i][0];
            const int ny = static_cast<int>(cur.y) + kDirs[i][1];
            const int nz = static_cast<int>(cur.z) + kDirs[i][2];
            if (nx < 0 || nx >= kChunkSizeX ||
                ny < 0 || ny >= kChunkSizeY ||
                nz < 0 || nz >= kChunkSizeZ) {
                continue;
            }
            const uint8_t nbBlk = chunk.getBlock(nx, ny, nz);
            if (isBlockOpaqueForLight(nbBlk)) continue;

            const int nextVal = curVal - stepAttenuation(nbBlk);
            if (nextVal > static_cast<int>(chunk.getSkyLight(nx, ny, nz))) {
                chunk.setSkyLight(nx, ny, nz, static_cast<uint8_t>(nextVal));
                skyQ.push_back({
                    static_cast<uint8_t>(nx),
                    static_cast<uint8_t>(ny),
                    static_cast<uint8_t>(nz)
                });
            }
        }
    }

    // 3. Sebarkan cahaya blok (obor / glowstone) setempat dalam chunk
    head = 0;
    while (head < blkQ.size()) {
        const LocalNode cur = blkQ[head++];
        const int curVal = static_cast<int>(chunk.getBlockLight(cur.x, cur.y, cur.z));
        if (curVal <= 1) continue;

        for (int i = 0; i < 6; ++i) {
            const int nx = static_cast<int>(cur.x) + kDirs[i][0];
            const int ny = static_cast<int>(cur.y) + kDirs[i][1];
            const int nz = static_cast<int>(cur.z) + kDirs[i][2];
            if (nx < 0 || nx >= kChunkSizeX ||
                ny < 0 || ny >= kChunkSizeY ||
                nz < 0 || nz >= kChunkSizeZ) {
                continue;
            }
            const uint8_t nbBlk = chunk.getBlock(nx, ny, nz);
            if (isBlockOpaqueForLight(nbBlk)) continue;

            const int nextVal = curVal - 1;
            if (nextVal > static_cast<int>(chunk.getBlockLight(nx, ny, nz))) {
                chunk.setBlockLight(nx, ny, nz, static_cast<uint8_t>(nextVal));
                blkQ.push_back({
                    static_cast<uint8_t>(nx),
                    static_cast<uint8_t>(ny),
                    static_cast<uint8_t>(nz)
                });
            }
        }
    }

    chunk.clearLightDirty();
}

void Lighting::propagateBordersForNewChunk(
    World& world,
    Chunk& chunk,
    std::unordered_set<int64_t>& outTouchedChunkKeys
) {
    const int ox = chunk.worldOriginX();
    const int oz = chunk.worldOriginZ();
    const int maxY = std::min(chunk.maxNonAirY() + 2, kChunkSizeY - 1);

    std::deque<WorldNode> skyAddQ;
    std::deque<WorldNode> blkAddQ;
    std::deque<WorldRemoveNode> emptyRem;

    auto checkEdgePair = [&](int wxA, int wy, int wzA, int wxB, int wzB, const Chunk& chA, const Chunk& chB) {
        const int lxA = floorMod16(wxA);
        const int lzA = floorMod16(wzA);
        const int lxB = floorMod16(wxB);
        const int lzB = floorMod16(wzB);

        const uint8_t blkA = chA.getBlock(lxA, wy, lzA);
        const uint8_t blkB = chB.getBlock(lxB, wy, lzB);
        const bool transpA = !isBlockOpaqueForLight(blkA);
        const bool transpB = !isBlockOpaqueForLight(blkB);

        const int skyA = static_cast<int>(chA.getSkyLight(lxA, wy, lzA));
        const int skyB = static_cast<int>(chB.getSkyLight(lxB, wy, lzB));
        if (transpB && skyA > skyB + stepAttenuation(blkB)) {
            skyAddQ.push_back({wxA, wy, wzA});
        } else if (transpA && skyB > skyA + stepAttenuation(blkA)) {
            skyAddQ.push_back({wxB, wy, wzB});
        }

        const int blA = static_cast<int>(chA.getBlockLight(lxA, wy, lzA));
        const int blB = static_cast<int>(chB.getBlockLight(lxB, wy, lzB));
        if (transpB && blA > blB + 1) {
            blkAddQ.push_back({wxA, wy, wzA});
        } else if (transpA && blB > blA + 1) {
            blkAddQ.push_back({wxB, wy, wzB});
        }
    };

    if (const Chunk* negX = world.findChunk(chunk.cx() - 1, chunk.cz())) {
        for (int y = 0; y <= maxY; ++y)
            for (int lz = 0; lz < kChunkSizeZ; ++lz)
                checkEdgePair(ox, y, oz + lz, ox - 1, oz + lz, chunk, *negX);
    }
    if (const Chunk* posX = world.findChunk(chunk.cx() + 1, chunk.cz())) {
        for (int y = 0; y <= maxY; ++y)
            for (int lz = 0; lz < kChunkSizeZ; ++lz)
                checkEdgePair(ox + 15, y, oz + lz, ox + 16, oz + lz, chunk, *posX);
    }
    if (const Chunk* negZ = world.findChunk(chunk.cx(), chunk.cz() - 1)) {
        for (int y = 0; y <= maxY; ++y)
            for (int lx = 0; lx < kChunkSizeX; ++lx)
                checkEdgePair(ox + lx, y, oz, ox + lx, oz - 1, chunk, *negZ);
    }
    if (const Chunk* posZ = world.findChunk(chunk.cx(), chunk.cz() + 1)) {
        for (int y = 0; y <= maxY; ++y)
            for (int lx = 0; lx < kChunkSizeX; ++lx)
                checkEdgePair(ox + lx, y, oz + 15, ox + lx, oz + 16, chunk, *posZ);
    }

    if (!skyAddQ.empty()) {
        runWorldSkyBfs(world, emptyRem, skyAddQ, outTouchedChunkKeys);
    }
    emptyRem.clear();
    if (!blkAddQ.empty()) {
        runWorldBlockBfs(world, emptyRem, blkAddQ, outTouchedChunkKeys);
    }
}

void Lighting::updateLightAtBlock(
    World& world,
    int wx, int wy, int wz,
    uint8_t oldBlockId,
    uint8_t newBlockId,
    std::unordered_set<int64_t>& outTouchedChunkKeys
) {
    if (wy < 0 || wy >= kChunkSizeY) return;

    Chunk* chunk = world.findChunk(floorDiv16(wx), floorDiv16(wz));
    if (!chunk) return;
    const int lx = floorMod16(wx);
    const int lz = floorMod16(wz);

    touchVoxelChunks(wx, wz, outTouchedChunkKeys);

    // 1. Kemas kini kolum cahaya langit & baris gilir BFS
    std::deque<WorldRemoveNode> skyRemQ;
    std::deque<WorldNode> skyAddQ;

    const bool oldOpaque = isBlockOpaqueForLight(oldBlockId);
    const bool newOpaque = isBlockOpaqueForLight(newBlockId);

    if (newOpaque && !oldOpaque) {
        const uint8_t oldSky = chunk->getSkyLight(lx, wy, lz);
        if (oldSky > 0) {
            chunk->setSkyLight(lx, wy, lz, 0);
            skyRemQ.push_back({wx, wy, wz, oldSky});
        }
    } else if (!newOpaque && oldOpaque) {
        // Tarik cahaya dari atas dahulu jika berada di bawah langit terbuka
        const uint8_t aboveSky = (wy + 1 < kChunkSizeY) ? chunk->getSkyLight(lx, wy + 1, lz) : 15;
        if (aboveSky == 15 && newBlockId == BLK_AIR) {
            chunk->setSkyLight(lx, wy, lz, 15);
            skyAddQ.push_back({wx, wy, wz});
            // Teruskan sinar matahari terus ke bawah sehingga blok legap seterusnya
            for (int y = wy - 1; y >= 0; --y) {
                const uint8_t b = chunk->getBlock(lx, y, lz);
                if (isBlockOpaqueForLight(b)) break;
                if (b == BLK_AIR) {
                    chunk->setSkyLight(lx, y, lz, 15);
                    skyAddQ.push_back({wx, y, wz});
                } else {
                    const int reduced = std::max(0, 15 - stepAttenuation(b));
                    if (reduced > static_cast<int>(chunk->getSkyLight(lx, y, lz))) {
                        chunk->setSkyLight(lx, y, lz, static_cast<uint8_t>(reduced));
                        skyAddQ.push_back({wx, y, wz});
                    }
                    break;
                }
            }
        }
        // Tarik cahaya langit daripada 6 jiran
        for (int i = 0; i < 6; ++i) {
            const int nx = wx + kDirs[i][0];
            const int ny = wy + kDirs[i][1];
            const int nz = wz + kDirs[i][2];
            if (ny < 0 || ny >= kChunkSizeY) continue;
            if (const Chunk* nbCh = world.findChunk(floorDiv16(nx), floorDiv16(nz))) {
                if (nbCh->getSkyLight(floorMod16(nx), ny, floorMod16(nz)) > 0) {
                    skyAddQ.push_back({nx, ny, nz});
                }
            }
        }
    } else if (!newOpaque && !oldOpaque &&
               BlockRegistry::lightAttenuation(oldBlockId) != BlockRegistry::lightAttenuation(newBlockId)) {
        const uint8_t oldSky = chunk->getSkyLight(lx, wy, lz);
        if (oldSky > 0) {
            chunk->setSkyLight(lx, wy, lz, 0);
            skyRemQ.push_back({wx, wy, wz, oldSky});
        }
        for (int i = 0; i < 6; ++i) {
            const int nx = wx + kDirs[i][0];
            const int ny = wy + kDirs[i][1];
            const int nz = wz + kDirs[i][2];
            if (ny >= 0 && ny < kChunkSizeY) {
                skyAddQ.push_back({nx, ny, nz});
            }
        }
    }

    if (!skyRemQ.empty() || !skyAddQ.empty()) {
        runWorldSkyBfs(world, skyRemQ, skyAddQ, outTouchedChunkKeys);
    }

    // 2. Kemas kini cahaya blok (obor / glowstone)
    std::deque<WorldRemoveNode> blkRemQ;
    std::deque<WorldNode> blkAddQ;

    const uint8_t oldEmit = BlockRegistry::lightEmission(oldBlockId);
    const uint8_t newEmit = BlockRegistry::lightEmission(newBlockId);
    const uint8_t prevBlockLight = chunk->getBlockLight(lx, wy, lz);

    if (newEmit > 0) {
        if (prevBlockLight > newEmit) {
            chunk->setBlockLight(lx, wy, lz, 0);
            blkRemQ.push_back({wx, wy, wz, prevBlockLight});
        }
        chunk->setBlockLight(lx, wy, lz, newEmit);
        blkAddQ.push_back({wx, wy, wz});
    } else {
        if (oldEmit > 0 || (newOpaque && prevBlockLight > 0)) {
            chunk->setBlockLight(lx, wy, lz, 0);
            blkRemQ.push_back({wx, wy, wz, std::max(prevBlockLight, oldEmit)});
        }
        if (!newOpaque) {
            for (int i = 0; i < 6; ++i) {
                const int nx = wx + kDirs[i][0];
                const int ny = wy + kDirs[i][1];
                const int nz = wz + kDirs[i][2];
                if (ny < 0 || ny >= kChunkSizeY) continue;
                if (const Chunk* nbCh = world.findChunk(floorDiv16(nx), floorDiv16(nz))) {
                    if (nbCh->getBlockLight(floorMod16(nx), ny, floorMod16(nz)) > 0) {
                        blkAddQ.push_back({nx, ny, nz});
                    }
                }
            }
        }
    }

    if (!blkRemQ.empty() || !blkAddQ.empty()) {
        runWorldBlockBfs(world, blkRemQ, blkAddQ, outTouchedChunkKeys);
    }
}

} // namespace km
