#include "storage/ChunkStorage.h"
#include "core/AndroidLog.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#include <vector>
#include <zlib.h>

namespace km {

namespace {

constexpr uint32_t kChunkMagic = 0x31434D4Bu; // "KMC1" (little-endian)
constexpr uint32_t kChunkFormatVersion = 1u;

struct ChunkFileHeader {
    uint32_t magic;
    uint32_t version;
    int32_t cx;
    int32_t cz;
    uint32_t rawSize;
    uint32_t compressedSize;
};

static_assert(sizeof(ChunkFileHeader) == 24, "Saiz header KMC1 mesti 24 bait");

} // namespace

ChunkStorage::ChunkStorage(const std::string& chunksDir) {
    setDirectory(chunksDir);
}

void ChunkStorage::setDirectory(const std::string& chunksDir) {
    std::lock_guard<std::mutex> lock(ioMutex_);
    chunksDir_ = chunksDir;
    while (!chunksDir_.empty() && chunksDir_.back() == '/') {
        chunksDir_.pop_back();
    }
    if (!chunksDir_.empty()) {
        ensureDirExists(chunksDir_);
    }
}

bool ChunkStorage::isEnabled() const {
    std::lock_guard<std::mutex> lock(ioMutex_);
    return !chunksDir_.empty();
}

bool ChunkStorage::ensureDirExists(const std::string& path) {
    if (path.empty()) return false;
    struct stat st{};
    if (::stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) {
        return true;
    }

    // Cipta folder induk secara berperingkat (mkdir -p)
    std::string partial;
    partial.reserve(path.size());
    for (size_t i = 0; i < path.size(); ++i) {
        partial.push_back(path[i]);
        if (path[i] == '/' && partial.size() > 1) {
            ::mkdir(partial.c_str(), 0755);
        }
    }
    if (::mkdir(path.c_str(), 0755) == 0) {
        return true;
    }
    return errno == EEXIST;
}

std::string ChunkStorage::chunkPathLocked(int cx, int cz) const {
    char nameBuf[64];
    std::snprintf(nameBuf, sizeof(nameBuf), "/c_%d_%d.kmc", cx, cz);
    return chunksDir_ + nameBuf;
}

bool ChunkStorage::saveChunk(const Chunk& chunk) {
    std::lock_guard<std::mutex> lock(ioMutex_);
    if (chunksDir_.empty()) {
        return false;
    }
    ensureDirExists(chunksDir_);

    const uLong rawLen = static_cast<uLong>(kChunkVolume);
    uLongf compBound = compressBound(rawLen);
    std::vector<uint8_t> compressed(compBound);

    const int zres = compress2(
        compressed.data(),
        &compBound,
        chunk.rawData(),
        rawLen,
        Z_BEST_SPEED
    );
    if (zres != Z_OK) {
        KM_LOGE("zlib compress2 gagal (%d) bagi chunk (%d, %d)", zres, chunk.cx(), chunk.cz());
        return false;
    }

    ChunkFileHeader hdr{};
    hdr.magic = kChunkMagic;
    hdr.version = kChunkFormatVersion;
    hdr.cx = static_cast<int32_t>(chunk.cx());
    hdr.cz = static_cast<int32_t>(chunk.cz());
    hdr.rawSize = static_cast<uint32_t>(kChunkVolume);
    hdr.compressedSize = static_cast<uint32_t>(compBound);

    const std::string finalPath = chunkPathLocked(chunk.cx(), chunk.cz());
    const std::string tmpPath = finalPath + ".tmp";

    FILE* fp = std::fopen(tmpPath.c_str(), "wb");
    if (!fp) {
        KM_LOGE("Gagal buka fail sementara chunk: %s", tmpPath.c_str());
        return false;
    }

    bool ok = (std::fwrite(&hdr, sizeof(hdr), 1, fp) == 1);
    if (ok && compBound > 0) {
        ok = (std::fwrite(compressed.data(), 1, static_cast<size_t>(compBound), fp) ==
              static_cast<size_t>(compBound));
    }
    if (ok) {
        ok = (std::fflush(fp) == 0);
    }
    std::fclose(fp);

    if (!ok) {
        std::remove(tmpPath.c_str());
        return false;
    }

    if (std::rename(tmpPath.c_str(), finalPath.c_str()) != 0) {
        std::remove(tmpPath.c_str());
        KM_LOGE("Gagal tukar nama atomik chunk: %s", finalPath.c_str());
        return false;
    }
    return true;
}

bool ChunkStorage::loadChunk(Chunk& chunk) {
    std::lock_guard<std::mutex> lock(ioMutex_);
    if (chunksDir_.empty()) {
        return false;
    }

    const std::string path = chunkPathLocked(chunk.cx(), chunk.cz());
    FILE* fp = std::fopen(path.c_str(), "rb");
    if (!fp) {
        return false;
    }

    ChunkFileHeader hdr{};
    const bool hdrRead = (std::fread(&hdr, sizeof(hdr), 1, fp) == 1);
    if (!hdrRead ||
        hdr.magic != kChunkMagic ||
        hdr.version != kChunkFormatVersion ||
        hdr.cx != static_cast<int32_t>(chunk.cx()) ||
        hdr.cz != static_cast<int32_t>(chunk.cz()) ||
        hdr.rawSize != static_cast<uint32_t>(kChunkVolume) ||
        hdr.compressedSize == 0u ||
        hdr.compressedSize > static_cast<uint32_t>(kChunkVolume * 2)) {
        std::fclose(fp);
        KM_LOGW("Header fail chunk rosak/tidak sah: %s", path.c_str());
        return false;
    }

    std::vector<uint8_t> compressed(hdr.compressedSize);
    const size_t got = std::fread(compressed.data(), 1, hdr.compressedSize, fp);
    std::fclose(fp);
    if (got != hdr.compressedSize) {
        KM_LOGW("Saiz data mampat chunk tidak lengkap: %s", path.c_str());
        return false;
    }

    std::vector<uint8_t> raw(kChunkVolume);
    uLongf destLen = static_cast<uLongf>(kChunkVolume);
    const int zres = uncompress(
        raw.data(),
        &destLen,
        compressed.data(),
        static_cast<uLong>(hdr.compressedSize)
    );
    if (zres != Z_OK || destLen != static_cast<uLongf>(kChunkVolume)) {
        KM_LOGW("zlib uncompress gagal (%d) bagi %s", zres, path.c_str());
        return false;
    }

    return chunk.loadRawBlocks(raw.data(), raw.size());
}

} // namespace km
