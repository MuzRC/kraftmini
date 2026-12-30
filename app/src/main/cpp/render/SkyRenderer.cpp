#include "render/SkyRenderer.h"
#include "core/AndroidLog.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace km {

namespace {

constexpr float kTwoPi = 6.2831853f;

inline float clamp01(float v) {
    return std::clamp(v, 0.0f, 1.0f);
}

inline float smoothstep(float edge0, float edge1, float x) {
    const float t = clamp01((x - edge0) / (edge1 - edge0));
    return t * t * (3.0f - 2.0f * t);
}

inline float lerp(float a, float b, float t) {
    return a + (b - a) * t;
}

const char* kQuadVertSrc = R"(
attribute vec2 aCorner;
uniform mat4 uVp;
uniform vec3 uCenter;
uniform vec3 uRight;
uniform vec3 uUp;
uniform float uSize;
void main() {
    vec3 pos = uCenter + (uRight * aCorner.x + uUp * aCorner.y) * uSize;
    gl_Position = uVp * vec4(pos, 1.0);
}
)";

const char* kQuadFragSrc = R"(
precision mediump float;
uniform vec4 uColor;
void main() {
    gl_FragColor = uColor;
}
)";

const char* kStarVertSrc = R"(
attribute vec3 aPos;
uniform mat4 uVp;
void main() {
    gl_Position = uVp * vec4(aPos, 1.0);
    gl_PointSize = 2.2;
}
)";

const char* kStarFragSrc = R"(
precision mediump float;
uniform vec4 uColor;
void main() {
    gl_FragColor = uColor;
}
)";

uint32_t nextRand(uint32_t& state) {
    state = state * 1664525u + 1013904223u;
    return state;
}

} // namespace

SkyRenderer::~SkyRenderer() {
    shutdown();
}

SkyEnvironment SkyRenderer::evaluateEnvironment(float timeOfDay, float elapsedSec) {
    SkyEnvironment env{};
    const float angle = timeOfDay * kTwoPi; // 0=fajar, 0.25=tengah hari, 0.5=senja, 0.75=malam
    const float sunH = std::sin(angle);
    env.sunHeight = sunH;

    const float dayFactor = smoothstep(-0.18f, 0.26f, sunH);
    const float sunsetPeak = clamp01(1.0f - (std::fabs(sunH) / 0.28f));
    const float sunsetBlend = sunsetPeak * sunsetPeak * 0.68f;

    // Warna langit siang & malam
    const float dayR = 0.49f, dayG = 0.75f, dayB = 0.99f;
    const float nightR = 0.04f, nightG = 0.07f, nightB = 0.16f;
    const float duskR = 0.97f, duskG = 0.55f, duskB = 0.28f;

    float sr = lerp(nightR, dayR, dayFactor);
    float sg = lerp(nightG, dayG, dayFactor);
    float sb = lerp(nightB, dayB, dayFactor);
    env.skyR = lerp(sr, duskR, sunsetBlend);
    env.skyG = lerp(sg, duskG, sunsetBlend);
    env.skyB = lerp(sb, duskB, sunsetBlend);

    // Kecerahan cahaya langit (malam kekal ~0.18 biru lembut supaya dunia masih nampak jelas)
    env.skyBrightness = lerp(0.18f, 1.00f, dayFactor);

    // Warna cahaya matahari / bulan
    float tr = lerp(0.56f, 1.00f, dayFactor);
    float tg = lerp(0.66f, 1.00f, dayFactor);
    float tb = lerp(0.95f, 0.98f, dayFactor);
    env.skyTintR = lerp(tr, 1.00f, sunsetBlend * 0.75f);
    env.skyTintG = lerp(tg, 0.76f, sunsetBlend * 0.75f);
    env.skyTintB = lerp(tb, 0.54f, sunsetBlend * 0.75f);

    // Kelipan lembut untuk cahaya obor / glowstone warna jingga hangat
    const float flicker = 0.96f + 0.04f * std::sin(elapsedSec * 7.3f) +
                          0.025f * std::sin(elapsedSec * 13.7f);
    env.blockTintR = 1.00f * flicker;
    env.blockTintG = 0.84f * flicker;
    env.blockTintB = 0.54f * flicker;

    env.starAlpha = clamp01((0.28f - dayFactor) / 0.28f);
    return env;
}

