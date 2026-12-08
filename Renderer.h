// Declares the application renderer and shared view state.
#pragma once

#include "ApiServer.h"
#include "BankUI.h"
#include "CameraController.h"
#include "HackerUI.h"
#include "Smartphone3D.h"
#include "raylib.h"

// Selects which application interface is active.
enum class AppScreen {
    Phone,
    Workstation
};

// Selects the current 3D camera focus mode.
enum class AppCameraMode {
    Overview,
    Phone,
    Workstation
};

// Identifies which visible interface receives input.
enum class InputSurface {
    ControlPanel,
    Device
};

// Coordinates the window, 3D scene, API, and synchronized application views.
class Renderer {
public:
    // Initializes UI components with the shared database.
    explicit Renderer(Database& database);
    // Runs the window loop and returns an exit status.
    int Run();

private:
    // Draws the 3D scene and synchronized device/control-panel views.
    void DrawScene();
    // Recreates the scene texture when its viewport size changes.
    bool EnsureSceneTexture(Rectangle viewport);

    CameraController camera;
    Smartphone3D environment;
    BankUI bankUI;
#ifndef __EMSCRIPTEN__
    ApiServer apiServer;
#endif
    HackerUI hackerUI;
    RenderTexture2D phoneTexture{};
    RenderTexture2D workstationTexture{};
    RenderTexture2D sceneTexture{};
    AppScreen activeScreen = AppScreen::Phone;
    AppCameraMode cameraMode = AppCameraMode::Phone;
    InputSurface keyboardSurface = InputSurface::ControlPanel;
    InputSurface pressedSurface = InputSurface::ControlPanel;
    bool pointerCaptured = false;
    bool cameraDragActive = false;
};
