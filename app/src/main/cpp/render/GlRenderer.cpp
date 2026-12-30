#include "render/GlRenderer.h"
#include "core/AndroidLog.h"

#include <cmath>
#include <cstring>

namespace km {

namespace {

const char* kVertexShaderSrc = R"(
attribute vec3 aPos;
attribute vec3 aColor;
uniform mat4 uMvp;
varying vec3 vColor;
void main() {
    vColor = aColor;
    gl_Position = uMvp * vec4(aPos, 1.0);
}
)";

const char* kFragmentShaderSrc = R"(
precision mediump float;
varying vec3 vColor;
void main() {
    gl_FragColor = vec4(vColor, 1.0);
}
)";

// Kiub voxel ujian (36 bucu = 6 muka x 2 segi tiga, setiap bucu = x, y, z, r, g, b)
// Atas = hijau rumput, sisi = coklat tanah + jaluran hijau, bawah = kelabu batu
const float kVoxelCubeVertices[] = {
    // Muka Depan (+Z) - coklat tanah cerah
    -0.5f, -0.5f,  0.5f,  0.55f, 0.37f, 0.22f,
     0.5f, -0.5f,  0.5f,  0.55f, 0.37f, 0.22f,
     0.5f,  0.5f,  0.5f,  0.34f, 0.68f, 0.24f,
    -0.5f, -0.5f,  0.5f,  0.55f, 0.37f, 0.22f,
     0.5f,  0.5f,  0.5f,  0.34f, 0.68f, 0.24f,
    -0.5f,  0.5f,  0.5f,  0.34f, 0.68f, 0.24f,

    // Muka Belakang (-Z) - coklat tanah gelap sedikit
     0.5f, -0.5f, -0.5f,  0.46f, 0.30f, 0.18f,
    -0.5f, -0.5f, -0.5f,  0.46f, 0.30f, 0.18f,
    -0.5f,  0.5f, -0.5f,  0.29f, 0.59f, 0.21f,
     0.5f, -0.5f, -0.5f,  0.46f, 0.30f, 0.18f,
    -0.5f,  0.5f, -0.5f,  0.29f, 0.59f, 0.21f,
     0.5f,  0.5f, -0.5f,  0.29f, 0.59f, 0.21f,

    // Muka Kiri (-X)
    -0.5f, -0.5f, -0.5f,  0.50f, 0.33f, 0.20f,
    -0.5f, -0.5f,  0.5f,  0.50f, 0.33f, 0.20f,
    -0.5f,  0.5f,  0.5f,  0.31f, 0.63f, 0.22f,
    -0.5f, -0.5f, -0.5f,  0.50f, 0.33f, 0.20f,
    -0.5f,  0.5f,  0.5f,  0.31f, 0.63f, 0.22f,
    -0.5f,  0.5f, -0.5f,  0.31f, 0.63f, 0.22f,

    // Muka Kanan (+X)
     0.5f, -0.5f,  0.5f,  0.58f, 0.39f, 0.24f,
     0.5f, -0.5f, -0.5f,  0.58f, 0.39f, 0.24f,
     0.5f,  0.5f, -0.5f,  0.37f, 0.72f, 0.26f,
     0.5f, -0.5f,  0.5f,  0.58f, 0.39f, 0.24f,
     0.5f,  0.5f, -0.5f,  0.37f, 0.72f, 0.26f,
     0.5f,  0.5f,  0.5f,  0.37f, 0.72f, 0.26f,

    // Muka Atas (+Y) - hijau rumput terang
    -0.5f,  0.5f,  0.5f,  0.38f, 0.78f, 0.28f,
     0.5f,  0.5f,  0.5f,  0.38f, 0.78f, 0.28f,
     0.5f,  0.5f, -0.5f,  0.42f, 0.82f, 0.31f,
    -0.5f,  0.5f,  0.5f,  0.38f, 0.78f, 0.28f,
     0.5f,  0.5f, -0.5f,  0.42f, 0.82f, 0.31f,
    -0.5f,  0.5f, -0.5f,  0.42f, 0.82f, 0.31f,

    // Muka Bawah (-Y) - kelabu batu
    -0.5f, -0.5f, -0.5f,  0.42f, 0.44f, 0.46f,
     0.5f, -0.5f, -0.5f,  0.42f, 0.44f, 0.46f,
     0.5f, -0.5f,  0.5f,  0.38f, 0.40f, 0.42f,
    -0.5f, -0.5f, -0.5f,  0.42f, 0.44f, 0.46f,
     0.5f, -0.5f,  0.5f,  0.38f, 0.40f, 0.42f,
    -0.5f, -0.5f,  0.5f,  0.38f, 0.40f, 0.42f
};

void mat4Identity(float m[16]) {
    std::memset(m, 0, sizeof(float) * 16);
    m[0] = m[5] = m[10] = m[15] = 1.0f;
}

