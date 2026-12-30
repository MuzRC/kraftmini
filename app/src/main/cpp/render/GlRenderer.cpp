#include "render/GlRenderer.h"
#include "core/AndroidLog.h"

#include <cstdlib>
#include <cstdint>
#include <vector>

namespace km {

namespace {

const char* kVertexShaderSrc = R"(
attribute vec3 aPos;
attribute vec2 aUv;
attribute float aShade;
uniform mat4 uVp;
varying vec2 vUv;
varying float vShade;
void main() {
    vUv = aUv;
    vShade = aShade;
    gl_Position = uVp * vec4(aPos, 1.0);
}
)";

const char* kFragmentShaderSrc = R"(
precision mediump float;
uniform sampler2D uAtlas;
varying vec2 vUv;
varying float vShade;
void main() {
    vec4 tex = texture2D(uAtlas, vUv);
    if (tex.a < 0.25) {
        discard;
    }
    gl_FragColor = vec4(tex.rgb * vShade, tex.a);
}
)";

struct VoxelVertex {
    float x, y, z;
    float u, v;
    float shade;
};

enum BlockId : uint8_t {
    BLK_AIR = 0,
    BLK_GRASS = 1,
    BLK_DIRT = 2,
    BLK_STONE = 3,
    BLK_COBBLE = 4,
    BLK_PLANKS = 5,
    BLK_LOG = 6,
    BLK_LEAVES = 7,
    BLK_SAND = 8,
    BLK_BRICKS = 9,
    BLK_GLASS = 10,
    BLK_WATER = 11,
    BLK_GOLD = 12,
    BLK_DIAMOND_ORE = 13
};

// Arah muka: 0=+Y(Atas), 1=-Y(Bawah), 2=+Z(Depan), 3=-Z(Belakang), 4=+X(Kanan), 5=-X(Kiri)
int tileIndexForFace(uint8_t blockId, int faceDir) {
    switch (blockId) {
        case BLK_GRASS:
            if (faceDir == 0) return 0; // grass top
            if (faceDir == 1) return 2; // dirt bottom
            return 1;                   // grass side
        case BLK_DIRT:        return 2;
        case BLK_STONE:       return 3;
        case BLK_COBBLE:      return 4;
        case BLK_PLANKS:      return 5;
        case BLK_LOG:         return (faceDir == 0 || faceDir == 1) ? 7 : 6;
        case BLK_LEAVES:      return 8;
        case BLK_SAND:        return 9;
        case BLK_BRICKS:      return 10;
        case BLK_GLASS:       return 11;
        case BLK_WATER:       return 12;
        case BLK_GOLD:        return 14;
        case BLK_DIAMOND_ORE: return 15;
        default:              return 3;
    }
}

bool isTransparent(uint8_t blockId) {
    return blockId == BLK_AIR || blockId == BLK_GLASS || blockId == BLK_LEAVES || blockId == BLK_WATER;
}

void pushFace(
    std::vector<VoxelVertex>& out,
    float x, float y, float z,
    int faceDir,
    int tileIdx
) {
    constexpr float kGrid = 16.0f;
    constexpr float kPad = 0.0012f; // Elak garisan bocor tekstur pada GPU Mali lama
    const int tx = tileIdx % 16;
    const int ty = tileIdx / 16;

    const float u0 = (static_cast<float>(tx) / kGrid) + kPad;
    const float u1 = (static_cast<float>(tx + 1) / kGrid) - kPad;
    const float v0 = (static_cast<float>(ty) / kGrid) + kPad;
    const float v1 = (static_cast<float>(ty + 1) / kGrid) - kPad;

    float shade = 1.0f;
    VoxelVertex bl{}, br{}, tr{}, tl{};

    switch (faceDir) {
        case 0: // +Y Atas
            shade = 1.00f;
            bl = {x,     y + 1, z + 1, u0, v1, shade};
            br = {x + 1, y + 1, z + 1, u1, v1, shade};
            tr = {x + 1, y + 1, z,     u1, v0, shade};
            tl = {x,     y + 1, z,     u0, v0, shade};
            break;
        case 1: // -Y Bawah
            shade = 0.56f;
            bl = {x,     y, z,     u0, v1, shade};
            br = {x + 1, y, z,     u1, v1, shade};
            tr = {x + 1, y, z + 1, u1, v0, shade};
            tl = {x,     y, z + 1, u0, v0, shade};
            break;
        case 2: // +Z Depan
            shade = 0.84f;
            bl = {x,     y,     z + 1, u0, v1, shade};
            br = {x + 1, y,     z + 1, u1, v1, shade};
            tr = {x + 1, y + 1, z + 1, u1, v0, shade};
            tl = {x,     y + 1, z + 1, u0, v0, shade};
            break;
        case 3: // -Z Belakang
            shade = 0.80f;
            bl = {x + 1, y,     z, u0, v1, shade};
            br = {x,     y,     z, u1, v1, shade};
            tr = {x,     y + 1, z, u1, v0, shade};
            tl = {x + 1, y + 1, z, u0, v0, shade};
            break;
        case 4: // +X Kanan
            shade = 0.72f;
            bl = {x + 1, y,     z + 1, u0, v1, shade};
            br = {x + 1, y,     z,     u1, v1, shade};
            tr = {x + 1, y + 1, z,     u1, v0, shade};
            tl = {x + 1, y + 1, z + 1, u0, v0, shade};
            break;
        case 5: // -X Kiri
        default:
            shade = 0.68f;
            bl = {x, y,     z,     u0, v1, shade};
            br = {x, y,     z + 1, u1, v1, shade};
            tr = {x, y + 1, z + 1, u1, v0, shade};
            tl = {x, y + 1, z,     u0, v0, shade};
            break;
    }

    out.push_back(bl);
    out.push_back(br);
    out.push_back(tr);
    out.push_back(bl);
    out.push_back(tr);
    out.push_back(tl);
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
    KM_LOGI("OpenGL ES 2.0 initialized (Phase 2): %s", gpuInfo_.c_str());

    program_ = linkProgram(kVertexShaderSrc, kFragmentShaderSrc);
    if (program_ == 0) {
        KM_LOGE("Failed to link textured GLES2 shader program");
        return false;
    }

    attrPos_ = glGetAttribLocation(program_, "aPos");
    attrUv_ = glGetAttribLocation(program_, "aUv");
    attrShade_ = glGetAttribLocation(program_, "aShade");
    uniVp_ = glGetUniformLocation(program_, "uVp");
    uniAtlas_ = glGetUniformLocation(program_, "uAtlas");

    createFallbackAtlas();
    buildTestDioramaMesh();

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    return true;
}

