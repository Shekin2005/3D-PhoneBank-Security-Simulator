// Declares controls for the application camera.
#pragma once

#include "raylib.h"

// Maintains the orbit camera used to explore the 3D workstation scene.
class CameraController {
public:
    // Initializes the perspective camera and its orbit defaults.
    CameraController();
    // Applies orbit, zoom, and smooth camera interpolation.
    void Update(bool pointerInputEnabled, float wheelDelta);
    // Sets the focus point and clamps the requested distance.
    void Focus(Vector3 target, float distance);
    // Returns the camera in its latest updated state.
    const Camera3D& GetCamera() const;

private:
    Camera3D camera{};
    Vector3 focusTarget{};
    Vector3 currentTarget{};
    float yaw = 0.0f;
    float pitch = 0.43f;
    float distance = 7.0f;
    float targetDistance = 7.0f;
};