void mat4Multiply(float out[16], const float a[16], const float b[16]) {
    float r[16];
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            r[col * 4 + row] =
                a[0 * 4 + row] * b[col * 4 + 0] +
                a[1 * 4 + row] * b[col * 4 + 1] +
                a[2 * 4 + row] * b[col * 4 + 2] +
                a[3 * 4 + row] * b[col * 4 + 3];
        }
    }
    std::memcpy(out, r, sizeof(r));
}

void mat4Perspective(float out[16], float fovYRad, float aspect, float zNear, float zFar) {
    std::memset(out, 0, sizeof(float) * 16);
    const float f = 1.0f / std::tan(fovYRad * 0.5f);
    out[0] = f / aspect;
    out[5] = f;
    out[10] = (zFar + zNear) / (zNear - zFar);
    out[11] = -1.0f;
    out[14] = (2.0f * zFar * zNear) / (zNear - zFar);
}

void mat4RotateY(float out[16], float rad) {
    mat4Identity(out);
    const float c = std::cos(rad);
    const float s = std::sin(rad);
    out[0] = c;
    out[2] = -s;
    out[8] = s;
    out[10] = c;
}

void mat4RotateX(float out[16], float rad) {
    mat4Identity(out);
    const float c = std::cos(rad);
    const float s = std::sin(rad);
    out[5] = c;
    out[6] = s;
    out[9] = -s;
    out[10] = c;
}

void mat4Translate(float out[16], float x, float y, float z) {
    mat4Identity(out);
    out[12] = x;
    out[13] = y;
    out[14] = z;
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
    KM_LOGI("OpenGL initialized: %s", gpuInfo_.c_str());

    program_ = linkProgram(kVertexShaderSrc, kFragmentShaderSrc);
    if (program_ == 0) {
        KM_LOGE("Failed to link GLES2 shader program");
        return false;
    }

    attrPos_ = glGetAttribLocation(program_, "aPos");
    attrColor_ = glGetAttribLocation(program_, "aColor");
    uniMvp_ = glGetUniformLocation(program_, "uMvp");

    glGenBuffers(1, &vbo_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kVoxelCubeVertices), kVoxelCubeVertices, GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    return true;
}

void GlRenderer::resize(int width, int height) {
    viewportW_ = width > 0 ? width : 1;
    viewportH_ = height > 0 ? height : 1;
    glViewport(0, 0, viewportW_, viewportH_);
}

void GlRenderer::render(float rotationRad) {
    // Warna langit biru cerah gaya Minecraft siang
    glClearColor(0.47f, 0.72f, 0.98f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (program_ == 0 || vbo_ == 0) {
        return;
    }

    float mvp[16];
    buildMvpMatrix(mvp, rotationRad);

    glUseProgram(program_);
    glUniformMatrix4fv(uniMvp_, 1, GL_FALSE, mvp);

    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    const GLsizei stride = static_cast<GLsizei>(6 * sizeof(float));

    glEnableVertexAttribArray(static_cast<GLuint>(attrPos_));
    glVertexAttribPointer(
        static_cast<GLuint>(attrPos_), 3, GL_FLOAT, GL_FALSE, stride,
        reinterpret_cast<const void*>(0)
    );

    glEnableVertexAttribArray(static_cast<GLuint>(attrColor_));
    glVertexAttribPointer(
        static_cast<GLuint>(attrColor_), 3, GL_FLOAT, GL_FALSE, stride,
        reinterpret_cast<const void*>(3 * sizeof(float))
    );

    glDrawArrays(GL_TRIANGLES, 0, 36);

    glDisableVertexAttribArray(static_cast<GLuint>(attrPos_));
    glDisableVertexAttribArray(static_cast<GLuint>(attrColor_));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void GlRenderer::shutdown() {
    if (vbo_ != 0) {
        glDeleteBuffers(1, &vbo_);
        vbo_ = 0;
    }
    if (program_ != 0) {
        glDeleteProgram(program_);
        program_ = 0;
    }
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

void GlRenderer::buildMvpMatrix(float outMvp[16], float rotationRad) const {
    const float aspect = static_cast<float>(viewportW_) / static_cast<float>(viewportH_);
    float proj[16], view[16], rotY[16], rotX[16], model[16], viewModel[16];

    mat4Perspective(proj, 55.0f * (3.14159265f / 180.0f), aspect, 0.1f, 64.0f);
    mat4Translate(view, 0.0f, 0.0f, -2.8f);
    mat4RotateY(rotY, rotationRad);
    mat4RotateX(rotX, 0.42f);

    mat4Multiply(model, rotX, rotY);
    mat4Multiply(viewModel, view, model);
    mat4Multiply(outMvp, proj, viewModel);
}

} // namespace km
