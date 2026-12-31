#pragma once

#include "render/MobRenderer.h"
#include "render/SkyRenderer.h"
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
        const float rotOnlyVp[16],
        float camX, float camY, float camZ,
        float timeOfDay,
        float elapsedSec,
        const TargetSelection& selection,
        const std::vector<MobEntity>& mobs,
        const std::vector<PrimedTnt>& tnts,
        const PlayerRenderState& player,
        bool underwater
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
        std::vector<TorchPos> torches;
        std::vector<TorchPos> lanterns;
    };

    struct FrustumPlane {
        float a, b, c, d;
    };

    struct ItemVertex {
        float x, y, z;
        float r, g, b;
        float u, v;
    };

    GLuint compileShader(GLenum type, const char* source);
    GLuint linkProgram(const char* vertSrc, const char* fragSrc);
    void createFallbackAtlas();
    void createSharedQuadIbo();
    void createSelectionBoxVbo();
    void createTorchVbo();
    void createLanternVbo();
    void drawQuadBuffer(GLuint vbo, int quadCount) const;
    void drawTorches(const float viewProj[16], float elapsedSec) const;
    void drawLanterns(const float viewProj[16]) const;
    void drawSelectionBox(const float viewProj[16], const TargetSelection& sel, float skyBrightness) const;
    void drawHeldItemPass(
        const float viewProj[16],
        const PlayerRenderState& player,
        float elapsedSec
    );
    void drawFirstPersonOverlay(
        const PlayerRenderState& player,
        float elapsedSec
    );
    void flushItemBatch(const float vp[16], bool useAtlasTexture, bool enableBlend) const;

    static void extractFrustumPlanes(const float vp[16], FrustumPlane planes[6]);
    static bool isChunkVisible(const FrustumPlane planes[6], int cx, int cz, int maxY);

    SkyRenderer sky_;
    MobRenderer mobRenderer_;

    // Shader terrain bertekstur & bercahaya (12-bait ChunkVertex)
    GLuint program_ = 0;
    GLuint sharedIbo_ = 0;
    GLuint atlasTex_ = 0;
    GLint attrLocalPos_ = -1;
    GLint attrShade_ = -1;
    GLint attrSkyLight_ = -1;
    GLint attrBlockLight_ = -1;
    GLint attrUv_ = -1;
    GLint uniVp_ = -1;
    GLint uniChunkOrigin_ = -1;
    GLint uniCamPos_ = -1;
    GLint uniFogColor_ = -1;
    GLint uniFogRange_ = -1;
    GLint uniSkyBrightness_ = -1;
    GLint uniSkyTint_ = -1;
    GLint uniBlockTint_ = -1;
    GLint uniAtlas_ = -1;

    // Shader model obor 3D (batang kayu + api berkelip)
    GLuint torchProgram_ = 0;
    GLuint torchVbo_ = 0;
    int torchVertCount_ = 0;
    GLuint lanternVbo_ = 0;
    int lanternVertCount_ = 0;
    GLint torchAttrPos_ = -1;
    GLint torchAttrColor_ = -1;
    GLint torchUniVp_ = -1;
    GLint torchUniOffset_ = -1;
    GLint torchUniFlicker_ = -1;

    // Shader kotak bingkai sasaran blok (GL_LINES)
    GLuint lineProgram_ = 0;
    GLuint lineVbo_ = 0;
    GLint lineAttrPos_ = -1;
    GLint lineUniVp_ = -1;
    GLint lineUniBoxMin_ = -1;
    GLint lineUniColor_ = -1;

    // Shader tangan & blok dipegang (First-Person & Third-Person)
    GLuint itemProgram_ = 0;
    GLuint itemVbo_ = 0;
    GLint itemAttrPos_ = -1;
    GLint itemAttrColor_ = -1;
    GLint itemAttrUv_ = -1;
    GLint itemUniVp_ = -1;
    GLint itemUniAtlas_ = -1;
    GLint itemUniUseTex_ = -1;
    std::vector<ItemVertex> itemVerts_;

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