void GlRenderer::resize(int width, int height) {
    viewportW_ = width > 0 ? width : 1;
    viewportH_ = height > 0 ? height : 1;
    glViewport(0, 0, viewportW_, viewportH_);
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

    KM_LOGI("Uploaded texture atlas (%dx%d)", width, height);
    return true;
}

void GlRenderer::createFallbackAtlas() {
    const uint8_t fallback[16] = {
        255, 255, 255, 255,  200, 200, 200, 255,
        200, 200, 200, 255,  255, 255, 255, 255
    };
    uploadTextureAtlas(fallback, 2, 2);
}

void GlRenderer::buildTestDioramaMesh() {
    // Grid mini 13x10x13 untuk ujian tekstur, kamera & kawalan sentuh Fasa 2
    constexpr int kW = 13;
    constexpr int kH = 10;
    constexpr int kD = 13;
    constexpr int kHalfX = kW / 2;
    constexpr int kHalfZ = kD / 2;

    std::vector<uint8_t> grid(kW * kH * kD, BLK_AIR);
    auto at = [&](int x, int y, int z) -> uint8_t& {
        return grid[(y * kD + z) * kW + x];
    };
    auto get = [&](int x, int y, int z) -> uint8_t {
        if (x < 0 || x >= kW || y < 0 || y >= kH || z < 0 || z >= kD) return BLK_AIR;
        return grid[(y * kD + z) * kW + x];
    };

    // Tapak pulau (batu + tanah + rumput)
    for (int z = 0; z < kD; ++z) {
        for (int x = 0; x < kW; ++x) {
            at(x, 0, z) = ((x + z) % 5 == 0) ? BLK_DIAMOND_ORE : BLK_STONE;
            at(x, 1, z) = BLK_DIRT;
            at(x, 2, z) = BLK_GRASS;
        }
    }

    // Kolam air kecil + tebing pasir di sudut hadapan kiri
    for (int z = 7; z <= 10; ++z) {
        for (int x = 1; x <= 4; ++x) {
            at(x, 2, z) = (x == 1 || x == 4 || z == 7 || z == 10) ? BLK_SAND : BLK_WATER;
        }
    }

    // Pokok oak di sebelah kiri belakang
    const int tx = 3;
    const int tz = 3;
    for (int y = 3; y <= 6; ++y) {
        at(tx, y, tz) = BLK_LOG;
    }
    for (int dy = 5; dy <= 7; ++dy) {
        const int radius = (dy == 7) ? 1 : 2;
        for (int dz = -radius; dz <= radius; ++dz) {
            for (int dx = -radius; dx <= radius; ++dx) {
                if (dy == 5 && (dx == 0 && dz == 0)) continue;
                if (dy == 6 && (dx == 0 && dz == 0)) continue;
                if (radius == 2 && (std::abs(dx) == 2 && std::abs(dz) == 2)) continue;
                at(tx + dx, dy, tz + dz) = BLK_LEAVES;
            }
        }
    }
    at(tx, 8, tz) = BLK_LEAVES;

    // Pondok ujian kecil (bata, papan kayu, tingkap kaca & blok emas) di sebelah kanan
    for (int z = 2; z <= 6; ++z) {
        for (int x = 7; x <= 11; ++x) {
            at(x, 2, z) = BLK_COBBLE;
            const bool edge = (x == 7 || x == 11 || z == 2 || z == 6);
            if (edge) {
                at(x, 3, z) = BLK_BRICKS;
                at(x, 4, z) = ((x == 9 && z == 6) || (x == 7 && z == 4)) ? BLK_GLASS : BLK_BRICKS;
                at(x, 5, z) = BLK_PLANKS;
            }
            at(x, 6, z) = BLK_PLANKS;
        }
    }
    // Pintu masuk ringkas di hadapan pondok
    at(9, 3, 6) = BLK_AIR;
    at(9, 4, 6) = BLK_AIR;
    // Blok emas & batu buntar pameran di tengah pulau
    at(6, 3, 7) = BLK_GOLD;
    at(6, 3, 8) = BLK_COBBLE;

    std::vector<VoxelVertex> opaqueVerts;
    std::vector<VoxelVertex> transVerts;
    opaqueVerts.reserve(8192);
    transVerts.reserve(1024);

    const int dirs[6][3] = {
        { 0,  1,  0}, // 0: +Y
        { 0, -1,  0}, // 1: -Y
        { 0,  0,  1}, // 2: +Z
        { 0,  0, -1}, // 3: -Z
        { 1,  0,  0}, // 4: +X
        {-1,  0,  0}  // 5: -X
    };

    for (int y = 0; y < kH; ++y) {
        for (int z = 0; z < kD; ++z) {
            for (int x = 0; x < kW; ++x) {
                const uint8_t blk = get(x, y, z);
                if (blk == BLK_AIR) continue;

                const bool blkTrans = isTransparent(blk);
                auto& target = blkTrans ? transVerts : opaqueVerts;

                for (int f = 0; f < 6; ++f) {
                    const uint8_t nb = get(x + dirs[f][0], y + dirs[f][1], z + dirs[f][2]);
                    bool visible = false;
                    if (blkTrans) {
                        visible = (nb == BLK_AIR) || (nb != blk && isTransparent(nb));
                    } else {
                        visible = isTransparent(nb);
                    }
                    if (visible) {
                        pushFace(
                            target,
                            static_cast<float>(x - kHalfX),
                            static_cast<float>(y - 2),
                            static_cast<float>(z - kHalfZ),
                            f,
                            tileIndexForFace(blk, f)
                        );
                    }
                }
            }
        }
    }

    // Gabung blok legap dahulu, diikuti blok lutsinar (air/kaca/daun)
    opaqueVerts.insert(opaqueVerts.end(), transVerts.begin(), transVerts.end());
    vertexCount_ = static_cast<GLsizei>(opaqueVerts.size());

    if (vbo_ == 0) {
        glGenBuffers(1, &vbo_);
    }
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(opaqueVerts.size() * sizeof(VoxelVertex)),
        opaqueVerts.data(),
        GL_STATIC_DRAW
    );
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    KM_LOGI("Diorama Fasa 2 mesh built: %d vertices", vertexCount_);
}