bool SkyRenderer::init() {
    shutdown();

    quadProgram_ = linkProgram(kQuadVertSrc, kQuadFragSrc);
    if (quadProgram_ == 0) {
        KM_LOGE("Failed to link SkyRenderer quad shader");
        return false;
    }
    quadAttrPos_ = glGetAttribLocation(quadProgram_, "aCorner");
    quadUniVp_ = glGetUniformLocation(quadProgram_, "uVp");
    quadUniCenter_ = glGetUniformLocation(quadProgram_, "uCenter");
    quadUniRight_ = glGetUniformLocation(quadProgram_, "uRight");
    quadUniUp_ = glGetUniformLocation(quadProgram_, "uUp");
    quadUniSize_ = glGetUniformLocation(quadProgram_, "uSize");
    quadUniColor_ = glGetUniformLocation(quadProgram_, "uColor");

    starProgram_ = linkProgram(kStarVertSrc, kStarFragSrc);
    if (starProgram_ != 0) {
        starAttrPos_ = glGetAttribLocation(starProgram_, "aPos");
        starUniVp_ = glGetUniformLocation(starProgram_, "uVp");
        starUniColor_ = glGetUniformLocation(starProgram_, "uColor");
        createStarVbo();
    }

    createQuadVbo();
    return true;
}

