#pragma once

#include "gameplay/MobManager.h"

#include <GLES2/gl2.h>
#include <vector>

namespace km {

class MobRenderer {
public:
    MobRenderer() = default;
    ~MobRenderer();

    MobRenderer(const MobRenderer&) = delete;
    MobRenderer& operator=(const MobRenderer&) = delete;

    bool init();
    void shutdown();

    void render(
        const float viewProj[16],
        float camX, float camY, float camZ,
        float fogR, float fogG, float fogB,
        float fogNear, float fogFar,
        const std::vector<MobEntity>& mobs,
        const std::vector<PrimedTnt>& tnts
    );

private:
    struct MobVertex {
        float x, y, z;
        float r, g, b;
    };

    GLuint compileShader(GLenum type, const char* src) const;
    GLuint linkProgram(const char* vertSrc, const char* fragSrc) const;

    void appendRotatedBox(
        float originX, float originY, float originZ,
        float yaw,
        float pivX, float pivY, float pivZ,
        float pitchX,
        float halfX, float minY, float maxY, float halfZ,
        float r, float g, float b
    );
    void appendMobGeometry(const MobEntity& mob);
    void appendPrimedTnt(const PrimedTnt& tnt);

    GLuint program_ = 0;
    GLuint vbo_ = 0;
    GLint attrPos_ = -1;
    GLint attrColor_ = -1;
    GLint uniVp_ = -1;
    GLint uniCamPos_ = -1;
    GLint uniFogColor_ = -1;
    GLint uniFogRange_ = -1;

    std::vector<MobVertex> batchVerts_;
};

} // namespace km
