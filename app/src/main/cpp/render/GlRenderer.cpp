#include "render/GlRenderer.h"
#include "core/AndroidLog.h"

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
    }

    lineProgram_ = linkProgram(kLineVertexShaderSrc, kLineFragmentShaderSrc);
    if (lineProgram_ != 0) {
        lineAttrPos_ = glGetAttribLocation(lineProgram_, "aPos");
        lineUniVp_ = glGetUniformLocation(lineProgram_, "uVp");
        lineUniBoxMin_ = glGetUniformLocation(lineProgram_, "uBoxMin");
        lineUniColor_ = glGetUniformLocation(lineProgram_, "uColor");
        createSelectionBoxVbo();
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

void GlRenderer::render(
    const float viewProj[16],
    const float rotOnlyVp[16],
    float camX, float camY, float camZ,
    float timeOfDay,
    float elapsedSec,
    const TargetSelection& selection,
    const std::vector<MobEntity>& mobs,
    const std::vector<PrimedTnt>& tnts,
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

    // Pas 3: Hidupan 3D berkotak (Mob) & TNT berfius (1 draw call tunggal)
    mobRenderer_.render(
        viewProj, camX, camY, camZ,
        bgR, bgG, bgB,
        activeFogNear, activeFogFar,
        mobs, tnts
    );

    // Pas 4: Obor 3D berkelip
    drawTorches(viewProj, elapsedSec);

    // Pas 5: Kotak garisan luar blok sasaran
    drawSelectionBox(viewProj, selection, env.skyBrightness);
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
    torchVertCount_ = 0;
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
