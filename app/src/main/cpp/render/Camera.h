#pragma once

namespace km {

class Camera {
public:
    Camera();

    void reset();
    void setAspect(float aspect);
    void addLookDelta(float deltaYawRad, float deltaPitchRad);
    void moveLocal(float forward, float strafe, float vertical, float speed, float dt);

    void buildViewProjMatrix(float outVp[16]) const;

    float x() const { return posX_; }
    float y() const { return posY_; }
    float z() const { return posZ_; }
    float yaw() const { return yaw_; }
    float pitch() const { return pitch_; }

private:
    float posX_ = 0.0f;
    float posY_ = 4.2f;
    float posZ_ = 8.5f;

    float yaw_ = 0.0f;     // 0 = pandang ke -Z
    float pitch_ = -0.22f; // sedikit tunduk pandang pulau ujian
    float aspect_ = 1.777f;
    float fovYRad_ = 65.0f * (3.14159265f / 180.0f);
    float zNear_ = 0.1f;
    float zFar_ = 128.0f;
};

} // namespace km
