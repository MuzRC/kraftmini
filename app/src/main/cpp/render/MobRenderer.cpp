#include "render/MobRenderer.h"
#include "core/AndroidLog.h"

#include <algorithm>
#include <cmath>

namespace km {

namespace {

const char* kMobVertSrc = R"(
attribute vec3 aPos;
attribute vec3 aColor;

uniform mat4 uVp;
uniform vec3 uCamPos;

varying vec3 vColor;
varying float vDist;

void main() {
    vColor = aColor;
    vec3 d = aPos - uCamPos;
    vDist = length(d.xz);
    gl_Position = uVp * vec4(aPos, 1.0);
}
)";

const char* kMobFragSrc = R"(
precision mediump float;

uniform vec3 uFogColor;
uniform vec2 uFogRange;

varying vec3 vColor;
varying float vDist;

void main() {
    float fogFactor = clamp((vDist - uFogRange.x) / max(uFogRange.y - uFogRange.x, 1.0), 0.0, 1.0);
    vec3 finalRgb = mix(vColor, uFogColor, fogFactor);
    gl_FragColor = vec4(finalRgb, 1.0);
}
)";

} // namespace

MobRenderer::~MobRenderer() {
    shutdown();
}

bool MobRenderer::init() {
    shutdown();
    program_ = linkProgram(kMobVertSrc, kMobFragSrc);
    if (program_ == 0) {
        KM_LOGE("Failed to link MobRenderer shader");
        return false;
    }

    attrPos_ = glGetAttribLocation(program_, "aPos");
    attrColor_ = glGetAttribLocation(program_, "aColor");
    uniVp_ = glGetUniformLocation(program_, "uVp");
    uniCamPos_ = glGetUniformLocation(program_, "uCamPos");
    uniFogColor_ = glGetUniformLocation(program_, "uFogColor");
    uniFogRange_ = glGetUniformLocation(program_, "uFogRange");

    glGenBuffers(1, &vbo_);
    batchVerts_.reserve(4096);
    return true;
}

void MobRenderer::shutdown() {
    if (vbo_ != 0) {
        glDeleteBuffers(1, &vbo_);
        vbo_ = 0;
    }
    if (program_ != 0) {
        glDeleteProgram(program_);
        program_ = 0;
    }
    batchVerts_.clear();
}

void MobRenderer::appendRotatedBox(
    float originX, float originY, float originZ,
    float yaw,
    float pivX, float pivY, float pivZ,
    float pitchX,
    float halfX, float minY, float maxY, float halfZ,
    float r, float g, float b
) {
    const float cy = std::cos(yaw);
    const float sy = std::sin(yaw);
    const float cp = std::cos(pitchX);
    const float sp = std::sin(pitchX);

    auto xform = [&](float lx, float ly, float lz, float& ox, float& oy, float& oz) {
        // Putar ayunan anggota pada paksi X tempatan (sekitar pangsi)
        const float ry = ly * cp - lz * sp;
        const float rz = ly * sp + lz * cp;
        const float px = pivX + lx;
        const float py = pivY + ry;
        const float pz = pivZ + rz;

        // Putar yaw mob (yaw=0 menghadap -Z)
        ox = originX + (px * cy - pz * sy);
        oy = originY + py;
        oz = originZ + (px * sy + pz * cy);
    };

    float c[8][3];
    xform(-halfX, minY, -halfZ, c[0][0], c[0][1], c[0][2]);
    xform( halfX, minY, -halfZ, c[1][0], c[1][1], c[1][2]);
    xform( halfX, maxY, -halfZ, c[2][0], c[2][1], c[2][2]);
    xform(-halfX, maxY, -halfZ, c[3][0], c[3][1], c[3][2]);
    xform(-halfX, minY,  halfZ, c[4][0], c[4][1], c[4][2]);
    xform( halfX, minY,  halfZ, c[5][0], c[5][1], c[5][2]);
    xform( halfX, maxY,  halfZ, c[6][0], c[6][1], c[6][2]);
    xform(-halfX, maxY,  halfZ, c[7][0], c[7][1], c[7][2]);

    auto pushQuad = [&](int i0, int i1, int i2, int i3, float shade) {
        const float cr = std::clamp(r * shade, 0.0f, 1.0f);
        const float cg = std::clamp(g * shade, 0.0f, 1.0f);
        const float cb = std::clamp(b * shade, 0.0f, 1.0f);
        const MobVertex v0{c[i0][0], c[i0][1], c[i0][2], cr, cg, cb};
        const MobVertex v1{c[i1][0], c[i1][1], c[i1][2], cr, cg, cb};
        const MobVertex v2{c[i2][0], c[i2][1], c[i2][2], cr, cg, cb};
        const MobVertex v3{c[i3][0], c[i3][1], c[i3][2], cr, cg, cb};
        batchVerts_.push_back(v0);
        batchVerts_.push_back(v1);
        batchVerts_.push_back(v2);
        batchVerts_.push_back(v0);
        batchVerts_.push_back(v2);
        batchVerts_.push_back(v3);
    };

    // 6 muka CCW menghadap ke luar
    pushQuad(7, 6, 2, 3, 1.00f); // Atas (+Y)
    pushQuad(0, 1, 5, 4, 0.58f); // Bawah (-Y)
    pushQuad(4, 5, 6, 7, 0.86f); // Belakang (+Z tempatan)
    pushQuad(1, 0, 3, 2, 0.84f); // Depan (-Z tempatan)
    pushQuad(5, 1, 2, 6, 0.74f); // Kanan (+X)
    pushQuad(0, 4, 7, 3, 0.70f); // Kiri (-X)
}

