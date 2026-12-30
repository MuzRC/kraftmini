#include "render/Camera.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace km {

namespace {
constexpr float kMaxPitch = 1.48f; // ~85 darjah
constexpr float kTwoPi = 6.2831853f;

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
} // namespace

Camera::Camera() {
    reset();
}

void Camera::reset() {
    posX_ = 2.5f;
    posY_ = 38.0f;
    posZ_ = 16.5f;
    yaw_ = 0.0f;
    pitch_ = -0.24f;
}

void Camera::setPosition(float x, float y, float z, float yawRad, float pitchRad) {
    posX_ = x;
    posY_ = y;
    posZ_ = z;
    yaw_ = yawRad;
    pitch_ = std::clamp(pitchRad, -kMaxPitch, kMaxPitch);
}

void Camera::setAspect(float aspect) {
    if (aspect > 0.05f) {
        aspect_ = aspect;
    }
}

void Camera::setFarPlane(float zFar) {
    zFar_ = std::clamp(zFar, 64.0f, 256.0f);
}

void Camera::addLookDelta(float deltaYawRad, float deltaPitchRad) {
    yaw_ += deltaYawRad;
    while (yaw_ > kTwoPi) yaw_ -= kTwoPi;
    while (yaw_ < -kTwoPi) yaw_ += kTwoPi;
    pitch_ = std::clamp(pitch_ + deltaPitchRad, -kMaxPitch, kMaxPitch);
}

void Camera::moveLocal(float forward, float strafe, float vertical, float speed, float dt) {
    const float fwdX = std::sin(yaw_);
    const float fwdZ = -std::cos(yaw_);
    const float rightX = std::cos(yaw_);
    const float rightZ = std::sin(yaw_);

    float moveX = fwdX * forward + rightX * strafe;
    float moveZ = fwdZ * forward + rightZ * strafe;

    const float horizLenSq = moveX * moveX + moveZ * moveZ;
    if (horizLenSq > 1.0f) {
        const float invLen = 1.0f / std::sqrt(horizLenSq);
        moveX *= invLen;
        moveZ *= invLen;
    }

    const float dist = speed * dt;
    posX_ += moveX * dist;
    posY_ = std::clamp(posY_ + vertical * dist, 2.0f, 126.0f);
    posZ_ += moveZ * dist;
}

void Camera::buildViewProjMatrix(float outVp[16]) const {
    const float cosP = std::cos(pitch_);
    const float fx = std::sin(yaw_) * cosP;
    const float fy = std::sin(pitch_);
    const float fz = -std::cos(yaw_) * cosP;

    float rx = -fz;
    float ry = 0.0f;
    float rz = fx;
    const float rLen = std::sqrt(rx * rx + rz * rz);
    if (rLen > 1e-5f) {
        rx /= rLen;
        rz /= rLen;
    } else {
        rx = 1.0f;
        rz = 0.0f;
    }

    const float ux = ry * fz - rz * fy;
    const float uy = rz * fx - rx * fz;
    const float uz = rx * fy - ry * fx;

    const float bx = -fx;
    const float by = -fy;
    const float bz = -fz;

    float view[16];
    view[0] = rx;  view[4] = ry;  view[8]  = rz;  view[12] = -(rx * posX_ + ry * posY_ + rz * posZ_);
    view[1] = ux;  view[5] = uy;  view[9]  = uz;  view[13] = -(ux * posX_ + uy * posY_ + uz * posZ_);
    view[2] = bx;  view[6] = by;  view[10] = bz;  view[14] = -(bx * posX_ + by * posY_ + bz * posZ_);
    view[3] = 0.0f; view[7] = 0.0f; view[11] = 0.0f; view[15] = 1.0f;

    float proj[16];
    mat4Perspective(proj, fovYRad_, aspect_, zNear_, zFar_);
    mat4Multiply(outVp, proj, view);
}

} // namespace km
