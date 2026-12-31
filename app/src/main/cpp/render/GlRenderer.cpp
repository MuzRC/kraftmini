#include "render/GlRenderer.h"
#include "core/AndroidLog.h"
#include "world/BlockRegistry.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace km {

namespace {

constexpr int kMaxQuadsPerBatch = 8000;

// Elak pow(0.0, ...) kerana sesetengah driver GLES2 Mali-400 tidak menentu pada x=0
const char* kVertexShaderSrc = R"(
attribute vec3 aLocalPos;
attribute float aShade;
attribute float aSkyLight;
attribute float aBlockLight;
attribute vec2 aUv;

uniform mat4 uVp;
uniform vec3 uChunkOrigin;
uniform vec3 uCamPos;
uniform float uSkyBrightness;
uniform vec3 uSkyTint;
uniform vec3 uBlockTint;

varying vec2 vUv;
varying vec3 vLightColor;
varying float vDist;

void main() {
    vec3 worldPos = aLocalPos + uChunkOrigin;
    vUv = aUv;
    vec3 d = worldPos - uCamPos;
    vDist = length(d.xz);

    float s = clamp(aSkyLight, 0.0, 1.0);
    float skyVal = mix(s * s, s, 0.45) * uSkyBrightness;
    float b = clamp(aBlockLight, 0.0, 1.0);
    float blkVal = mix(b * b, b, 0.55);

    vec3 combined = max(uSkyTint * skyVal, uBlockTint * blkVal);
    combined = max(combined, vec3(0.05, 0.055, 0.075));

    vLightColor = combined * aShade;
    gl_Position = uVp * vec4(worldPos, 1.0);
}
)";

const char* kFragmentShaderSrc = R"(
precision mediump float;

uniform sampler2D uAtlas;
uniform vec3 uFogColor;
uniform vec2 uFogRange;

varying vec2 vUv;
varying vec3 vLightColor;
varying float vDist;

void main() {
    vec4 tex = texture2D(uAtlas, vUv);
    if (tex.a < 0.25) {
        discard;
    }
    vec3 lit = tex.rgb * vLightColor;
    float fogFactor = clamp((vDist - uFogRange.x) / max(uFogRange.y - uFogRange.x, 1.0), 0.0, 1.0);
    vec3 finalRgb = mix(lit, uFogColor, fogFactor);
    gl_FragColor = vec4(finalRgb, tex.a);
}
)";

const char* kTorchVertSrc = R"(
attribute vec3 aPos;
attribute vec3 aColor;
uniform mat4 uVp;
uniform vec3 uOffset;
uniform float uFlicker;
varying vec3 vColor;
void main() {
    vec3 p = aPos;
    // Bahagian api di atas y > 0.62 berkelip halus
    if (p.y > 0.63) {
        p.y = 0.625 + (p.y - 0.625) * uFlicker;
    }
    vColor = aColor;
    gl_Position = uVp * vec4(p + uOffset, 1.0);
}
)";

const char* kTorchFragSrc = R"(
precision mediump float;
varying vec3 vColor;
void main() {
    gl_FragColor = vec4(vColor, 1.0);
}
)";

const char* kLineVertexShaderSrc = R"(
attribute vec3 aPos;
uniform mat4 uVp;
uniform vec3 uBoxMin;
void main() {
    gl_Position = uVp * vec4(aPos + uBoxMin, 1.0);
}
)";

const char* kLineFragmentShaderSrc = R"(
precision mediump float;
uniform vec4 uColor;
void main() {
    gl_FragColor = uColor;
}
)";

const char* kItemVertSrc = R"(
attribute vec3 aPos;
attribute vec3 aColor;
attribute vec2 aUv;
uniform mat4 uVp;
varying vec3 vColor;
varying vec2 vUv;
void main() {
    vColor = aColor;
    vUv = aUv;
    gl_Position = uVp * vec4(aPos, 1.0);
}
)";

const char* kItemFragSrc = R"(
precision mediump float;
uniform sampler2D uAtlas;
uniform float uUseTex;
varying vec3 vColor;
varying vec2 vUv;
void main() {
    if (uUseTex > 0.5) {
        vec4 tex = texture2D(uAtlas, vUv);
        if (tex.a < 0.25) discard;
        gl_FragColor = vec4(tex.rgb * vColor, tex.a);
    } else {
        gl_FragColor = vec4(vColor, 1.0);
    }
}
)";

constexpr float kItemPi = 3.14159265f;

void buildSimplePerspective(float out[16], float fovYRad, float aspect, float zNear, float zFar) {
    for (int i = 0; i < 16; ++i) out[i] = 0.0f;
    const float safeAspect = (aspect > 0.1f) ? aspect : 1.777f;
    const float f = 1.0f / std::tan(fovYRad * 0.5f);
    out[0] = f / safeAspect;
    out[5] = f;
    out[10] = (zFar + zNear) / (zNear - zFar);
    out[11] = -1.0f;
    out[14] = (2.0f * zFar * zNear) / (zNear - zFar);
}

void pushBox(
    std::vector<float>& out,
    float x0, float y0, float z0,
    float x1, float y1, float z1,
    float rTop, float gTop, float bTop,
    float rSide, float gSide, float bSide
) {
    auto v = [&](float x, float y, float z, float r, float g, float b) {
        out.push_back(x); out.push_back(y); out.push_back(z);
        out.push_back(r); out.push_back(g); out.push_back(b);
    };
    // +Y Atas
    v(x0, y1, z1, rTop, gTop, bTop); v(x1, y1, z1, rTop, gTop, bTop); v(x1, y1, z0, rTop, gTop, bTop);
    v(x0, y1, z1, rTop, gTop, bTop); v(x1, y1, z0, rTop, gTop, bTop); v(x0, y1, z0, rTop, gTop, bTop);
    // -Y Bawah
    v(x0, y0, z0, rSide, gSide, bSide); v(x1, y0, z0, rSide, gSide, bSide); v(x1, y0, z1, rSide, gSide, bSide);
    v(x0, y0, z0, rSide, gSide, bSide); v(x1, y0, z1, rSide, gSide, bSide); v(x0, y0, z1, rSide, gSide, bSide);
    // +Z Depan
    v(x0, y0, z1, rSide, gSide, bSide); v(x1, y0, z1, rSide, gSide, bSide); v(x1, y1, z1, rSide, gSide, bSide);
    v(x0, y0, z1, rSide, gSide, bSide); v(x1, y1, z1, rSide, gSide, bSide); v(x0, y1, z1, rSide, gSide, bSide);
    // -Z Belakang
    v(x1, y0, z0, rSide, gSide, bSide); v(x0, y0, z0, rSide, gSide, bSide); v(x0, y1, z0, rSide, gSide, bSide);
    v(x1, y0, z0, rSide, gSide, bSide); v(x0, y1, z0, rSide, gSide, bSide); v(x1, y1, z0, rSide, gSide, bSide);
    // +X Kanan
    v(x1, y0, z1, rSide, gSide, bSide); v(x1, y0, z0, rSide, gSide, bSide); v(x1, y1, z0, rSide, gSide, bSide);
    v(x1, y0, z1, rSide, gSide, bSide); v(x1, y1, z0, rSide, gSide, bSide); v(x1, y1, z1, rSide, gSide, bSide);
    // -X Kiri
    v(x0, y0, z0, rSide, gSide, bSide); v(x0, y0, z1, rSide, gSide, bSide); v(x0, y1, z1, rSide, gSide, bSide);
    v(x0, y0, z0, rSide, gSide, bSide); v(x0, y1, z1, rSide, gSide, bSide); v(x0, y1, z0, rSide, gSide, bSide);
}

} // namespace

GlRenderer::~GlRenderer() {
    shutdown();
}

