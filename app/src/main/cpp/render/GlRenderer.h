#pragma once

#include <GLES2/gl2.h>
#include <string>

namespace km {

class GlRenderer {
public:
    GlRenderer() = default;
    ~GlRenderer();

    GlRenderer(const GlRenderer&) = delete;
    GlRenderer& operator=(const GlRenderer&) = delete;

    bool init();
    void resize(int width, int height);
    void render(float rotationRad);
    void shutdown();

    const std::string& gpuInfo() const { return gpuInfo_; }

private:
    GLuint compileShader(GLenum type, const char* source);
    GLuint linkProgram(const char* vertSrc, const char* fragSrc);
    void buildMvpMatrix(float outMvp[16], float rotationRad) const;

    GLuint program_ = 0;
    GLuint vbo_ = 0;
    GLint attrPos_ = -1;
    GLint attrColor_ = -1;
    GLint uniMvp_ = -1;

    int viewportW_ = 1;
    int viewportH_ = 1;
    std::string gpuInfo_ = "GLES2 belum sedia";
};

} // namespace km
