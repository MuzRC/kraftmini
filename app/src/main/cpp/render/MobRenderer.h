#pragma once

#include "gameplay/MobManager.h"

#include <GLES2/gl2.h>
#include <cstdint>
#include <vector>

namespace km {

struct PlayerRenderState {
    bool visibleThirdPerson = false; // true dalam mod 3rd Person (Belakang / Depan)
    bool visibleFirstPerson = false; // true dalam mod 1st Person
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float bodyYaw = 0.0f;
    float headYaw = 0.0f;
    float headPitch = 0.0f;
    float walkPhase = 0.0f;
    float walkAmount = 0.0f;
    float swingProgress = 0.0f;      // 0..1 hayunan tangan ketika pecah/letak
    float lightLevel = 1.0f;
    bool hurtFlash = false;
    uint8_t heldBlockId = 0;         // 0 = tangan kosong
    uint8_t armorTier = 0;           // 0=Tiada, 1=Kulit, 2=Besi, 3=Emas, 4=Berlian
};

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
        const std::vector<PrimedTnt>& tnts,
        const PlayerRenderState& player
    );

private:
    struct MobVertex {
        float x, y, z;
        float r, g, b;
    };

    GLuint compileShader(GLenum type, const char* src) const;
    GLuint linkProgram(const char* vertSrc, const char* fragSrc) const;

    void appendLocalBox(
        float originX, float originY, float originZ,
        float yaw,
        float pivX, float pivY, float pivZ,
        float pitchX,
        float minX, float maxX,
        float minY, float maxY,
        float minZ, float maxZ,
        float r, float g, float b
    );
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
    void appendPlayerGeometry(const PlayerRenderState& player);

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