bool GlRenderer::init() {
    shutdown();

    const char* rendererStr = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    const char* versionStr = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    gpuInfo_ = std::string("GPU: ") + (rendererStr ? rendererStr : "Unknown") +
               " | " + (versionStr ? versionStr : "GLES2");
    KM_LOGI("OpenGL ES 2.0 initialized (v1.0 Final Tuning): %s", gpuInfo_.c_str());

    sky_.init();
    mobRenderer_.init();

    program_ = linkProgram(kVertexShaderSrc, kFragmentShaderSrc);
    if (program_ == 0) {
        KM_LOGE("Failed to link lit terrain shader program");
        return false;
    }

    attrLocalPos_ = glGetAttribLocation(program_, "aLocalPos");
    attrShade_ = glGetAttribLocation(program_, "aShade");
    attrSkyLight_ = glGetAttribLocation(program_, "aSkyLight");
    attrBlockLight_ = glGetAttribLocation(program_, "aBlockLight");
    attrUv_ = glGetAttribLocation(program_, "aUv");
    uniVp_ = glGetUniformLocation(program_, "uVp");
    uniChunkOrigin_ = glGetUniformLocation(program_, "uChunkOrigin");
    uniCamPos_ = glGetUniformLocation(program_, "uCamPos");
    uniFogColor_ = glGetUniformLocation(program_, "uFogColor");
    uniFogRange_ = glGetUniformLocation(program_, "uFogRange");
    uniSkyBrightness_ = glGetUniformLocation(program_, "uSkyBrightness");
    uniSkyTint_ = glGetUniformLocation(program_, "uSkyTint");
    uniBlockTint_ = glGetUniformLocation(program_, "uBlockTint");
    uniAtlas_ = glGetUniformLocation(program_, "uAtlas");

    torchProgram_ = linkProgram(kTorchVertSrc, kTorchFragSrc);
    if (torchProgram_ != 0) {
        torchAttrPos_ = glGetAttribLocation(torchProgram_, "aPos");
        torchAttrColor_ = glGetAttribLocation(torchProgram_, "aColor");
        torchUniVp_ = glGetUniformLocation(torchProgram_, "uVp");
        torchUniOffset_ = glGetUniformLocation(torchProgram_, "uOffset");
        torchUniFlicker_ = glGetUniformLocation(torchProgram_, "uFlicker");
        createTorchVbo();
        createLanternVbo();
    }

    lineProgram_ = linkProgram(kLineVertexShaderSrc, kLineFragmentShaderSrc);
    if (lineProgram_ != 0) {
        lineAttrPos_ = glGetAttribLocation(lineProgram_, "aPos");
        lineUniVp_ = glGetUniformLocation(lineProgram_, "uVp");
        lineUniBoxMin_ = glGetUniformLocation(lineProgram_, "uBoxMin");
        lineUniColor_ = glGetUniformLocation(lineProgram_, "uColor");
        createSelectionBoxVbo();
    }

    itemProgram_ = linkProgram(kItemVertSrc, kItemFragSrc);
    if (itemProgram_ != 0) {
        itemAttrPos_ = glGetAttribLocation(itemProgram_, "aPos");
        itemAttrColor_ = glGetAttribLocation(itemProgram_, "aColor");
        itemAttrUv_ = glGetAttribLocation(itemProgram_, "aUv");
        itemUniVp_ = glGetUniformLocation(itemProgram_, "uVp");
        itemUniAtlas_ = glGetUniformLocation(itemProgram_, "uAtlas");
        itemUniUseTex_ = glGetUniformLocation(itemProgram_, "uUseTex");
        glGenBuffers(1, &itemVbo_);
        itemVerts_.reserve(256);
    }

    createFallbackAtlas();
    createSharedQuadIbo();

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    return true;
}

void GlRenderer::resize(int width, int height) {
    viewportW_ = width > 0 ? width : 1;
    viewportH_ = height > 0 ? height : 1;
    glViewport(0, 0, viewportW_, viewportH_);
}

void GlRenderer::setFogRange(float fogNear, float fogFar) {
    fogNear_ = std::max(8.0f, fogNear);
    fogFar_ = std::max(fogNear_ + 8.0f, fogFar);
}

bool GlRenderer::uploadTextureAtlas(const uint8_t* rgbaPixels, int width, int height) {
    if (!rgbaPixels || width <= 0 || height <= 0) {
        return false;
    }
    if (atlasTex_ == 0) {
        glGenTextures(1, &atlasTex_);
    }

    glBindTexture(GL_TEXTURE_2D, atlasTex_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(
        GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0,
        GL_RGBA, GL_UNSIGNED_BYTE, rgbaPixels
    );
    glBindTexture(GL_TEXTURE_2D, 0);
    return true;
}

void GlRenderer::createFallbackAtlas() {
    const uint8_t fallback[16] = {
        255, 255, 255, 255,  200, 200, 200, 255,
        200, 200, 200, 255,  255, 255, 255, 255
    };
    uploadTextureAtlas(fallback, 2, 2);
}

void GlRenderer::createSharedQuadIbo() {
    if (sharedIbo_ != 0) {
        glDeleteBuffers(1, &sharedIbo_);
        sharedIbo_ = 0;
    }
    std::vector<uint16_t> indices(static_cast<size_t>(kMaxQuadsPerBatch) * 6u);
    for (int q = 0; q < kMaxQuadsPerBatch; ++q) {
        const uint16_t v = static_cast<uint16_t>(q * 4);
        const size_t i = static_cast<size_t>(q) * 6u;
        indices[i + 0] = v + 0;
        indices[i + 1] = v + 1;
        indices[i + 2] = v + 2;
        indices[i + 3] = v + 0;
        indices[i + 4] = v + 2;
        indices[i + 5] = v + 3;
    }

    glGenBuffers(1, &sharedIbo_);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sharedIbo_);
    glBufferData(
        GL_ELEMENT_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(indices.size() * sizeof(uint16_t)),
        indices.data(),
        GL_STATIC_DRAW
    );
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}