void SkyRenderer::createQuadVbo() {
    const float corners[12] = {
        -1.0f, -1.0f,
         1.0f, -1.0f,
         1.0f,  1.0f,
        -1.0f, -1.0f,
         1.0f,  1.0f,
        -1.0f,  1.0f
    };
    glGenBuffers(1, &quadVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(corners), corners, GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void SkyRenderer::createStarVbo() {
    uint32_t rng = 0x9E3779B9u;
    std::vector<float> pts;
    const int target = 120;
    pts.reserve(target * 3);

    for (int i = 0; i < target; ++i) {
        const float u = (static_cast<float>(nextRand(rng) & 0xFFFFu) / 65535.0f) * 2.0f - 1.0f;
        const float v = (static_cast<float>(nextRand(rng) & 0xFFFFu) / 65535.0f) * 2.0f - 1.0f;
        const float w = (static_cast<float>(nextRand(rng) & 0xFFFFu) / 65535.0f) * 2.0f - 1.0f;
        const float len = std::sqrt(u * u + v * v + w * w);
        if (len < 0.05f) continue;
        // Letak bintang di kubah langit dengan radius 20 unit
        const float r = 20.0f / len;
        pts.push_back(u * r);
        pts.push_back(std::fabs(v * r)); // Bahagian atas ufuk
        pts.push_back(w * r);
    }

    starCount_ = static_cast<int>(pts.size() / 3);
    glGenBuffers(1, &starVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, starVbo_);
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(pts.size() * sizeof(float)),
        pts.data(),
        GL_STATIC_DRAW
    );
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void SkyRenderer::render(const float rotOnlyVp[16], float timeOfDay, const SkyEnvironment& env) const {
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE); // Pastikan matahari & bulan sentiasa nampak dari kedua-dua arah orbit
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // 1. Bintang waktu malam
    if (env.starAlpha > 0.02f && starProgram_ != 0 && starVbo_ != 0 && starCount_ > 0) {
        glUseProgram(starProgram_);
        glUniformMatrix4fv(starUniVp_, 1, GL_FALSE, rotOnlyVp);
        glUniform4f(starUniColor_, 0.94f, 0.96f, 1.0f, env.starAlpha * 0.92f);

        glBindBuffer(GL_ARRAY_BUFFER, starVbo_);
        glEnableVertexAttribArray(static_cast<GLuint>(starAttrPos_));
        glVertexAttribPointer(
            static_cast<GLuint>(starAttrPos_), 3, GL_FLOAT, GL_FALSE, 0,
            reinterpret_cast<const void*>(0)
        );
        glDrawArrays(GL_POINTS, 0, starCount_);
        glDisableVertexAttribArray(static_cast<GLuint>(starAttrPos_));
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    // 2. Matahari & Bulan segi empat tepat gaya voxel klasik
    if (quadProgram_ != 0 && quadVbo_ != 0) {
        const float angle = timeOfDay * kTwoPi;
        const float cosA = std::cos(angle);
        const float sinA = std::sin(angle);

        // Orbit timur-barat atas paksi X-Y dengan sedikit condong Z
        const float dist = 20.0f;
        const float sx = cosA * dist;
        const float sy = sinA * dist;
        const float sz = -5.0f;

        // Vektor tangent 'up' & 'right' supaya quad sentiasa menghadap ke asal
        const float upX = -sinA;
        const float upY = cosA;
        const float upZ = 0.0f;

        const float rx = 0.0f;
        const float ry = 0.0f;
        const float rz = 1.0f;

        glUseProgram(quadProgram_);
        glUniformMatrix4fv(quadUniVp_, 1, GL_FALSE, rotOnlyVp);
        glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
        glEnableVertexAttribArray(static_cast<GLuint>(quadAttrPos_));
        glVertexAttribPointer(
            static_cast<GLuint>(quadAttrPos_), 2, GL_FLOAT, GL_FALSE, 0,
            reinterpret_cast<const void*>(0)
        );

        // Halo matahari lembut + teras matahari
        glUniform3f(quadUniCenter_, sx, sy, sz);
        glUniform3f(quadUniRight_, rx, ry, rz);
        glUniform3f(quadUniUp_, upX, upY, upZ);
        glUniform1f(quadUniSize_, 3.0f);
        glUniform4f(quadUniColor_, 1.0f, 0.90f, 0.55f, 0.25f);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        glUniform1f(quadUniSize_, 1.65f);
        glUniform4f(quadUniColor_, 1.0f, 0.98f, 0.80f, 1.0f);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        // Bulan bertentangan 180 darjah
        glUniform3f(quadUniCenter_, -sx, -sy, -sz);
        glUniform1f(quadUniSize_, 2.3f);
        glUniform4f(quadUniColor_, 0.72f, 0.82f, 1.0f, 0.20f);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        glUniform1f(quadUniSize_, 1.35f);
        glUniform4f(quadUniColor_, 0.92f, 0.95f, 1.0f, 0.98f);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        glDisableVertexAttribArray(static_cast<GLuint>(quadAttrPos_));
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}

void SkyRenderer::shutdown() {
    if (quadVbo_ != 0) {
        glDeleteBuffers(1, &quadVbo_);
        quadVbo_ = 0;
    }
    if (starVbo_ != 0) {
        glDeleteBuffers(1, &starVbo_);
        starVbo_ = 0;
    }
    if (quadProgram_ != 0) {
        glDeleteProgram(quadProgram_);
        quadProgram_ = 0;
    }
    if (starProgram_ != 0) {
        glDeleteProgram(starProgram_);
        starProgram_ = 0;
    }
    starCount_ = 0;
}

GLuint SkyRenderer::compileShader(GLenum type, const char* src) const {
    GLuint shader = glCreateShader(type);
    if (shader == 0) return 0;
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);
    GLint compiled = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (!compiled) {
        char logBuf[512];
        glGetShaderInfoLog(shader, sizeof(logBuf), nullptr, logBuf);
        KM_LOGE("SkyRenderer shader error: %s", logBuf);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

GLuint SkyRenderer::linkProgram(const char* vertSrc, const char* fragSrc) const {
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
        KM_LOGE("SkyRenderer link error: %s", logBuf);
        glDeleteProgram(prog);
        return 0;
    }
    return prog;
}

} // namespace km
