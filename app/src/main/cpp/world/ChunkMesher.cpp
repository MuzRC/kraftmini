#include "world/ChunkMesher.h"
#include "world/BlockRegistry.h"

#include <algorithm>

namespace km {

namespace {

inline uint16_t normU16(float value) {
    const float clamped = std::clamp(value, 0.0f, 1.0f);
    return static_cast<uint16_t>(clamped * 65535.0f + 0.5f);
}

inline uint8_t sampleBlock(
    const Chunk& chunk,
    const ChunkNeighbors& nb,
    int x, int y, int z
) {
    if (y < 0 || y >= kChunkSizeY) {
        return BLK_AIR;
    }
    if (x < 0) {
        return nb.negX ? nb.negX->getBlock(x + kChunkSizeX, y, z) : BLK_AIR;
    }
    if (x >= kChunkSizeX) {
        return nb.posX ? nb.posX->getBlock(x - kChunkSizeX, y, z) : BLK_AIR;
    }
    if (z < 0) {
        return nb.negZ ? nb.negZ->getBlock(x, y, z + kChunkSizeZ) : BLK_AIR;
    }
    if (z >= kChunkSizeZ) {
        return nb.posZ ? nb.posZ->getBlock(x, y, z - kChunkSizeZ) : BLK_AIR;
    }
    return chunk.getBlock(x, y, z);
}

void pushQuad(
    std::vector<ChunkVertex>& out,
    uint8_t x, uint8_t y, uint8_t z,
    int faceDir,
    uint8_t tileIdx
) {
    constexpr float kGrid = 16.0f;
    constexpr float kPad = 0.0012f; // Elak garisan bocor tekstur pada GPU Mali lama
    const int tx = tileIdx & 15;
    const int ty = tileIdx >> 4;

    const uint16_t u0 = normU16((static_cast<float>(tx) / kGrid) + kPad);
    const uint16_t u1 = normU16((static_cast<float>(tx + 1) / kGrid) - kPad);
    const uint16_t v0 = normU16((static_cast<float>(ty) / kGrid) + kPad);
    const uint16_t v1 = normU16((static_cast<float>(ty + 1) / kGrid) - kPad);

    const uint8_t x1 = static_cast<uint8_t>(x + 1);
    const uint8_t y1 = static_cast<uint8_t>(y + 1);
    const uint8_t z1 = static_cast<uint8_t>(z + 1);

    ChunkVertex vBL{}, vBR{}, vTR{}, vTL{};
    uint8_t s = 255;

    switch (faceDir) {
        case FACE_POS_Y: // Atas (+Y)
            s = 255;
            vBL = {x,  y1, z1, s, u0, v1};
            vBR = {x1, y1, z1, s, u1, v1};
            vTR = {x1, y1, z,  s, u1, v0};
            vTL = {x,  y1, z,  s, u0, v0};
            break;
        case FACE_NEG_Y: // Bawah (-Y)
            s = 142;
            vBL = {x,  y, z,  s, u0, v1};
            vBR = {x1, y, z,  s, u1, v1};
            vTR = {x1, y, z1, s, u1, v0};
            vTL = {x,  y, z1, s, u0, v0};
            break;
        case FACE_POS_Z: // Depan (+Z)
            s = 214;
            vBL = {x,  y,  z1, s, u0, v1};
            vBR = {x1, y,  z1, s, u1, v1};
            vTR = {x1, y1, z1, s, u1, v0};
            vTL = {x,  y1, z1, s, u0, v0};
            break;
        case FACE_NEG_Z: // Belakang (-Z)
            s = 204;
            vBL = {x1, y,  z, s, u0, v1};
            vBR = {x,  y,  z, s, u1, v1};
            vTR = {x,  y1, z, s, u1, v0};
            vTL = {x1, y1, z, s, u0, v0};
            break;
        case FACE_POS_X: // Kanan (+X)
            s = 186;
            vBL = {x1, y,  z1, s, u0, v1};
            vBR = {x1, y,  z,  s, u1, v1};
            vTR = {x1, y1, z,  s, u1, v0};
            vTL = {x1, y1, z1, s, u0, v0};
            break;
        case FACE_NEG_X: // Kiri (-X)
        default:
            s = 176;
            vBL = {x, y,  z,  s, u0, v1};
            vBR = {x, y,  z1, s, u1, v1};
            vTR = {x, y1, z1, s, u1, v0};
            vTL = {x, y1, z,  s, u0, v0};
            break;
    }

    out.push_back(vBL);
    out.push_back(vBR);
    out.push_back(vTR);
    out.push_back(vTL);
}

} // namespace

void ChunkMesher::buildMesh(
    const Chunk& chunk,
    const ChunkNeighbors& neighbors,
    ChunkMeshData& outMesh
) {
    outMesh.chunkKey = chunk.key();
    outMesh.cx = chunk.cx();
    outMesh.cz = chunk.cz();
    outMesh.maxY = std::min(chunk.maxNonAirY() + 1, kChunkSizeY);
    outMesh.opaqueVerts.clear();
    outMesh.transVerts.clear();

    const int maxY = std::min(chunk.maxNonAirY(), kChunkSizeY - 1);
    if (maxY < 0) {
        return;
    }

    outMesh.opaqueVerts.reserve(4096);
    outMesh.transVerts.reserve(512);

    static constexpr int kDirs[6][3] = {
        { 0,  1,  0}, // FACE_POS_Y
        { 0, -1,  0}, // FACE_NEG_Y
        { 0,  0,  1}, // FACE_POS_Z
        { 0,  0, -1}, // FACE_NEG_Z
        { 1,  0,  0}, // FACE_POS_X
        {-1,  0,  0}  // FACE_NEG_X
    };

    for (int y = 0; y <= maxY; ++y) {
        for (int z = 0; z < kChunkSizeZ; ++z) {
            for (int x = 0; x < kChunkSizeX; ++x) {
                const uint8_t blk = chunk.getBlock(x, y, z);
                if (blk == BLK_AIR) {
                    continue;
                }

                const BlockDef& def = BlockRegistry::get(blk);
                auto& target = def.translucent ? outMesh.transVerts : outMesh.opaqueVerts;

                for (int f = 0; f < 6; ++f) {
                    const int nx = x + kDirs[f][0];
                    const int ny = y + kDirs[f][1];
                    const int nz = z + kDirs[f][2];

                    // Jangan lukis dasar dunia di bawah y=0
                    if (ny < 0) {
                        continue;
                    }

                    const uint8_t nbBlk = sampleBlock(chunk, neighbors, nx, ny, nz);
                    bool visible = false;

                    if (def.translucent) {
                        // Air hanya papar permukaan bertemu udara atau blok lutsinar lain (bukan air)
                        visible = (nbBlk == BLK_AIR) ||
                                  (nbBlk != blk && BlockRegistry::isTransparent(nbBlk));
                    } else if (def.transparent) {
                        // Kaca & daun: sembunyi muka dalaman antara kaca sama jenis,
                        // tapi kekalkan dedaunan lebat untuk daun
                        if (blk == BLK_GLASS) {
                            visible = (nbBlk != BLK_GLASS) && BlockRegistry::isTransparent(nbBlk);
                        } else {
                            visible = BlockRegistry::isTransparent(nbBlk);
                        }
                    } else {
                        // Blok legap biasa: lukis hanya jika jiran lutsinar / udara
                        visible = BlockRegistry::isTransparent(nbBlk);
                    }

                    if (visible) {
                        pushQuad(
                            target,
                            static_cast<uint8_t>(x),
                            static_cast<uint8_t>(y),
                            static_cast<uint8_t>(z),
                            f,
                            BlockRegistry::tileForFace(blk, f)
                        );
                    }
                }
            }
        }
    }
}

} // namespace km
