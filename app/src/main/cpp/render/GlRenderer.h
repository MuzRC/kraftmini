#pragma once

#include <GLES2/gl2.h>
#include <cstdint>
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
    bool uploadTextureAtlas(const uint8_t* rgbaPixels, int width, int height);
    void render(const float viewProj[16]);
    void shutdown();

    const std::string& gpuInfo() const { return gpuInfo_; }

private:
    GLuint compileShader(GLenum type, const char* source);
    GLuint linkProgram(const char* vertSrc, const char* fragSrc);
    void createFallbackAtlas();
    void buildTestDioramaMesh();

    GLuint program_ = 0;
    GLuint vbo_ = 0;
    GLuint atlasTex_ = 0;
    GLsizei vertexCount_ = 0;

    GLint attrPos_ = -1;
    GLint attrUv_ = -1;
    GLint attrShade_ = -1;
    GLint uniVp_ = -1;
    GLint uniAtlas_ = -1;

    int viewportW_ = 1;
    int viewportH_ = 1;
    std::string gpuInfo_ = "GLES2 belum sedia";
};

} // namespace km