void GlRenderer::render(const float viewProj[16]) {
    glClearColor(0.47f, 0.73f, 0.99f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (program_ == 0 || vbo_ == 0 || vertexCount_ <= 0) {
        return;
    }

    glUseProgram(program_);
    glUniformMatrix4fv(uniVp_, 1, GL_FALSE, viewProj);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, atlasTex_);
    glUniform1i(uniAtlas_, 0);

    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    const GLsizei stride = static_cast<GLsizei>(sizeof(VoxelVertex));

    glEnableVertexAttribArray(static_cast<GLuint>(attrPos_));
    glVertexAttribPointer(
        static_cast<GLuint>(attrPos_), 3, GL_FLOAT, GL_FALSE, stride,
        reinterpret_cast<const void*>(0)
    );

    glEnableVertexAttribArray(static_cast<GLuint>(attrUv_));
    glVertexAttribPointer(
        static_cast<GLuint>(attrUv_), 2, GL_FLOAT, GL_FALSE, stride,
        reinterpret_cast<const void*>(3 * sizeof(float))
    );

    glEnableVertexAttribArray(static_cast<GLuint>(attrShade_));
    glVertexAttribPointer(
        static_cast<GLuint>(attrShade_), 1, GL_FLOAT, GL_FALSE, stride,
        reinterpret_cast<const void*>(5 * sizeof(float))
    );

    glDrawArrays(GL_TRIANGLES, 0, vertexCount_);

    glDisableVertexAttribArray(static_cast<GLuint>(attrPos_));
    glDisableVertexAttribArray(static_cast<GLuint>(attrUv_));
    glDisableVertexAttribArray(static_cast<GLuint>(attrShade_));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void GlRenderer::shutdown() {
    if (vbo_ != 0) {
        glDeleteBuffers(1, &vbo_);
        vbo_ = 0;
    }
    if (atlasTex_ != 0) {
        glDeleteTextures(1, &atlasTex_);
        atlasTex_ = 0;
    }
    if (program_ != 0) {
        glDeleteProgram(program_);
        program_ = 0;
    }
    vertexCount_ = 0;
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
