// Declares the 3D phone and workstation scene.
#pragma once

#include "raylib.h"

// Identifies an interactive object in the 3D scene.
enum class WorkstationObject {
    None,
    Phone,
    Computer
};

// Builds and draws the phone/workstation scene and maps pointer input to screens.
class Smartphone3D {
public:
    // Loads the shared screen mesh and marks the scene ready.
    bool Initialize();
    // Releases the loaded 3D screen model.
    void Shutdown();
    // Draws the workstation, both devices, and their screen textures.
    void Draw(WorkstationObject hovered, RenderTexture2D phoneScreen, RenderTexture2D monitorScreen) const;
    // Tests whether a viewport point hits the phone or monitor.
    WorkstationObject Pick(const Camera3D& camera, Vector2 mouse, Rectangle viewport) const;
    // Maps a viewport mouse point onto a device screen texture.
    bool ScreenCoordinates(const Camera3D& camera, Vector2 mouse, Rectangle viewport,
                           WorkstationObject object,
                           int textureWidth, int textureHeight, Vector2& coordinates) const;

    // Returns the phone's 3D focus position.
    static Vector3 PhoneFocus();
    // Returns the workstation monitor's 3D focus position.
    static Vector3 ComputerFocus();

private:
    // Draws the phone body and monitor-mapped screen.
    void DrawPhone(WorkstationObject hovered, Texture2D screen) const;
    // Draws the workstation computer and its screen.
    void DrawComputer(WorkstationObject hovered, Texture2D screen) const;
    Model screenModel{};
    bool screenModelReady = false;
};
