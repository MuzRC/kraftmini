#pragma once

namespace km {

class Camera {
public:
    Camera();

    void reset();
    void setPosition(float x, float y, float z, float yawRad, float pitchRad);
    void setEyePosition(float x, float y, float z);
    void setAngles(float yawRad, float pitchRad);
    void setAspect(float aspect);
    void setFarPlane(float zFar);
    void addLookDelta(float deltaYawRad, float deltaPitchRad);

    void getLookVector(float& outX, float& outY, float& outZ) const;
    void buildViewProjMatrix(float outVp[16]) const;
    void buildRotationOnlyViewProjMatrix(float outVp[16]) const;

    float x() const { return posX_; }
    float y() const { return posY_; }
    float z() const { return posZ_; }
    float yaw() const { return yaw_; }
    float pitch() const { return pitch_; }

private:
    float posX_ = 2.5f;
    float posY_ = 34.6f;
    float posZ_ = 9.5f;

    float yaw_ = 0.0f;
    float pitch_ = -0.10f;
    float aspect_ = 1.777f;
    float fovYRad_ = 65.0f * (3.14159265f / 180.0f);
    float zNear_ = 0.1f;
    float zFar_ = 144.0f;
};

} // namespace km