void GlRenderer::createTorchVbo() {
    if (torchVbo_ != 0) {
        glDeleteBuffers(1, &torchVbo_);
        torchVbo_ = 0;
    }
    if (lanternVbo_ != 0) {
        glDeleteBuffers(1, &lanternVbo_);
        lanternVbo_ = 0;
    }
    std::vector<float> verts;
    verts.reserve(72 * 6);
    // Batang kayu obor (2/16 x 10/16 x 2/16) di tengah blok
    pushBox(verts, 0.4375f, 0.0f, 0.4375f, 0.5625f, 0.625f, 0.5625f,
            0.35f, 0.25f, 0.14f,  0.52f, 0.36f, 0.20f);
    // Kepala api bercahaya kuning-jingga (terang walau malam)
    pushBox(verts, 0.415f, 0.625f, 0.415f, 0.585f, 0.80f, 0.585f,
            1.00f, 0.96f, 0.72f,  1.00f, 0.68f, 0.18f);

    torchVertCount_ = static_cast<int>(verts.size() / 6u);
    glGenBuffers(1, &torchVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, torchVbo_);
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(verts.size() * sizeof(float)),
        verts.data(),
        GL_STATIC_DRAW
    );
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void GlRenderer::createLanternVbo() {
    if (lanternVbo_ != 0) {
        glDeleteBuffers(1, &lanternVbo_);
        lanternVbo_ = 0;
    }
    std::vector<float> verts;
    verts.reserve(180 * 6);
    pushBox(verts, 0.28f, 0.04f, 0.28f, 0.72f, 0.14f, 0.72f, 0.30f, 0.34f, 0.40f, 0.22f, 0.26f, 0.32f);
    pushBox(verts, 0.28f, 0.56f, 0.28f, 0.72f, 0.66f, 0.72f, 0.34f, 0.38f, 0.44f, 0.24f, 0.28f, 0.34f);
    pushBox(verts, 0.36f, 0.66f, 0.36f, 0.64f, 0.74f, 0.64f, 0.34f, 0.38f, 0.44f, 0.24f, 0.28f, 0.34f);
    pushBox(verts, 0.45f, 0.74f, 0.45f, 0.55f, 0.98f, 0.55f, 0.36f, 0.40f, 0.46f, 0.28f, 0.32f, 0.38f);
    pushBox(verts, 0.32f, 0.14f, 0.32f, 0.68f, 0.56f, 0.68f, 1.00f, 0.94f, 0.65f, 0.98f, 0.74f, 0.22f);

    lanternVertCount_ = static_cast<int>(verts.size() / 6u);
    glGenBuffers(1, &lanternVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, lanternVbo_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(verts.size() * sizeof(float)), verts.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void GlRenderer::createSelectionBoxVbo() {
    if (lineVbo_ != 0) {
        glDeleteBuffers(1, &lineVbo_);
        lineVbo_ = 0;
    }
    constexpr float a = -0.006f;
    constexpr float b =  1.006f;

    const float edges[24 * 3] = {
        a, a, a,  b, a, a,
        b, a, a,  b, a, b,
        b, a, b,  a, a, b,
        a, a, b,  a, a, a,
        a, b, a,  b, b, a,
        b, b, a,  b, b, b,
        b, b, b,  a, b, b,
        a, b, b,  a, b, a,
        a, a, a,  a, b, a,
        b, a, a,  b, b, a,
        b, a, b,  b, b, b,
        a, a, b,  a, b, b
    };

    glGenBuffers(1, &lineVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, lineVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(edges), edges, GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void GlRenderer::uploadChunkMesh(const ChunkMeshData& meshData) {
    ChunkGpuEntry& entry = chunkMeshes_[meshData.chunkKey];
    entry.cx = meshData.cx;
    entry.cz = meshData.cz;
    entry.maxY = std::max(meshData.maxY, 1);
    entry.torches = meshData.torches;
    entry.lanterns = meshData.lanterns;

    entry.opaqueQuads = static_cast<int>(meshData.opaqueVerts.size() / 4u);
    if (entry.opaqueQuads > 0) {
        if (entry.opaqueVbo == 0) {
            glGenBuffers(1, &entry.opaqueVbo);
        }
        glBindBuffer(GL_ARRAY_BUFFER, entry.opaqueVbo);
        glBufferData(
            GL_ARRAY_BUFFER,
            static_cast<GLsizeiptr>(meshData.opaqueVerts.size() * sizeof(ChunkVertex)),
            meshData.opaqueVerts.data(),
            GL_STATIC_DRAW
        );
    } else if (entry.opaqueVbo != 0) {
        glDeleteBuffers(1, &entry.opaqueVbo);
        entry.opaqueVbo = 0;
    }

    entry.transQuads = static_cast<int>(meshData.transVerts.size() / 4u);
    if (entry.transQuads > 0) {
        if (entry.transVbo == 0) {
            glGenBuffers(1, &entry.transVbo);
        }
        glBindBuffer(GL_ARRAY_BUFFER, entry.transVbo);
        glBufferData(
            GL_ARRAY_BUFFER,
            static_cast<GLsizeiptr>(meshData.transVerts.size() * sizeof(ChunkVertex)),
            meshData.transVerts.data(),
            GL_STATIC_DRAW
        );
    } else if (entry.transVbo != 0) {
        glDeleteBuffers(1, &entry.transVbo);
        entry.transVbo = 0;
    }

    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void GlRenderer::removeChunkMesh(int64_t chunkKey) {
    auto it = chunkMeshes_.find(chunkKey);
    if (it == chunkMeshes_.end()) return;
    if (it->second.opaqueVbo != 0) glDeleteBuffers(1, &it->second.opaqueVbo);
    if (it->second.transVbo != 0) glDeleteBuffers(1, &it->second.transVbo);
    chunkMeshes_.erase(it);
}

void GlRenderer::clearChunkMeshes() {
    for (auto& kv : chunkMeshes_) {
        if (kv.second.opaqueVbo != 0) glDeleteBuffers(1, &kv.second.opaqueVbo);
        if (kv.second.transVbo != 0) glDeleteBuffers(1, &kv.second.transVbo);
    }
    chunkMeshes_.clear();
}

void GlRenderer::extractFrustumPlanes(const float vp[16], FrustumPlane planes[6]) {
    planes[0] = {vp[3] + vp[0], vp[7] + vp[4], vp[11] + vp[8],  vp[15] + vp[12]};
    planes[1] = {vp[3] - vp[0], vp[7] - vp[4], vp[11] - vp[8],  vp[15] - vp[12]};
    planes[2] = {vp[3] + vp[1], vp[7] + vp[5], vp[11] + vp[9],  vp[15] + vp[13]};
    planes[3] = {vp[3] - vp[1], vp[7] - vp[5], vp[11] - vp[9],  vp[15] - vp[13]};
    planes[4] = {vp[3] + vp[2], vp[7] + vp[6], vp[11] + vp[10], vp[15] + vp[14]};
    planes[5] = {vp[3] - vp[2], vp[7] - vp[6], vp[11] - vp[10], vp[15] - vp[14]};
}

bool GlRenderer::isChunkVisible(const FrustumPlane planes[6], int cx, int cz, int maxY) {
    const float minX = static_cast<float>(cx * kChunkSizeX);
    const float maxX = minX + static_cast<float>(kChunkSizeX);
    const float minY = 0.0f;
    const float topY = static_cast<float>(maxY);
    const float minZ = static_cast<float>(cz * kChunkSizeZ);
    const float maxZ = minZ + static_cast<float>(kChunkSizeZ);

    for (int i = 0; i < 6; ++i) {
        const FrustumPlane& p = planes[i];
        const float px = (p.a >= 0.0f) ? maxX : minX;
        const float py = (p.b >= 0.0f) ? topY : minY;
        const float pz = (p.c >= 0.0f) ? maxZ : minZ;
        if (p.a * px + p.b * py + p.c * pz + p.d < 0.0f) {
            return false;
        }
    }
    return true;
}

void GlRenderer::drawQuadBuffer(GLuint vbo, int quadCount) const {
    if (vbo == 0 || quadCount <= 0) return;

    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    const GLsizei stride = static_cast<GLsizei>(sizeof(ChunkVertex));

    int offsetQuads = 0;
    while (offsetQuads < quadCount) {
        const int batchQuads = std::min(quadCount - offsetQuads, kMaxQuadsPerBatch);
        const uintptr_t baseByte =
            static_cast<uintptr_t>(offsetQuads) * 4u * sizeof(ChunkVertex);

        glVertexAttribPointer(
            static_cast<GLuint>(attrLocalPos_), 3, GL_UNSIGNED_BYTE, GL_FALSE, stride,
            reinterpret_cast<const void*>(baseByte + 0u)
        );
        glVertexAttribPointer(
            static_cast<GLuint>(attrShade_), 1, GL_UNSIGNED_BYTE, GL_TRUE, stride,
            reinterpret_cast<const void*>(baseByte + 3u)
        );
        glVertexAttribPointer(
            static_cast<GLuint>(attrSkyLight_), 1, GL_UNSIGNED_BYTE, GL_TRUE, stride,
            reinterpret_cast<const void*>(baseByte + 4u)
        );
        glVertexAttribPointer(
            static_cast<GLuint>(attrBlockLight_), 1, GL_UNSIGNED_BYTE, GL_TRUE, stride,
            reinterpret_cast<const void*>(baseByte + 5u)
        );
        glVertexAttribPointer(
            static_cast<GLuint>(attrUv_), 2, GL_UNSIGNED_SHORT, GL_TRUE, stride,
            reinterpret_cast<const void*>(baseByte + 6u)
        );

        glDrawElements(
            GL_TRIANGLES,
            static_cast<GLsizei>(batchQuads * 6),
            GL_UNSIGNED_SHORT,
            reinterpret_cast<const void*>(0)
        );
        offsetQuads += batchQuads;
    }
}

void GlRenderer::drawTorches(const float viewProj[16], float elapsedSec) const {
    if (torchProgram_ == 0 || torchVbo_ == 0 || torchVertCount_ <= 0) return;

    bool anyTorch = false;
    for (const ChunkGpuEntry* entry : visibleScratch_) {
        if (!entry->torches.empty()) {
            anyTorch = true;
            break;
        }
    }
    if (!anyTorch) return;

    const float flicker = 0.90f + 0.16f * std::sin(elapsedSec * 9.5f) +
                          0.08f * std::sin(elapsedSec * 17.3f);

    glUseProgram(torchProgram_);
    glUniformMatrix4fv(torchUniVp_, 1, GL_FALSE, viewProj);
    glUniform1f(torchUniFlicker_, flicker);

    glBindBuffer(GL_ARRAY_BUFFER, torchVbo_);
    const GLsizei stride = static_cast<GLsizei>(6 * sizeof(float));
    glEnableVertexAttribArray(static_cast<GLuint>(torchAttrPos_));
    glEnableVertexAttribArray(static_cast<GLuint>(torchAttrColor_));
    glVertexAttribPointer(
        static_cast<GLuint>(torchAttrPos_), 3, GL_FLOAT, GL_FALSE, stride,
        reinterpret_cast<const void*>(0)
    );
    glVertexAttribPointer(
        static_cast<GLuint>(torchAttrColor_), 3, GL_FLOAT, GL_FALSE, stride,
        reinterpret_cast<const void*>(3 * sizeof(float))
    );

    for (const ChunkGpuEntry* entry : visibleScratch_) {
        if (entry->torches.empty()) continue;
        const float ox = static_cast<float>(entry->cx * kChunkSizeX);
        const float oz = static_cast<float>(entry->cz * kChunkSizeZ);
        for (const TorchPos& tp : entry->torches) {
            glUniform3f(
                torchUniOffset_,
                ox + static_cast<float>(tp.lx),
                static_cast<float>(tp.ly),
                oz + static_cast<float>(tp.lz)
            );
            glDrawArrays(GL_TRIANGLES, 0, torchVertCount_);
        }
    }

    glDisableVertexAttribArray(static_cast<GLuint>(torchAttrPos_));
    glDisableVertexAttribArray(static_cast<GLuint>(torchAttrColor_));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void GlRenderer::drawLanterns(const float viewProj[16]) const {
    if (torchProgram_ == 0 || lanternVbo_ == 0 || lanternVertCount_ <= 0) return;

    bool anyLantern = false;
    for (const ChunkGpuEntry* entry : visibleScratch_) {
        if (!entry->lanterns.empty()) {
            anyLantern = true;
            break;
        }
    }
    if (!anyLantern) return;

    glUseProgram(torchProgram_);
    glUniformMatrix4fv(torchUniVp_, 1, GL_FALSE, viewProj);
    glUniform1f(torchUniFlicker_, 1.0f);

    glBindBuffer(GL_ARRAY_BUFFER, lanternVbo_);
    const GLsizei stride = static_cast<GLsizei>(6 * sizeof(float));
    glEnableVertexAttribArray(static_cast<GLuint>(torchAttrPos_));
    glEnableVertexAttribArray(static_cast<GLuint>(torchAttrColor_));
    glVertexAttribPointer(static_cast<GLuint>(torchAttrPos_), 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(0));
    glVertexAttribPointer(static_cast<GLuint>(torchAttrColor_), 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(3 * sizeof(float)));

    for (const ChunkGpuEntry* entry : visibleScratch_) {
        if (entry->lanterns.empty()) continue;
        const float ox = static_cast<float>(entry->cx * kChunkSizeX);
        const float oz = static_cast<float>(entry->cz * kChunkSizeZ);
        for (const TorchPos& lp : entry->lanterns) {
            glUniform3f(torchUniOffset_, ox + static_cast<float>(lp.lx), static_cast<float>(lp.ly), oz + static_cast<float>(lp.lz));
            glDrawArrays(GL_TRIANGLES, 0, lanternVertCount_);
        }
    }

    glDisableVertexAttribArray(static_cast<GLuint>(torchAttrPos_));
    glDisableVertexAttribArray(static_cast<GLuint>(torchAttrColor_));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void GlRenderer::drawSelectionBox(
    const float viewProj[16],
    const TargetSelection& sel,
    float skyBrightness
) const {
    if (!sel.active || lineProgram_ == 0 || lineVbo_ == 0) {
        return;
    }

    glUseProgram(lineProgram_);
    glUniformMatrix4fv(lineUniVp_, 1, GL_FALSE, viewProj);
    glUniform3f(
        lineUniBoxMin_,
        static_cast<float>(sel.bx),
        static_cast<float>(sel.by),
        static_cast<float>(sel.bz)
    );
    // Tukar garisan luar kepada kelabu cerah waktu malam supaya tetap jelas kelihatan
    if (skyBrightness < 0.45f) {
        glUniform4f(lineUniColor_, 0.85f, 0.90f, 0.98f, 0.82f);
    } else {
        glUniform4f(lineUniColor_, 0.06f, 0.06f, 0.08f, 0.90f);
    }

    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    glLineWidth(2.5f);

    glBindBuffer(GL_ARRAY_BUFFER, lineVbo_);
    glEnableVertexAttribArray(static_cast<GLuint>(lineAttrPos_));
    glVertexAttribPointer(
        static_cast<GLuint>(lineAttrPos_), 3, GL_FLOAT, GL_FALSE, 0,
        reinterpret_cast<const void*>(0)
    );
    glDrawArrays(GL_LINES, 0, 24);

    glDisableVertexAttribArray(static_cast<GLuint>(lineAttrPos_));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

void GlRenderer::flushItemBatch(const float vp[16], bool useAtlasTexture, bool enableBlend) const {
    if (itemProgram_ == 0 || itemVbo_ == 0 || itemVerts_.empty()) return;

    glUseProgram(itemProgram_);
    glUniformMatrix4fv(itemUniVp_, 1, GL_FALSE, vp);
    glUniform1f(itemUniUseTex_, useAtlasTexture ? 1.0f : 0.0f);

    if (useAtlasTexture) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, atlasTex_);
        glUniform1i(itemUniAtlas_, 0);
    }
    if (enableBlend) {
        glEnable(GL_BLEND);
    } else {
        glDisable(GL_BLEND);
    }

    glBindBuffer(GL_ARRAY_BUFFER, itemVbo_);
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(itemVerts_.size() * sizeof(ItemVertex)),
        itemVerts_.data(),
        GL_DYNAMIC_DRAW
    );

    const GLsizei stride = static_cast<GLsizei>(sizeof(ItemVertex));
    glEnableVertexAttribArray(static_cast<GLuint>(itemAttrPos_));
    glEnableVertexAttribArray(static_cast<GLuint>(itemAttrColor_));
    glEnableVertexAttribArray(static_cast<GLuint>(itemAttrUv_));
    glVertexAttribPointer(
        static_cast<GLuint>(itemAttrPos_), 3, GL_FLOAT, GL_FALSE, stride,
        reinterpret_cast<const void*>(0)
    );
    glVertexAttribPointer(
        static_cast<GLuint>(itemAttrColor_), 3, GL_FLOAT, GL_FALSE, stride,
        reinterpret_cast<const void*>(3 * sizeof(float))
    );
    glVertexAttribPointer(
        static_cast<GLuint>(itemAttrUv_), 2, GL_FLOAT, GL_FALSE, stride,
        reinterpret_cast<const void*>(6 * sizeof(float))
    );

    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(itemVerts_.size()));

    glDisableVertexAttribArray(static_cast<GLuint>(itemAttrPos_));
    glDisableVertexAttribArray(static_cast<GLuint>(itemAttrColor_));
    glDisableVertexAttribArray(static_cast<GLuint>(itemAttrUv_));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    if (useAtlasTexture) {
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    if (enableBlend) {
        glDisable(GL_BLEND);
    }
}

void GlRenderer::drawHeldItemPass(
    const float viewProj[16],
    const PlayerRenderState& player,
    float elapsedSec
) {
    if (!player.visibleThirdPerson || player.heldBlockId == BLK_AIR || itemProgram_ == 0 || itemVbo_ == 0) {
        return;
    }

    const float legSwing = std::sin(player.walkPhase) * 0.64f * player.walkAmount;
    const float punchSwing = std::sin(player.swingProgress * kItemPi) * 1.40f;
    const float armPitch = legSwing + 0.42f + punchSwing;
    const float cy = std::cos(player.bodyYaw);
    const float sy = std::sin(player.bodyYaw);
    const float cp = std::cos(armPitch);
    const float sp = std::sin(armPitch);

    auto xformHand = [&](float lx, float ly, float lz, float& ox, float& oy, float& oz) {
        const float hx = lx;
        const float hy = ly - 0.56f;
        const float hz = lz - 0.14f;
        const float ry = hy * cp - hz * sp;
        const float rz = hy * sp + hz * cp;
        const float px = 0.30f + hx;
        const float py = 1.28f + ry;
        const float pz = rz;
        ox = player.x + (px * cy - pz * sy);
        oy = player.y + py;
        oz = player.z + (px * sy + pz * cy);
    };

    const bool isEmissive = (BlockRegistry::lightEmission(player.heldBlockId) > 0);
    const float L = isEmissive ? 1.0f : std::clamp(player.lightLevel, 0.24f, 1.0f);

    itemVerts_.clear();

    auto appendSolidHand = [&](float x0, float x1, float y0, float y1, float z0, float z1,
                               float r, float g, float b) {
        float c[8][3];
        xformHand(x0, y0, z0, c[0][0], c[0][1], c[0][2]);
        xformHand(x1, y0, z0, c[1][0], c[1][1], c[1][2]);
        xformHand(x1, y1, z0, c[2][0], c[2][1], c[2][2]);
        xformHand(x0, y1, z0, c[3][0], c[3][1], c[3][2]);
        xformHand(x0, y0, z1, c[4][0], c[4][1], c[4][2]);
        xformHand(x1, y0, z1, c[5][0], c[5][1], c[5][2]);
        xformHand(x1, y1, z1, c[6][0], c[6][1], c[6][2]);
        xformHand(x0, y1, z1, c[7][0], c[7][1], c[7][2]);
        auto q = [&](int i0, int i1, int i2, int i3, float sh) {
            const float cr = r * sh, cg = g * sh, cb = b * sh;
            itemVerts_.push_back({c[i0][0], c[i0][1], c[i0][2], cr, cg, cb, 0.0f, 0.0f});
            itemVerts_.push_back({c[i1][0], c[i1][1], c[i1][2], cr, cg, cb, 0.0f, 0.0f});
            itemVerts_.push_back({c[i2][0], c[i2][1], c[i2][2], cr, cg, cb, 0.0f, 0.0f});
            itemVerts_.push_back({c[i0][0], c[i0][1], c[i0][2], cr, cg, cb, 0.0f, 0.0f});
            itemVerts_.push_back({c[i2][0], c[i2][1], c[i2][2], cr, cg, cb, 0.0f, 0.0f});
            itemVerts_.push_back({c[i3][0], c[i3][1], c[i3][2], cr, cg, cb, 0.0f, 0.0f});
        };
        q(7, 6, 2, 3, 1.00f); q(0, 1, 5, 4, 0.62f);
        q(4, 5, 6, 7, 0.86f); q(1, 0, 3, 2, 0.84f);
        q(5, 1, 2, 6, 0.76f); q(0, 4, 7, 3, 0.72f);
    };

    if (player.heldBlockId == BLK_LANTERN) {
        appendSolidHand(-0.08f, 0.08f, -0.10f, -0.05f, -0.08f, 0.08f, 0.28f * L, 0.32f * L, 0.38f * L);
        appendSolidHand(-0.065f, 0.065f, -0.05f, 0.12f, -0.065f, 0.065f, 1.0f, 0.78f, 0.24f);
        appendSolidHand(-0.08f, 0.08f, 0.12f, 0.17f, -0.08f, 0.08f, 0.28f * L, 0.32f * L, 0.38f * L);
        flushItemBatch(viewProj, false, false);
        return;
    }

    if (BlockRegistry::isSword(player.heldBlockId)) {
        const bool isDia = (player.heldBlockId == ITEM_SWORD_DIAMOND);
        const bool isSto = (player.heldBlockId == ITEM_SWORD_STONE);
        const float br = (isDia ? 0.24f : (isSto ? 0.66f : 0.68f)) * L;
        const float bg = (isDia ? 0.88f : (isSto ? 0.68f : 0.46f)) * L;
        const float bb = (isDia ? 0.90f : (isSto ? 0.72f : 0.24f)) * L;
        appendSolidHand(-0.025f, 0.025f, -0.12f, 0.04f, -0.025f, 0.025f, 0.46f * L, 0.30f * L, 0.14f * L);
        appendSolidHand(-0.095f, 0.095f,  0.04f, 0.09f, -0.035f, 0.035f, br * 0.75f, bg * 0.75f, bb * 0.75f);
        appendSolidHand(-0.036f, 0.036f,  0.09f, 0.48f, -0.018f, 0.018f, br, bg, bb);
        flushItemBatch(viewProj, false, false);
        return;
    }

    if (BlockRegistry::isPickaxe(player.heldBlockId)) {
        const bool isDia = (player.heldBlockId == ITEM_PICKAXE_DIAMOND);
        const float hr = (isDia ? 0.22f : 0.64f) * L;
        const float hg = (isDia ? 0.86f : 0.66f) * L;
        const float hb = (isDia ? 0.90f : 0.70f) * L;
        appendSolidHand(-0.024f, 0.024f, -0.10f, 0.34f, -0.024f, 0.024f, 0.52f * L, 0.35f * L, 0.17f * L);
        appendSolidHand(-0.032f, 0.032f,  0.30f, 0.38f, -0.20f,  0.20f,  hr, hg, hb);
        flushItemBatch(viewProj, false, false);
        return;
    }

    if (BlockRegistry::isFood(player.heldBlockId)) {
        if (player.heldBlockId == ITEM_APPLE) {
            appendSolidHand(-0.085f, 0.085f, -0.08f, 0.08f, -0.085f, 0.085f, 0.88f * L, 0.16f * L, 0.18f * L);
            appendSolidHand(-0.02f, 0.02f, 0.08f, 0.14f, -0.02f, 0.02f, 0.26f * L, 0.68f * L, 0.22f * L);
        } else {
            appendSolidHand(-0.09f, 0.09f, -0.05f, 0.07f, -0.11f, 0.11f, 0.74f * L, 0.38f * L, 0.18f * L);
            appendSolidHand(-0.03f, 0.03f, -0.02f, 0.04f, -0.15f, -0.10f, 0.92f * L, 0.90f * L, 0.82f * L);
        }
        flushItemBatch(viewProj, false, false);
        return;
    }

    if (player.heldBlockId == ITEM_COAL || player.heldBlockId == ITEM_IRON_INGOT) {
        if (player.heldBlockId == ITEM_COAL) {
            appendSolidHand(-0.08f, 0.08f, -0.07f, 0.07f, -0.08f, 0.08f, 0.18f * L, 0.20f * L, 0.24f * L);
        } else {
            appendSolidHand(-0.055f, 0.055f, -0.035f, 0.045f, -0.12f, 0.12f, 0.80f * L, 0.84f * L, 0.90f * L);
        }
        flushItemBatch(viewProj, false, false);
        return;
    }

    if (BlockRegistry::isArmor(player.heldBlockId)) {
        const int t = BlockRegistry::armorTierOf(player.heldBlockId);
        const float ar = (t == 4 ? 0.22f : (t == 3 ? 0.96f : (t == 2 ? 0.78f : 0.62f))) * L;
        const float ag = (t == 4 ? 0.88f : (t == 3 ? 0.78f : (t == 2 ? 0.82f : 0.39f))) * L;
        const float ab = (t == 4 ? 0.90f : (t == 3 ? 0.18f : (t == 2 ? 0.86f : 0.20f))) * L;
        appendSolidHand(-0.11f, 0.11f, -0.11f, 0.12f, -0.055f, 0.055f, ar, ag, ab);
        flushItemBatch(viewProj, false, false);
        return;
    }

    if (player.heldBlockId == ITEM_BUCKET_EMPTY || player.heldBlockId == ITEM_BUCKET_WATER) {
        appendSolidHand(-0.095f, 0.095f, -0.10f, 0.09f, -0.095f, 0.095f, 0.66f * L, 0.70f * L, 0.76f * L);
        if (player.heldBlockId == ITEM_BUCKET_WATER) {
            appendSolidHand(-0.075f, 0.075f, 0.075f, 0.10f, -0.075f, 0.075f, 0.16f * L, 0.56f * L, 0.96f * L);
        }
        flushItemBatch(viewProj, false, false);
        return;
    }

    if (player.heldBlockId == BLK_TORCH) {
        const float flicker = 0.90f + 0.14f * std::sin(elapsedSec * 10.0f);
        auto appendSolid = [&](float x0, float x1, float y0, float y1, float z0, float z1,
                               float r, float g, float b) {
            float c[8][3];
            xformHand(x0, y0, z0, c[0][0], c[0][1], c[0][2]);
            xformHand(x1, y0, z0, c[1][0], c[1][1], c[1][2]);
            xformHand(x1, y1, z0, c[2][0], c[2][1], c[2][2]);
            xformHand(x0, y1, z0, c[3][0], c[3][1], c[3][2]);
            xformHand(x0, y0, z1, c[4][0], c[4][1], c[4][2]);
            xformHand(x1, y0, z1, c[5][0], c[5][1], c[5][2]);
            xformHand(x1, y1, z1, c[6][0], c[6][1], c[6][2]);
            xformHand(x0, y1, z1, c[7][0], c[7][1], c[7][2]);
            auto q = [&](int i0, int i1, int i2, int i3, float sh) {
                const float cr = r * sh, cg = g * sh, cb = b * sh;
                itemVerts_.push_back({c[i0][0], c[i0][1], c[i0][2], cr, cg, cb, 0.0f, 0.0f});
                itemVerts_.push_back({c[i1][0], c[i1][1], c[i1][2], cr, cg, cb, 0.0f, 0.0f});
                itemVerts_.push_back({c[i2][0], c[i2][1], c[i2][2], cr, cg, cb, 0.0f, 0.0f});
                itemVerts_.push_back({c[i0][0], c[i0][1], c[i0][2], cr, cg, cb, 0.0f, 0.0f});
                itemVerts_.push_back({c[i2][0], c[i2][1], c[i2][2], cr, cg, cb, 0.0f, 0.0f});
                itemVerts_.push_back({c[i3][0], c[i3][1], c[i3][2], cr, cg, cb, 0.0f, 0.0f});
            };
            q(7, 6, 2, 3, 1.00f); q(0, 1, 5, 4, 0.62f);
            q(4, 5, 6, 7, 0.86f); q(1, 0, 3, 2, 0.84f);
            q(5, 1, 2, 6, 0.76f); q(0, 4, 7, 3, 0.72f);
        };
        appendSolid(-0.032f, 0.032f, -0.04f, 0.24f, -0.032f, 0.032f, 0.54f * L, 0.37f * L, 0.20f * L);
        appendSolid(-0.045f, 0.045f,  0.24f, 0.24f + 0.11f * flicker, -0.045f, 0.045f, 1.0f, 0.78f, 0.20f);
        flushItemBatch(viewProj, false, false);
        return;
    }

    constexpr float hs = 0.125f;
    float c[8][3];
    xformHand(-hs, -hs, -hs, c[0][0], c[0][1], c[0][2]);
    xformHand( hs, -hs, -hs, c[1][0], c[1][1], c[1][2]);
    xformHand( hs,  hs, -hs, c[2][0], c[2][1], c[2][2]);
    xformHand(-hs,  hs, -hs, c[3][0], c[3][1], c[3][2]);
    xformHand(-hs, -hs,  hs, c[4][0], c[4][1], c[4][2]);
    xformHand( hs, -hs,  hs, c[5][0], c[5][1], c[5][2]);
    xformHand( hs,  hs,  hs, c[6][0], c[6][1], c[6][2]);
    xformHand(-hs,  hs,  hs, c[7][0], c[7][1], c[7][2]);

    auto pushTexFace = [&](int i0, int i1, int i2, int i3, int faceDir, float sh) {
        const uint8_t tile = BlockRegistry::tileForFace(player.heldBlockId, faceDir);
        const float tx = static_cast<float>(tile & 15);
        const float ty = static_cast<float>(tile >> 4);
        constexpr float kPad = 0.0015f;
        const float u0 = tx / 16.0f + kPad;
        const float u1 = (tx + 1.0f) / 16.0f - kPad;
        const float v0 = ty / 16.0f + kPad;
        const float v1 = (ty + 1.0f) / 16.0f - kPad;
        const float col = L * sh;
        itemVerts_.push_back({c[i0][0], c[i0][1], c[i0][2], col, col, col, u0, v1});
        itemVerts_.push_back({c[i1][0], c[i1][1], c[i1][2], col, col, col, u1, v1});
        itemVerts_.push_back({c[i2][0], c[i2][1], c[i2][2], col, col, col, u1, v0});
        itemVerts_.push_back({c[i0][0], c[i0][1], c[i0][2], col, col, col, u0, v1});
        itemVerts_.push_back({c[i2][0], c[i2][1], c[i2][2], col, col, col, u1, v0});
        itemVerts_.push_back({c[i3][0], c[i3][1], c[i3][2], col, col, col, u0, v0});
    };

    pushTexFace(7, 6, 2, 3, FACE_POS_Y, 1.00f);
    pushTexFace(0, 1, 5, 4, FACE_NEG_Y, 0.58f);
    pushTexFace(4, 5, 6, 7, FACE_POS_Z, 0.86f);
    pushTexFace(1, 0, 3, 2, FACE_NEG_Z, 0.82f);
    pushTexFace(5, 1, 2, 6, FACE_POS_X, 0.74f);
    pushTexFace(0, 4, 7, 3, FACE_NEG_X, 0.70f);

    flushItemBatch(viewProj, true, BlockRegistry::isTranslucent(player.heldBlockId));
}

void GlRenderer::drawFirstPersonOverlay(
    const PlayerRenderState& player,
    float elapsedSec
) {
    if (!player.visibleFirstPerson || itemProgram_ == 0 || itemVbo_ == 0) {
        return;
    }

    glClear(GL_DEPTH_BUFFER_BIT);
    glDepthMask(GL_TRUE);

    float fpProj[16];
    const float aspect = (viewportH_ > 0)
        ? (static_cast<float>(viewportW_) / static_cast<float>(viewportH_))
        : 1.777f;
    buildSimplePerspective(fpProj, 62.0f * (kItemPi / 180.0f), aspect, 0.05f, 10.0f);

    const float bobX = std::cos(player.walkPhase) * 0.038f * player.walkAmount;
    const float bobY = -std::fabs(std::sin(player.walkPhase)) * 0.038f * player.walkAmount;
    const float sp = player.swingProgress;
    const float s1 = std::sin(sp * kItemPi);
    const float s2 = std::sin(std::sqrt(std::max(0.0f, sp)) * kItemPi);

    const float swingTx = -0.24f * s2;
    const float swingTy = -0.11f * s1 + 0.05f * std::sin(sp * 2.0f * kItemPi);
    const float swingTz = -0.22f * s1;
    const float swingRx = -0.92f * s2;
    const float swingRy =  0.52f * s2;
    const float swingRz = -0.32f * s1;

    const bool isEmissive = (player.heldBlockId != BLK_AIR && BlockRegistry::lightEmission(player.heldBlockId) > 0);
    const float L = isEmissive ? 1.0f : std::clamp(player.lightLevel, 0.28f, 1.0f);

    auto makeTransform = [](float tx, float ty, float tz, float rx, float ry, float rz) {
        const float cx = std::cos(rx), sx = std::sin(rx);
        const float cy = std::cos(ry), sy = std::sin(ry);
        const float cz = std::cos(rz), sz = std::sin(rz);
        return [=](float lx, float ly, float lz, float& ox, float& oy, float& oz) {
            const float x1 = lx * cz - ly * sz;
            const float y1 = lx * sz + ly * cz;
            const float z1 = lz;

            const float x2 = x1;
            const float y2 = y1 * cx - z1 * sx;
            const float z2 = y1 * sx + z1 * cx;

            ox = x2 * cy + z2 * sy + tx;
            oy = y2 + ty;
            oz = -x2 * sy + z2 * cy + tz;
        };
    };

    auto pushSolidBox = [&](const auto& xf, float x0, float x1, float y0, float y1, float z0, float z1,
                            float r, float g, float b) {
        float c[8][3];
        xf(x0, y0, z0, c[0][0], c[0][1], c[0][2]);
        xf(x1, y0, z0, c[1][0], c[1][1], c[1][2]);
        xf(x1, y1, z0, c[2][0], c[2][1], c[2][2]);
        xf(x0, y1, z0, c[3][0], c[3][1], c[3][2]);
        xf(x0, y0, z1, c[4][0], c[4][1], c[4][2]);
        xf(x1, y0, z1, c[5][0], c[5][1], c[5][2]);
        xf(x1, y1, z1, c[6][0], c[6][1], c[6][2]);
        xf(x0, y1, z1, c[7][0], c[7][1], c[7][2]);
        auto q = [&](int i0, int i1, int i2, int i3, float sh) {
            const float cr = std::clamp(r * sh, 0.0f, 1.0f);
            const float cg = std::clamp(g * sh, 0.0f, 1.0f);
            const float cb = std::clamp(b * sh, 0.0f, 1.0f);
            itemVerts_.push_back({c[i0][0], c[i0][1], c[i0][2], cr, cg, cb, 0.0f, 0.0f});
            itemVerts_.push_back({c[i1][0], c[i1][1], c[i1][2], cr, cg, cb, 0.0f, 0.0f});
            itemVerts_.push_back({c[i2][0], c[i2][1], c[i2][2], cr, cg, cb, 0.0f, 0.0f});
            itemVerts_.push_back({c[i0][0], c[i0][1], c[i0][2], cr, cg, cb, 0.0f, 0.0f});
            itemVerts_.push_back({c[i2][0], c[i2][1], c[i2][2], cr, cg, cb, 0.0f, 0.0f});
            itemVerts_.push_back({c[i3][0], c[i3][1], c[i3][2], cr, cg, cb, 0.0f, 0.0f});
        };
        q(7, 6, 2, 3, 1.00f); q(0, 1, 5, 4, 0.58f);
        q(4, 5, 6, 7, 0.86f); q(1, 0, 3, 2, 0.84f);
        q(5, 1, 2, 6, 0.76f); q(0, 4, 7, 3, 0.72f);
    };

    itemVerts_.clear();

    if (player.heldBlockId == BLK_AIR) {
        auto xf = makeTransform(
            0.44f + bobX + swingTx,
            -0.34f + bobY + swingTy,
            -0.78f + swingTz,
            0.40f + swingRx,
            0.34f + swingRy,
            0.22f + swingRz
        );
        pushSolidBox(xf, -0.09f, 0.09f, -0.09f, 0.09f, -0.26f, 0.14f, 0.90f * L, 0.73f * L, 0.57f * L);
        pushSolidBox(xf, -0.098f, 0.098f, -0.098f, 0.098f, 0.14f, 0.42f, 0.09f * L, 0.60f * L, 0.47f * L);
        flushItemBatch(fpProj, false, false);
        return;
    }

    if (player.heldBlockId == BLK_LANTERN) {
        auto xf = makeTransform(
            0.44f + bobX + swingTx, -0.29f + bobY + swingTy, -0.86f + swingTz,
            0.08f + swingRx, 0.48f + swingRy, -0.06f + swingRz
        );
        pushSolidBox(xf, -0.105f, 0.105f, -0.16f, -0.10f, -0.105f, 0.105f, 0.28f * L, 0.32f * L, 0.38f * L);
        pushSolidBox(xf, -0.088f, 0.088f, -0.10f,  0.11f, -0.088f, 0.088f, 1.00f, 0.78f, 0.24f);
        pushSolidBox(xf, -0.105f, 0.105f,  0.11f,  0.17f, -0.105f, 0.105f, 0.30f * L, 0.34f * L, 0.40f * L);
        pushSolidBox(xf, -0.032f, 0.032f,  0.17f,  0.27f, -0.032f, 0.032f, 0.34f * L, 0.38f * L, 0.44f * L);
        flushItemBatch(fpProj, false, false);
        return;
    }

    if (BlockRegistry::isSword(player.heldBlockId)) {
        const bool isDia = (player.heldBlockId == ITEM_SWORD_DIAMOND);
        const bool isSto = (player.heldBlockId == ITEM_SWORD_STONE);
        const float br = (isDia ? 0.24f : (isSto ? 0.68f : 0.72f)) * L;
        const float bg = (isDia ? 0.88f : (isSto ? 0.70f : 0.48f)) * L;
        const float bb = (isDia ? 0.90f : (isSto ? 0.74f : 0.26f)) * L;
        auto xf = makeTransform(
            0.44f + bobX + swingTx, -0.30f + bobY + swingTy, -0.86f + swingTz,
            -0.28f + swingRx, 0.42f + swingRy, -0.20f + swingRz
        );
        pushSolidBox(xf, -0.028f, 0.028f, -0.22f, -0.02f, -0.028f, 0.028f, 0.48f * L, 0.31f * L, 0.15f * L);
        pushSolidBox(xf, -0.115f, 0.115f, -0.02f,  0.035f, -0.040f, 0.040f, br * 0.76f, bg * 0.76f, bb * 0.76f);
        pushSolidBox(xf, -0.042f, 0.042f,  0.035f, 0.44f, -0.018f, 0.018f, br, bg, bb);
        pushSolidBox(xf, -0.026f, 0.026f,  0.44f,  0.50f, -0.014f, 0.014f, br * 1.08f, bg * 1.08f, bb * 1.08f);
        flushItemBatch(fpProj, false, false);
        return;
    }

    if (BlockRegistry::isPickaxe(player.heldBlockId)) {
        const bool isDia = (player.heldBlockId == ITEM_PICKAXE_DIAMOND);
        const float hr = (isDia ? 0.22f : 0.66f) * L;
        const float hg = (isDia ? 0.88f : 0.68f) * L;
        const float hb = (isDia ? 0.90f : 0.72f) * L;
        auto xf = makeTransform(
            0.44f + bobX + swingTx, -0.30f + bobY + swingTy, -0.86f + swingTz,
            -0.22f + swingRx, 0.48f + swingRy, -0.14f + swingRz
        );
        pushSolidBox(xf, -0.026f, 0.026f, -0.22f, 0.28f, -0.026f, 0.026f, 0.54f * L, 0.36f * L, 0.18f * L);
        pushSolidBox(xf, -0.034f, 0.034f,  0.22f, 0.31f, -0.18f,  0.18f,  hr, hg, hb);
        pushSolidBox(xf, -0.028f, 0.028f,  0.15f, 0.24f, -0.25f, -0.16f,  hr * 0.92f, hg * 0.92f, hb * 0.92f);
        pushSolidBox(xf, -0.028f, 0.028f,  0.15f, 0.24f,  0.16f,  0.25f,  hr * 0.92f, hg * 0.92f, hb * 0.92f);
        flushItemBatch(fpProj, false, false);
        return;
    }

    if (BlockRegistry::isFood(player.heldBlockId)) {
        auto xf = makeTransform(
            0.43f + bobX + swingTx, -0.28f + bobY + swingTy, -0.86f + swingTz,
            0.22f + swingRx, 0.55f + swingRy, -0.08f + swingRz
        );
        if (player.heldBlockId == ITEM_APPLE) {
            pushSolidBox(xf, -0.115f, 0.115f, -0.11f, 0.11f, -0.115f, 0.115f, 0.88f * L, 0.16f * L, 0.18f * L);
            pushSolidBox(xf, -0.018f, 0.018f,  0.11f, 0.19f, -0.018f, 0.018f, 0.42f * L, 0.26f * L, 0.12f * L);
            pushSolidBox(xf,  0.015f, 0.095f,  0.12f, 0.17f, -0.022f, 0.022f, 0.26f * L, 0.72f * L, 0.24f * L);
        } else {
            pushSolidBox(xf, -0.13f, 0.13f, -0.065f, 0.075f, -0.145f, 0.145f, 0.74f * L, 0.39f * L, 0.19f * L);
            pushSolidBox(xf, -0.04f, 0.04f, -0.03f,  0.04f,  -0.19f, -0.13f,  0.94f * L, 0.91f * L, 0.84f * L);
        }
        flushItemBatch(fpProj, false, false);
        return;
    }

    if (player.heldBlockId == ITEM_COAL || player.heldBlockId == ITEM_IRON_INGOT) {
        auto xf = makeTransform(
            0.44f + bobX + swingTx, -0.29f + bobY + swingTy, -0.88f + swingTz,
            0.26f + swingRx, 0.62f + swingRy, -0.12f + swingRz
        );
        if (player.heldBlockId == ITEM_COAL) {
            pushSolidBox(xf, -0.11f, 0.11f, -0.09f, 0.10f, -0.11f, 0.11f, 0.20f * L, 0.22f * L, 0.26f * L);
            pushSolidBox(xf, -0.07f, 0.09f,  0.06f, 0.13f, -0.08f, 0.08f, 0.28f * L, 0.30f * L, 0.35f * L);
        } else {
            pushSolidBox(xf, -0.08f, 0.08f, -0.045f, 0.055f, -0.17f, 0.17f, 0.78f * L, 0.82f * L, 0.88f * L);
            pushSolidBox(xf, -0.065f, 0.065f, 0.045f, 0.075f, -0.14f, 0.14f, 0.92f * L, 0.95f * L, 0.98f * L);
        }
        flushItemBatch(fpProj, false, false);
        return;
    }

    if (BlockRegistry::isArmor(player.heldBlockId)) {
        const int t = BlockRegistry::armorTierOf(player.heldBlockId);
        const float ar = (t == 4 ? 0.22f : (t == 3 ? 0.96f : (t == 2 ? 0.78f : 0.62f))) * L;
        const float ag = (t == 4 ? 0.88f : (t == 3 ? 0.78f : (t == 2 ? 0.82f : 0.39f))) * L;
        const float ab = (t == 4 ? 0.90f : (t == 3 ? 0.18f : (t == 2 ? 0.86f : 0.20f))) * L;
        auto xf = makeTransform(
            0.44f + bobX + swingTx, -0.29f + bobY + swingTy, -0.88f + swingTz,
            0.16f + swingRx, 0.56f + swingRy, -0.06f + swingRz
        );
        // Model baju perisai 3D di tangan
        pushSolidBox(xf, -0.13f, 0.13f, -0.13f, 0.13f, -0.06f, 0.06f, ar, ag, ab);
        pushSolidBox(xf, -0.19f, -0.11f, 0.02f, 0.13f, -0.065f, 0.065f, ar * 0.92f, ag * 0.92f, ab * 0.92f);
        pushSolidBox(xf,  0.11f,  0.19f, 0.02f, 0.13f, -0.065f, 0.065f, ar * 0.92f, ag * 0.92f, ab * 0.92f);
        flushItemBatch(fpProj, false, false);
        return;
    }

    if (player.heldBlockId == ITEM_BUCKET_EMPTY || player.heldBlockId == ITEM_BUCKET_WATER) {
        auto xf = makeTransform(
            0.44f + bobX + swingTx, -0.29f + bobY + swingTy, -0.88f + swingTz,
            0.28f + swingRx, 0.52f + swingRy, -0.08f + swingRz
        );
        pushSolidBox(xf, -0.125f, 0.125f, -0.13f, 0.12f, -0.125f, 0.125f, 0.66f * L, 0.70f * L, 0.76f * L);
        pushSolidBox(xf, -0.105f, 0.105f,  0.11f, 0.13f, -0.105f, 0.105f,
            player.heldBlockId == ITEM_BUCKET_WATER ? 0.16f * L : 0.24f * L,
            player.heldBlockId == ITEM_BUCKET_WATER ? 0.56f * L : 0.27f * L,
            player.heldBlockId == ITEM_BUCKET_WATER ? 0.96f * L : 0.32f * L
        );
        flushItemBatch(fpProj, false, false);
        return;
    }

    if (player.heldBlockId == BLK_TORCH) {
        const float flicker = 0.90f + 0.14f * std::sin(elapsedSec * 10.5f);
        auto xf = makeTransform(
            0.43f + bobX + swingTx,
            -0.28f + bobY + swingTy,
            -0.84f + swingTz,
            -0.16f + swingRx,
            0.28f + swingRy,
            -0.16f + swingRz
        );
        pushSolidBox(xf, -0.042f, 0.042f, -0.24f, 0.14f, -0.042f, 0.042f, 0.54f * L, 0.37f * L, 0.20f * L);
        pushSolidBox(xf, -0.056f, 0.056f,  0.14f, 0.14f + 0.13f * flicker, -0.056f, 0.056f, 1.0f, 0.78f, 0.20f);
        flushItemBatch(fpProj, false, false);
        return;
    }

    auto xf = makeTransform(
        0.45f + bobX + swingTx,
        -0.27f + bobY + swingTy,
        -0.92f + swingTz,
        0.18f + swingRx,
        0.72f + swingRy,
        -0.06f + swingRz
    );

    constexpr float hs = 0.175f;
    float c[8][3];
    xf(-hs, -hs, -hs, c[0][0], c[0][1], c[0][2]);
    xf( hs, -hs, -hs, c[1][0], c[1][1], c[1][2]);
    xf( hs,  hs, -hs, c[2][0], c[2][1], c[2][2]);
    xf(-hs,  hs, -hs, c[3][0], c[3][1], c[3][2]);
    xf(-hs, -hs,  hs, c[4][0], c[4][1], c[4][2]);
    xf( hs, -hs,  hs, c[5][0], c[5][1], c[5][2]);
    xf( hs,  hs,  hs, c[6][0], c[6][1], c[6][2]);
    xf(-hs,  hs,  hs, c[7][0], c[7][1], c[7][2]);

    auto pushTexFace = [&](int i0, int i1, int i2, int i3, int faceDir, float sh) {
        const uint8_t tile = BlockRegistry::tileForFace(player.heldBlockId, faceDir);
        const float tx = static_cast<float>(tile & 15);
        const float ty = static_cast<float>(tile >> 4);
        constexpr float kPad = 0.0015f;
        const float u0 = tx / 16.0f + kPad;
        const float u1 = (tx + 1.0f) / 16.0f - kPad;
        const float v0 = ty / 16.0f + kPad;
        const float v1 = (ty + 1.0f) / 16.0f - kPad;
        const float col = L * sh;
        itemVerts_.push_back({c[i0][0], c[i0][1], c[i0][2], col, col, col, u0, v1});
        itemVerts_.push_back({c[i1][0], c[i1][1], c[i1][2], col, col, col, u1, v1});
        itemVerts_.push_back({c[i2][0], c[i2][1], c[i2][2], col, col, col, u1, v0});
        itemVerts_.push_back({c[i0][0], c[i0][1], c[i0][2], col, col, col, u0, v1});
        itemVerts_.push_back({c[i2][0], c[i2][1], c[i2][2], col, col, col, u1, v0});
        itemVerts_.push_back({c[i3][0], c[i3][1], c[i3][2], col, col, col, u0, v0});
    };

    pushTexFace(7, 6, 2, 3, FACE_POS_Y, 1.00f);
    pushTexFace(0, 1, 5, 4, FACE_NEG_Y, 0.58f);
    pushTexFace(4, 5, 6, 7, FACE_POS_Z, 0.86f);
    pushTexFace(1, 0, 3, 2, FACE_NEG_Z, 0.82f);
    pushTexFace(5, 1, 2, 6, FACE_POS_X, 0.74f);
    pushTexFace(0, 4, 7, 3, FACE_NEG_X, 0.70f);

    flushItemBatch(fpProj, true, BlockRegistry::isTranslucent(player.heldBlockId));
}

void GlRenderer::render(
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
) {
    const SkyEnvironment env = SkyRenderer::evaluateEnvironment(timeOfDay, elapsedSec);

    // Kabus biru lembut apabila mata kamera menyelam di bawah permukaan air
    const float bgR = underwater ? (0.08f * env.skyBrightness + 0.03f) : env.skyR;
    const float bgG = underwater ? (0.28f * env.skyBrightness + 0.07f) : env.skyG;
    const float bgB = underwater ? (0.54f * env.skyBrightness + 0.14f) : env.skyB;
    const float activeFogNear = underwater ? 3.5f : fogNear_;
    const float activeFogFar = underwater ? 18.0f : fogFar_;

    glClearColor(bgR, bgG, bgB, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // Pas 0: Langit, Bintang, Matahari & Bulan (disembunyikan semasa menyelam)
    if (!underwater) {
        sky_.render(rotOnlyVp, timeOfDay, env);
    }

    lastStats_.uploadedChunks = static_cast<int>(chunkMeshes_.size());
    lastStats_.drawnChunks = 0;
    lastStats_.drawnQuads = 0;

    if (program_ == 0 || sharedIbo_ == 0 || chunkMeshes_.empty()) {
        return;
    }

    FrustumPlane frustum[6];
    extractFrustumPlanes(viewProj, frustum);

    visibleScratch_.clear();
    if (visibleScratch_.capacity() < chunkMeshes_.size()) {
        visibleScratch_.reserve(chunkMeshes_.size());
    }
    for (const auto& kv : chunkMeshes_) {
        const ChunkGpuEntry& entry = kv.second;
        if (isChunkVisible(frustum, entry.cx, entry.cz, entry.maxY)) {
            visibleScratch_.push_back(&entry);
        }
    }

    lastStats_.drawnChunks = static_cast<int>(visibleScratch_.size());
    if (visibleScratch_.empty()) {
        return;
    }

    glUseProgram(program_);
    glUniformMatrix4fv(uniVp_, 1, GL_FALSE, viewProj);
    glUniform3f(uniCamPos_, camX, camY, camZ);
    glUniform3f(uniFogColor_, bgR, bgG, bgB);
    glUniform2f(uniFogRange_, activeFogNear, activeFogFar);
    glUniform1f(uniSkyBrightness_, env.skyBrightness);
    glUniform3f(uniSkyTint_, env.skyTintR, env.skyTintG, env.skyTintB);
    glUniform3f(uniBlockTint_, env.blockTintR, env.blockTintG, env.blockTintB);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, atlasTex_);
    glUniform1i(uniAtlas_, 0);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sharedIbo_);
    glEnableVertexAttribArray(static_cast<GLuint>(attrLocalPos_));
    glEnableVertexAttribArray(static_cast<GLuint>(attrShade_));
    glEnableVertexAttribArray(static_cast<GLuint>(attrSkyLight_));
    glEnableVertexAttribArray(static_cast<GLuint>(attrBlockLight_));
    glEnableVertexAttribArray(static_cast<GLuint>(attrUv_));

    // Pas 1: Blok legap & cutout
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    for (const ChunkGpuEntry* entry : visibleScratch_) {
        if (entry->opaqueQuads <= 0) continue;
        glUniform3f(
            uniChunkOrigin_,
            static_cast<float>(entry->cx * kChunkSizeX),
            0.0f,
            static_cast<float>(entry->cz * kChunkSizeZ)
        );
        drawQuadBuffer(entry->opaqueVbo, entry->opaqueQuads);
        lastStats_.drawnQuads += entry->opaqueQuads;
    }

    // Pas 2: Blok air lutsinar
    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    for (const ChunkGpuEntry* entry : visibleScratch_) {
        if (entry->transQuads <= 0) continue;
        glUniform3f(
            uniChunkOrigin_,
            static_cast<float>(entry->cx * kChunkSizeX),
            0.0f,
            static_cast<float>(entry->cz * kChunkSizeZ)
        );
        drawQuadBuffer(entry->transVbo, entry->transQuads);
        lastStats_.drawnQuads += entry->transQuads;
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);

    glDisableVertexAttribArray(static_cast<GLuint>(attrLocalPos_));
    glDisableVertexAttribArray(static_cast<GLuint>(attrShade_));
    glDisableVertexAttribArray(static_cast<GLuint>(attrSkyLight_));
    glDisableVertexAttribArray(static_cast<GLuint>(attrBlockLight_));
    glDisableVertexAttribArray(static_cast<GLuint>(attrUv_));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);

    // Pas 3: Hidupan 3D berkotak (Mob), TNT berfius & Watak Pemain 3rd Person (1 draw call)
    mobRenderer_.render(
        viewProj, camX, camY, camZ,
        bgR, bgG, bgB,
        activeFogNear, activeFogFar,
        mobs, tnts, player
    );

    // Pas 3b: Blok / Obor yang dipegang watak pemain dalam mod 3rd Person
    drawHeldItemPass(viewProj, player, elapsedSec);

    // Pas 4: Obor 3D berkelip & Tanglung 3D
    drawTorches(viewProj, elapsedSec);
    drawLanterns(viewProj);

    // Pas 5: Kotak garisan luar blok sasaran
    drawSelectionBox(viewProj, selection, env.skyBrightness);

    // Pas 6: Tangan / Blok dipegang mod First-Person (tidak pernah menembusi dinding)
    drawFirstPersonOverlay(player, elapsedSec);
}

void GlRenderer::shutdown() {
    sky_.shutdown();
    mobRenderer_.shutdown();
    clearChunkMeshes();
    if (sharedIbo_ != 0) {
        glDeleteBuffers(1, &sharedIbo_);
        sharedIbo_ = 0;
    }
    if (torchVbo_ != 0) {
        glDeleteBuffers(1, &torchVbo_);
        torchVbo_ = 0;
    }
    if (lineVbo_ != 0) {
        glDeleteBuffers(1, &lineVbo_);
        lineVbo_ = 0;
    }
    if (atlasTex_ != 0) {
        glDeleteTextures(1, &atlasTex_);
        atlasTex_ = 0;
    }
    if (program_ != 0) {
        glDeleteProgram(program_);
        program_ = 0;
    }
    if (torchProgram_ != 0) {
        glDeleteProgram(torchProgram_);
        torchProgram_ = 0;
    }
    if (lineProgram_ != 0) {
        glDeleteProgram(lineProgram_);
        lineProgram_ = 0;
    }
    if (itemVbo_ != 0) {
        glDeleteBuffers(1, &itemVbo_);
        itemVbo_ = 0;
    }
    if (itemProgram_ != 0) {
        glDeleteProgram(itemProgram_);
        itemProgram_ = 0;
    }
    itemVerts_.clear();
    torchVertCount_ = 0;
    lanternVertCount_ = 0;
}

GLuint GlRenderer::compileShader(GLenum type, const char* source) {
    GLuint shader = glCreateShader(type);
    if (shader == 0) return 0;

    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint compiled = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (!compiled) {
        char logBuf[512];
        glGetShaderInfoLog(shader, sizeof(logBuf), nullptr, logBuf);
        KM_LOGE("Shader compile error: %s", logBuf);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

GLuint GlRenderer::linkProgram(const char* vertSrc, const char* fragSrc) {
    GLuint vs = compileShader(GL_VERTEX_SHADER, vertSrc);
    if (vs == 0) return 0;

    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fragSrc);
    if (fs == 0) {
        glDeleteShader(vs);
        return 0;
    }

    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);

    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint linked = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (!linked) {
        char logBuf[512];
        glGetProgramInfoLog(prog, sizeof(logBuf), nullptr, logBuf);
        KM_LOGE("Program link error: %s", logBuf);
        glDeleteProgram(prog);
        return 0;
    }
    return prog;
}

} // namespace km
