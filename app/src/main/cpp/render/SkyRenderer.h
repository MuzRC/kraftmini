#pragma once

#include <GLES2/gl2.h>

namespace km {

struct SkyEnvironment {
    float skyR = 0.49f;
    float skyG = 0.75f;
    float skyB = 0.99f;
    float skyBrightness = 1.0f;  // 0.16 (malam) .. 1.00 (tengah hari)
    float skyTintR = 1.0f;
    float skyTintG = 1.0f;
    float skyTintB = 1.0f;
    float blockTintR = 1.0f;
    float blockTintG = 0.85f;
    float blockTintB = 0.56f;
    float sunHeight = 0.8f;      // -1..+1
    float starAlpha = 0.0f;      // 0..1
};

class SkyRenderer {
public:
    SkyRenderer() = default;
    ~SkyRenderer();

    SkyRenderer(const SkyRenderer&) = delete;
    SkyRenderer& operator=(const SkyRenderer&) = delete;

    bool init();
    void shutdown();

    // Kira warna langit, cahaya matahari/bulan & kelipan obor daripada timeOfDay [0..1)
    static SkyEnvironment evaluateEnvironment(float timeOfDay, float elapsedSec);

    // Lukis bintang, matahari & bulan (hanya guna pusingan kamera tanpa terjemahan)
    void render(const float rotOnlyVp[16], float timeOfDay, const SkyEnvironment& env) const;

private:
    GLuint compileShader(GLenum type, const char* src) const;
    GLuint linkProgram(const char* vertSrc, const char* fragSrc) const;
    void createStarVbo();
    void createQuadVbo();

    GLuint quadProgram_ = 0;
    GLuint quadVbo_ = 0;
    GLint quadAttrPos_ = -1;
    GLint quadUniVp_ = -1;
    GLint quadUniCenter_ = -1;
    GLint quadUniRight_ = -1;
    GLint quadUniUp_ = -1;
    GLint quadUniSize_ = -1;
    GLint quadUniColor_ = -1;

    GLuint starProgram_ = 0;
    GLuint starVbo_ = 0;
    int starCount_ = 0;
    GLint starAttrPos_ = -1;
    GLint starUniVp_ = -1;
    GLint starUniColor_ = -1;
};

} // namespace km
