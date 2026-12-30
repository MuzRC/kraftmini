#pragma once

#include "world/ChunkMesher.h"

#include <GLES2/gl2.h>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace km {

struct RenderStats {
    int uploadedChunks = 0;
    int drawnChunks = 0;
    int drawnQuads = 0;
};

struct TargetSelection {
    bool active = false;
    int bx = 0;
    int by = 0;
    int bz = 0;
};

class GlRenderer {
public:
    GlRenderer() = default;
    ~GlRenderer();

    GlRenderer(const GlRenderer&) = delete;
    GlRenderer& operator=(const GlRenderer&) = delete;

    bool init();
    void resize(int width, int height);
    bool uploadTextureAtlas(const uint8_t* rgbaPixels, int width, int height);
    void setFogRange(float fogNear, float fogFar);

    void uploadChunkMesh(const ChunkMeshData& meshData);
    void removeChunkMesh(int64_t chunkKey);
    void clearChunkMeshes();

    void render(
        const float viewProj[16],
        float camX, float camY, float camZ,
        const TargetSelection& selection
    );
    void shutdown();

    const std::string& gpuInfo() const { return gpuInfo_; }
    RenderStats lastStats() const { return lastStats_; }

private:
    struct ChunkGpuEntry {
        int cx = 0;
        int cz = 0;
        int maxY = kChunkSizeY;
        GLuint opaqueVbo = 0;
        int opaqueQuads = 0;
        GLuint transVbo = 0;
        int transQuads = 0;
    };

    struct FrustumPlane {
        float a, b, c, d;
    };

    GLuint compileShader(GLenum type, const char* source);
    GLuint linkProgram(const char* vertSrc, const char* fragSrc);
    void createFallbackAtlas();
    void createSharedQuadIbo();
    void createSelectionBoxVbo();
    void drawQuadBuffer(GLuint vbo, int quadCount) const;
    void drawSelectionBox(const float viewProj[16], const TargetSelection& sel) const;

    static void extractFrustumPlanes(const float vp[16], FrustumPlane planes[6]);
    static bool isChunkVisible(const FrustumPlane planes[6], int cx, int cz, int maxY);

    // Shader terrain bertekstur
    GLuint program_ = 0;
    GLuint sharedIbo_ = 0;
    GLuint atlasTex_ = 0;
    GLint attrLocalPos_ = -1;
    GLint attrShade_ = -1;
    GLint attrUv_ = -1;
    GLint uniVp_ = -1;
    GLint uniChunkOrigin_ = -1;
    GLint uniCamPos_ = -1;
    GLint uniFogColor_ = -1;
    GLint uniFogRange_ = -1;
    GLint uniAtlas_ = -1;

    // Shader kotak bingkai sasaran blok (GL_LINES)
    GLuint lineProgram_ = 0;
    GLuint lineVbo_ = 0;
    GLint lineAttrPos_ = -1;
    GLint lineUniVp_ = -1;
    GLint lineUniBoxMin_ = -1;
    GLint lineUniColor_ = -1;

    std::unordered_map<int64_t, ChunkGpuEntry> chunkMeshes_;
    std::vector<const ChunkGpuEntry*> visibleScratch_;
    RenderStats lastStats_{};

    float fogNear_ = 34.0f;
    float fogFar_ = 62.0f;
    int viewportW_ = 1;
    int viewportH_ = 1;
    std::string gpuInfo_ = "GLES2 belum sedia";
};

} // namespace km