void MobRenderer::appendMobGeometry(const MobEntity& mob) {
    const float swing = std::sin(mob.walkPhase) * 0.52f;
    const float L = mob.lightLevel;
    const bool hurt = (mob.hurtTimer > 0.0f);

    auto tint = [&](float& r, float& g, float& b) {
        r *= L; g *= L; b *= L;
        if (hurt) {
            r = std::min(1.0f, r * 0.5f + 0.55f);
            g *= 0.35f;
            b *= 0.35f;
        }
    };

    auto box = [&](float px, float py, float pz, float pitch,
                   float hx, float y0, float y1, float hz,
                   float r, float g, float b) {
        tint(r, g, b);
        appendRotatedBox(mob.x, mob.y, mob.z, mob.yaw, px, py, pz, pitch, hx, y0, y1, hz, r, g, b);
    };

    switch (mob.type) {
        case MOB_COW:
            // Badan coklat + tompok putih gaya lembu
            box(0.0f, 0.55f, 0.0f, 0.0f, 0.34f, 0.0f, 0.56f, 0.56f, 0.42f, 0.27f, 0.16f);
            box(0.0f, 0.78f, 0.05f, 0.0f, 0.355f, 0.0f, 0.22f, 0.24f, 0.90f, 0.89f, 0.85f);
            // Kepala + muncung cerah + tanduk kecil
            box(0.0f, 0.86f, -0.68f, 0.0f, 0.24f, -0.18f, 0.26f, 0.22f, 0.36f, 0.23f, 0.14f);
            box(0.0f, 0.78f, -0.90f, 0.0f, 0.18f, -0.10f, 0.09f, 0.05f, 0.84f, 0.74f, 0.68f);
            box(-0.22f, 1.12f, -0.66f, 0.0f, 0.04f, 0.0f, 0.12f, 0.04f, 0.86f, 0.84f, 0.76f);
            box( 0.22f, 1.12f, -0.66f, 0.0f, 0.04f, 0.0f, 0.12f, 0.04f, 0.86f, 0.84f, 0.76f);
            // 4 kaki berayun
            box(-0.20f, 0.55f, -0.38f,  swing, 0.10f, -0.55f, 0.0f, 0.10f, 0.30f, 0.20f, 0.13f);
            box( 0.20f, 0.55f, -0.38f, -swing, 0.10f, -0.55f, 0.0f, 0.10f, 0.30f, 0.20f, 0.13f);
            box(-0.20f, 0.55f,  0.38f, -swing, 0.10f, -0.55f, 0.0f, 0.10f, 0.30f, 0.20f, 0.13f);
            box( 0.20f, 0.55f,  0.38f,  swing, 0.10f, -0.55f, 0.0f, 0.10f, 0.30f, 0.20f, 0.13f);
            break;

        case MOB_SHEEP:
            // Badan gebu putih
            box(0.0f, 0.48f, 0.0f, 0.0f, 0.34f, 0.0f, 0.52f, 0.50f, 0.94f, 0.94f, 0.92f);
            // Kepala & muka coklat lembut
            box(0.0f, 0.78f, -0.56f, 0.0f, 0.21f, -0.16f, 0.22f, 0.20f, 0.92f, 0.92f, 0.90f);
            box(0.0f, 0.75f, -0.75f, 0.0f, 0.16f, -0.12f, 0.13f, 0.04f, 0.84f, 0.71f, 0.58f);
            // 4 kaki
            box(-0.18f, 0.48f, -0.32f,  swing, 0.09f, -0.48f, 0.0f, 0.09f, 0.80f, 0.68f, 0.56f);
            box( 0.18f, 0.48f, -0.32f, -swing, 0.09f, -0.48f, 0.0f, 0.09f, 0.80f, 0.68f, 0.56f);
            box(-0.18f, 0.48f,  0.32f, -swing, 0.09f, -0.48f, 0.0f, 0.09f, 0.80f, 0.68f, 0.56f);
            box( 0.18f, 0.48f,  0.32f,  swing, 0.09f, -0.48f, 0.0f, 0.09f, 0.80f, 0.68f, 0.56f);
            break;

        case MOB_CHICKEN:
            // Badan ayam kecil putih + kepak
            box(0.0f, 0.26f, 0.0f, 0.0f, 0.18f, 0.0f, 0.26f, 0.24f, 0.96f, 0.96f, 0.94f);
            box(-0.20f, 0.38f, 0.0f, 0.0f, 0.03f, -0.10f, 0.08f, 0.18f, 0.88f, 0.88f, 0.86f);
            box( 0.20f, 0.38f, 0.0f, 0.0f, 0.03f, -0.10f, 0.08f, 0.18f, 0.88f, 0.88f, 0.86f);
            // Kepala + paruh kuning + jambul merah
            box(0.0f, 0.52f, -0.22f, 0.0f, 0.12f, -0.06f, 0.18f, 0.12f, 0.96f, 0.96f, 0.94f);
            box(0.0f, 0.56f, -0.36f, 0.0f, 0.06f, -0.04f, 0.04f, 0.06f, 0.96f, 0.78f, 0.18f);
            box(0.0f, 0.49f, -0.33f, 0.0f, 0.04f, -0.05f, 0.02f, 0.04f, 0.85f, 0.18f, 0.18f);
            // 2 kaki kuning lincah
            box(-0.08f, 0.26f, 0.0f,  swing * 1.2f, 0.035f, -0.26f, 0.0f, 0.035f, 0.92f, 0.74f, 0.18f);
            box( 0.08f, 0.26f, 0.0f, -swing * 1.2f, 0.035f, -0.26f, 0.0f, 0.035f, 0.92f, 0.74f, 0.18f);
            break;

        case MOB_ZOMBIE:
            // Kaki ungu berayun
            box(-0.12f, 0.72f, 0.0f,  swing, 0.11f, -0.72f, 0.0f, 0.11f, 0.30f, 0.24f, 0.56f);
            box( 0.12f, 0.72f, 0.0f, -swing, 0.11f, -0.72f, 0.0f, 0.11f, 0.30f, 0.24f, 0.56f);
            // Badan baju biru zombi
            box(0.0f, 0.72f, 0.0f, 0.0f, 0.24f, 0.0f, 0.68f, 0.13f, 0.18f, 0.56f, 0.64f);
            // Kepala hijau zombi
            box(0.0f, 1.40f, 0.0f, 0.0f, 0.22f, 0.0f, 0.42f, 0.22f, 0.36f, 0.62f, 0.28f);
            // Dua tangan hijau terhulur ke depan (-Z)
            box(-0.34f, 1.32f, 0.0f, 1.48f, 0.10f, -0.64f, 0.0f, 0.10f, 0.32f, 0.56f, 0.25f);
            box( 0.34f, 1.32f, 0.0f, 1.48f, 0.10f, -0.64f, 0.0f, 0.10f, 0.32f, 0.56f, 0.25f);
            break;
    }
}

