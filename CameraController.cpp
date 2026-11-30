// Implements camera movement, zoom, and focus for the 3D scene.
#include "CameraController.h"
#include <algorithm>
#include <cmath>

// Initializes perspective defaults and matching smooth-focus targets.
CameraController::CameraController() {
    camera.position = {0.0f, 3.8f, 7.0f};
    camera.target = {0.0f, 0.45f, 0.0f};
    camera.up = {0.0f, 1.0f, 0.0f};
    camera.fovy = 45.0f;
    camera.projection = CAMERA_PERSPECTIVE;
    currentTarget = camera.target;
    focusTarget = currentTarget;
}

// Updates the desired focus point and clamps zoom distance.
void CameraController::Focus(Vector3 target, float requestedDistance) {
    focusTarget = target;
    targetDistance = std::clamp(requestedDistance, 2.4f, 10.0f);
}

// Applies pointer orbit and wheel zoom, then smoothly positions the camera.
void CameraController::Update(bool pointerInputEnabled, float wheelDelta) {
    if (pointerInputEnabled &&
        (IsMouseButtonDown(MOUSE_BUTTON_RIGHT) || IsMouseButtonDown(MOUSE_BUTTON_MIDDLE))) {
        const Vector2 delta = GetMouseDelta();
        yaw = std::clamp(yaw - delta.x * 0.0035f, -1.35f, 1.35f);
        pitch = std::clamp(pitch + delta.y * 0.0035f, 0.12f, 1.15f);
    }

    targetDistance = std::clamp(targetDistance - wheelDelta * 0.45f, 2.0f, 10.0f);
    const float blend = std::min(GetFrameTime() * 3.2f, 1.0f);
    currentTarget = {
        currentTarget.x + (focusTarget.x - currentTarget.x) * blend,
        currentTarget.y + (focusTarget.y - currentTarget.y) * blend,
        currentTarget.z + (focusTarget.z - currentTarget.z) * blend
    };
    distance += (targetDistance - distance) * std::min(GetFrameTime() * 3.0f, 1.0f);

    const float horizontal = distance * std::cos(pitch);
    camera.target = currentTarget;
    camera.position = {
        currentTarget.x + std::sin(yaw) * horizontal,
        currentTarget.y + distance * std::sin(pitch),
        currentTarget.z + std::cos(yaw) * horizontal
    };
}

// Returns the camera after all interpolation and orbit updates.
const Camera3D& CameraController::GetCamera() const {
    return camera;
}