void MobRenderer::appendPrimedTnt(const PrimedTnt& tnt) {
    // Berkelip putih-merah cepat menjelang letupan
    const bool whiteFlash = (static_cast<int>(tnt.fuseSec * 12.0f) % 2) == 0;
    const float pulse = 0.50f + (1.25f - tnt.fuseSec) * 0.08f;
    const float r = whiteFlash ? 1.0f : 0.90f;
    const float g = whiteFlash ? 0.98f : 0.22f;
    const float b = whiteFlash ? 0.92f : 0.18f;
    appendRotatedBox(tnt.x, tnt.y, tnt.z, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, pulse, 0.0f, pulse * 2.0f, pulse, r, g, b);
}

void MobRenderer::render(
    const float viewProj[16],
    float camX, float camY, float camZ,
    float fogR, float fogG, float fogB,
    float fogNear, float fogFar,
    const std::vector<MobEntity>& mobs,
    const std::vector<PrimedTnt>& tnts
) {
    if (program_ == 0 || vbo_ == 0 || (mobs.empty() && tnts.empty())) {
        return;
    }

    batchVerts_.clear();
    for (const MobEntity& mob : mobs) {
        appendMobGeometry(mob);
    }
    for (const PrimedTnt& tnt : tnts) {
        appendPrimedTnt(tnt);
    }
    if (batchVerts_.empty()) {
        return;
    }

    glUseProgram(program_);
    glUniformMatrix4fv(uniVp_, 1, GL_FALSE, viewProj);
    glUniform3f(uniCamPos_, camX, camY, camZ);
    glUniform3f(uniFogColor_, fogR, fogG, fogB);
    glUniform2f(uniFogRange_, fogNear, fogFar);

    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(batchVerts_.size() * sizeof(MobVertex)),
        batchVerts_.data(),
        GL_DYNAMIC_DRAW
    );

    const GLsizei stride = static_cast<GLsizei>(sizeof(MobVertex));
    glEnableVertexAttribArray(static_cast<GLuint>(attrPos_));
    glEnableVertexAttribArray(static_cast<GLuint>(attrColor_));
    glVertexAttribPointer(
        static_cast<GLuint>(attrPos_), 3, GL_FLOAT, GL_FALSE, stride,
        reinterpret_cast<const void*>(0)
    );
    glVertexAttribPointer(
        static_cast<GLuint>(attrColor_), 3, GL_FLOAT, GL_FALSE, stride,
        reinterpret_cast<const void*>(3 * sizeof(float))
    );

    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(batchVerts_.size()));

    glDisableVertexAttribArray(static_cast<GLuint>(attrPos_));
    glDisableVertexAttribArray(static_cast<GLuint>(attrColor_));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

GLuint MobRenderer::compileShader(GLenum type, const char* src) const {
    GLuint shader = glCreateShader(type);
    if (shader == 0) return 0;
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);
    GLint compiled = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (!compiled) {
        char logBuf[512];
        glGetShaderInfoLog(shader, sizeof(logBuf), nullptr, logBuf);
        KM_LOGE("MobRenderer shader error: %s", logBuf);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

GLuint MobRenderer::linkProgram(const char* vertSrc, const char* fragSrc) const {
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
        KM_LOGE("MobRenderer link error: %s", logBuf);
        glDeleteProgram(prog);
        return 0;
    }
    return prog;
}

} // namespace km
