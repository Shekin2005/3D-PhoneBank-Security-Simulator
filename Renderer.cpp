// Implements the application window loop and synchronized 3D/UI views.
#include "Renderer.h"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif
#include "UIComponents.h"
#include <algorithm>
#include <cmath>
#include <iostream>

#ifdef __EMSCRIPTEN__
EM_JS(int, ReadBrowserPointer, (float* x, float* y), {
    const event = Module.nextPointer();
    HEAPF32[x >> 2] = event.x;
    HEAPF32[y >> 2] = event.y;
    return event.edge || 0;
});
EM_ASYNC_JS(void, FlushBrowserDatabase, (), {
    await Module.saveDatabase();
});
#endif

namespace {
constexpr int phoneTextureWidth = 540;
constexpr int phoneTextureHeight = 1170;
constexpr int workstationTextureWidth = 1280;
constexpr int workstationTextureHeight = 720;
constexpr float headerHeight = 68.0f;
constexpr float panelMargin = 14.0f;
constexpr float noPointer = -100.0f;

// Stores the screen rectangles used by the main application layout.
struct AppLayout {
    Rectangle scene;
    Rectangle controlPanel;
};

// Calculates the 3D scene and control-panel rectangles for the current window.
AppLayout GetLayout() {
    const float width = static_cast<float>(GetScreenWidth());
    const float height = static_cast<float>(GetScreenHeight());
    const float sceneWidth = width * 0.60f;
    return {
        {0.0f, headerHeight, sceneWidth, std::max(0.0f, height - headerHeight)},
        {sceneWidth + panelMargin, headerHeight + panelMargin,
         std::max(0.0f, width - sceneWidth - panelMargin * 2.0f),
         std::max(0.0f, height - headerHeight - panelMargin * 2.0f)}
    };
}

// Returns a point outside the viewport for disabled pointer input.
Vector2 NoPointer() {
    return {noPointer, noPointer};
}

// Checks whether a pointer position falls inside a rectangle.
bool Contains(Rectangle bounds, Vector2 point) {
    return CheckCollisionPointRec(point, bounds);
}
}

// Initializes the 3D and UI renderer dependencies.
Renderer::Renderer(Database& database)
#ifdef __EMSCRIPTEN__
    : bankUI(database), hackerUI(database) {}
#else
    : bankUI(database), apiServer(database), hackerUI(database, apiServer) {}
#endif

// Reallocates the scene texture for viewport changes.
bool Renderer::EnsureSceneTexture(Rectangle viewport) {
    const int width = std::max(1, static_cast<int>(std::lround(viewport.width)));
    const int height = std::max(1, static_cast<int>(std::lround(viewport.height)));
    if (sceneTexture.id != 0 && sceneTexture.texture.width == width &&
        sceneTexture.texture.height == height)
        return true;

    if (sceneTexture.id != 0) UnloadRenderTexture(sceneTexture);
    sceneTexture = LoadRenderTexture(width, height);
    if (sceneTexture.id == 0) return false;
    SetTextureFilter(sceneTexture.texture, TEXTURE_FILTER_BILINEAR);
    return true;
}

// Synchronizes 3D input and draws both UI surfaces.
void Renderer::DrawScene() {
    const AppLayout layout = GetLayout();
#ifdef __EMSCRIPTEN__
    Vector2 mouse{};
    const int edge = ReadBrowserPointer(&mouse.x, &mouse.y);
    const bool mousePressed = edge == 1;
    const bool mouseReleased = edge == 2;
#else
    const Vector2 mouse = GetMousePosition();
    const bool mousePressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    const bool mouseReleased = IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
#endif
    const float mouseWheel = GetMouseWheelMove();
    const float screenWidth = static_cast<float>(GetScreenWidth());
    const float screenHeight = static_cast<float>(GetScreenHeight());
    const bool pointerInScene = Contains(layout.scene, mouse);
    const bool pointerInPanel = Contains(layout.controlPanel, mouse);

    BeginDrawing();
    ClearBackground(Color{8, 14, 20, 255});
    DrawRectangleRec({0.0f, 0.0f, screenWidth, headerHeight},
                     Color{9, 15, 20, 255});
    UIComponents::SetInput(mouse, mousePressed, mouseReleased, 0.0f, false);
    UIComponents::SetFontProfile(UIComponents::FontProfile::Banking, 1.0f);
    UIComponents::DrawLabel(24.0f, 22.0f, "PHONEBANK  /  CYBER RANGE", 18,
                            Color{207, 220, 224, 255});

    const float navRight = screenWidth - 20.0f;
    const Rectangle workstationTab{navRight - 134.0f, 15.0f, 134.0f, 38.0f};
    const Rectangle phoneTab{workstationTab.x - 104.0f, 15.0f, 94.0f, 38.0f};
    const Rectangle overviewTab{phoneTab.x - 112.0f, 15.0f, 102.0f, 38.0f};
    const bool clickedOverview = UIComponents::Button(
        overviewTab, "Overview", true,
        cameraMode == AppCameraMode::Overview ? Color{46, 151, 119, 255} :
                                                Color{53, 65, 72, 255});
    const bool clickedPhone = UIComponents::Button(
        phoneTab, "Phone", true,
        activeScreen == AppScreen::Phone ? Color{46, 151, 119, 255} :
                                           Color{53, 65, 72, 255});
    const bool clickedWorkstation = UIComponents::Button(
        workstationTab, "Workstation", true,
        activeScreen == AppScreen::Workstation ? Color{47, 150, 89, 255} :
                                                 Color{53, 65, 72, 255});

    auto selectScreen = [this](AppScreen screen) {
        if (activeScreen != screen) {
            keyboardSurface = InputSurface::ControlPanel;
            pointerCaptured = false;
        }
        activeScreen = screen;
        cameraMode = screen == AppScreen::Phone ?
            AppCameraMode::Phone : AppCameraMode::Workstation;
        camera.Focus(screen == AppScreen::Phone ?
                         Smartphone3D::PhoneFocus() : Smartphone3D::ComputerFocus(),
                     screen == AppScreen::Phone ? 2.45f : 2.85f);
    };
    if (clickedOverview) {
        cameraMode = AppCameraMode::Overview;
        camera.Focus({0.0f, 0.55f, 0.0f}, 7.0f);
    } else if (clickedPhone) {
        selectScreen(AppScreen::Phone);
    } else if (clickedWorkstation) {
        selectScreen(AppScreen::Workstation);
    }
    if (IsKeyPressed(KEY_F1)) selectScreen(AppScreen::Phone);
    else if (IsKeyPressed(KEY_F2)) selectScreen(AppScreen::Workstation);
    else if (IsKeyPressed(KEY_F3)) {
        cameraMode = AppCameraMode::Overview;
        camera.Focus({0.0f, 0.55f, 0.0f}, 7.0f);
    }
    if (IsKeyPressed(KEY_ESCAPE)) {
        cameraMode = AppCameraMode::Overview;
        camera.Focus({0.0f, 0.55f, 0.0f}, 7.0f);
    }

    const Camera3D& beforeUpdate = camera.GetCamera();
    Vector2 phonePointer = NoPointer();
    Vector2 workstationPointer = NoPointer();
    bool overPhoneScreen = false;
    bool overWorkstationScreen = false;
    if (pointerInScene) {
        overPhoneScreen = environment.ScreenCoordinates(
            beforeUpdate, mouse, layout.scene, WorkstationObject::Phone,
            phoneTexture.texture.width, phoneTexture.texture.height, phonePointer);
        overWorkstationScreen = environment.ScreenCoordinates(
            beforeUpdate, mouse, layout.scene, WorkstationObject::Computer,
            workstationTexture.texture.width, workstationTexture.texture.height,
            workstationPointer);
    }
    const bool overActiveScreen = activeScreen == AppScreen::Phone ?
        overPhoneScreen : overWorkstationScreen;
    if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) ||
        IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE))
        cameraDragActive = pointerInScene;
    const bool cameraInputEnabled = pointerInScene || cameraDragActive;
    camera.Update(cameraInputEnabled,
                  pointerInScene && !overActiveScreen ? mouseWheel : 0.0f);
    if (IsMouseButtonReleased(MOUSE_BUTTON_RIGHT) ||
        IsMouseButtonReleased(MOUSE_BUTTON_MIDDLE))
        cameraDragActive = false;

    const Camera3D& activeCamera = camera.GetCamera();
    phonePointer = NoPointer();
    workstationPointer = NoPointer();
    overPhoneScreen = false;
    overWorkstationScreen = false;
    if (pointerInScene) {
        overPhoneScreen = environment.ScreenCoordinates(
            activeCamera, mouse, layout.scene, WorkstationObject::Phone,
            phoneTexture.texture.width, phoneTexture.texture.height, phonePointer);
        overWorkstationScreen = environment.ScreenCoordinates(
            activeCamera, mouse, layout.scene, WorkstationObject::Computer,
            workstationTexture.texture.width, workstationTexture.texture.height,
            workstationPointer);
    }

    WorkstationObject hovered = WorkstationObject::None;
    if (pointerInScene) hovered = environment.Pick(activeCamera, mouse, layout.scene);
    if (mousePressed && hovered != WorkstationObject::None) {
        if (hovered == WorkstationObject::Phone) selectScreen(AppScreen::Phone);
        else if (hovered == WorkstationObject::Computer)
            selectScreen(AppScreen::Workstation);
    }

    const bool activeScreenHit = activeScreen == AppScreen::Phone ?
        overPhoneScreen : overWorkstationScreen;
    const InputSurface hoverSurface = pointerInPanel ? InputSurface::ControlPanel :
        (activeScreenHit ? InputSurface::Device : InputSurface::ControlPanel);
    if (mousePressed) {
        pointerCaptured = true;
        pressedSurface = pointerInPanel ? InputSurface::ControlPanel :
            (activeScreenHit ? InputSurface::Device : InputSurface::ControlPanel);
        keyboardSurface = pressedSurface;
    }
    const InputSurface eventSurface = pointerCaptured ? pressedSurface : hoverSurface;
    if (mouseReleased && pointerCaptured) pointerCaptured = false;

    const bool panelPointerValid = pointerInPanel || eventSurface == InputSurface::ControlPanel;
    const Vector2 panelPointer = pointerInPanel ? mouse : NoPointer();
    const Vector2 activeDevicePointer = activeScreen == AppScreen::Phone ?
        phonePointer : workstationPointer;
    const bool activeDevicePointerValid = activeScreenHit;

    BeginTextureMode(phoneTexture);
    ClearBackground(Color{8, 13, 18, 255});
    UIComponents::SetInput(
        activeScreen == AppScreen::Phone && eventSurface == InputSurface::Device &&
                activeDevicePointerValid ? phonePointer : NoPointer(),
        activeScreen == AppScreen::Phone && eventSurface == InputSurface::Device &&
            mousePressed,
        activeScreen == AppScreen::Phone && eventSurface == InputSurface::Device &&
            mouseReleased,
        activeScreen == AppScreen::Phone && eventSurface == InputSurface::Device ?
            mouseWheel : 0.0f,
        activeScreen == AppScreen::Phone &&
            keyboardSurface == InputSurface::Device);
    const float phoneScale = std::min(
        static_cast<float>(phoneTexture.texture.width) / 420.0f,
        static_cast<float>(phoneTexture.texture.height) / 700.0f);
    UIComponents::SetFontProfile(UIComponents::FontProfile::Banking, phoneScale);
    bankUI.Draw({0.0f, 0.0f, static_cast<float>(phoneTexture.texture.width),
                 static_cast<float>(phoneTexture.texture.height)});
    EndTextureMode();

    BeginTextureMode(workstationTexture);
    ClearBackground(Color{3, 10, 7, 255});
    UIComponents::SetInput(
        activeScreen == AppScreen::Workstation && eventSurface == InputSurface::Device &&
                activeDevicePointerValid ? workstationPointer : NoPointer(),
        activeScreen == AppScreen::Workstation && eventSurface == InputSurface::Device &&
            mousePressed,
        activeScreen == AppScreen::Workstation && eventSurface == InputSurface::Device &&
            mouseReleased,
        activeScreen == AppScreen::Workstation && eventSurface == InputSurface::Device ?
            mouseWheel : 0.0f,
        activeScreen == AppScreen::Workstation &&
            keyboardSurface == InputSurface::Device);
    const float workstationScale = std::min(
        static_cast<float>(workstationTexture.texture.width) / 420.0f,
        static_cast<float>(workstationTexture.texture.height) / 680.0f);
    UIComponents::SetFontProfile(UIComponents::FontProfile::Terminal,
                                 workstationScale * 1.4f);
    hackerUI.Draw({0.0f, 0.0f, static_cast<float>(workstationTexture.texture.width),
                   static_cast<float>(workstationTexture.texture.height)});
    EndTextureMode();

    BeginTextureMode(sceneTexture);
    ClearBackground(Color{12, 19, 26, 255});
    BeginMode3D(activeCamera);
    environment.Draw(hovered, phoneTexture, workstationTexture);
    EndMode3D();
    EndTextureMode();

    DrawTexturePro(sceneTexture.texture,
                   {0.0f, 0.0f, static_cast<float>(sceneTexture.texture.width),
                    -static_cast<float>(sceneTexture.texture.height)},
                   layout.scene, {0.0f, 0.0f}, 0.0f, WHITE);
    DrawRectangleLinesEx(layout.scene, 1.0f, Color{48, 69, 78, 255});
    DrawRectangleRec({0.0f, screenHeight - 28.0f, layout.scene.width, 28.0f},
                     Color{7, 13, 18, 205});
    UIComponents::SetFontProfile(UIComponents::FontProfile::Terminal, 1.0f);
    UIComponents::DrawLabel(16.0f, screenHeight - 21.0f,
                            "Right-drag: orbit   Wheel: zoom   F1/F2: device   F3/Esc: overview", 12,
                            Color{160, 176, 184, 255});

    DrawRectangleRec({layout.scene.width, headerHeight, 1.0f,
                      screenHeight - headerHeight}, Color{47, 67, 75, 255});
    BeginScissorMode(static_cast<int>(layout.controlPanel.x),
                     static_cast<int>(layout.controlPanel.y),
                     static_cast<int>(layout.controlPanel.width),
                     static_cast<int>(layout.controlPanel.height));
    const bool panelEvents = eventSurface == InputSurface::ControlPanel;
    UIComponents::SetInput(
        panelEvents && panelPointerValid ? panelPointer : NoPointer(),
        panelEvents && mousePressed,
        panelEvents && mouseReleased,
        panelEvents && pointerInPanel ? mouseWheel : 0.0f,
        keyboardSurface == InputSurface::ControlPanel);
    if (activeScreen == AppScreen::Phone) {
        const float scale = std::min(layout.controlPanel.width / 420.0f,
                                     layout.controlPanel.height / 700.0f);
        UIComponents::SetFontProfile(UIComponents::FontProfile::Banking, scale);
        bankUI.Draw(layout.controlPanel);
    } else {
        const float scale = std::min(layout.controlPanel.width / 420.0f,
                                     layout.controlPanel.height / 680.0f);
        UIComponents::SetFontProfile(UIComponents::FontProfile::Terminal, scale);
        hackerUI.Draw(layout.controlPanel);
    }
    EndScissorMode();
    EndDrawing();
}

// Creates the window and runs the application loop.
int Renderer::Run() {
    // Create the window and render targets before loading optional fonts.
#ifdef __EMSCRIPTEN__
    // CSS scales the fixed canvas and its input coordinates together.
    SetConfigFlags(0);
#else
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
#endif
    InitWindow(1440, 900, "PhoneBankSimulator - 3D Training Range");
    if (!IsWindowReady()) return 1;
    SetWindowMinSize(900, 640);
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);

    phoneTexture = LoadRenderTexture(phoneTextureWidth, phoneTextureHeight);
    workstationTexture = LoadRenderTexture(workstationTextureWidth,
                                           workstationTextureHeight);
    if (phoneTexture.id == 0 || workstationTexture.id == 0 ||
        !environment.Initialize()) {
        if (phoneTexture.id != 0) UnloadRenderTexture(phoneTexture);
        if (workstationTexture.id != 0) UnloadRenderTexture(workstationTexture);
        environment.Shutdown();
        CloseWindow();
        return 1;
    }
    SetTextureFilter(phoneTexture.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(workstationTexture.texture, TEXTURE_FILTER_BILINEAR);

    Font bankFont = GetFontDefault();
    Font terminalFont = GetFontDefault();
    bool unloadBankFont = false;
    bool unloadTerminalFont = false;
    const char* bankFontPath = "C:/Windows/Fonts/segoeui.ttf";
    const char* terminalFontPath = "C:/Windows/Fonts/consola.ttf";
    if (FileExists(bankFontPath)) {
        bankFont = LoadFontEx(bankFontPath, 64, nullptr, 0);
        unloadBankFont = bankFont.texture.id != 0;
    }
    if (FileExists(terminalFontPath)) {
        terminalFont = LoadFontEx(terminalFontPath, 64, nullptr, 0);
        unloadTerminalFont = terminalFont.texture.id != 0;
    }
    UIComponents::SetFonts(bankFont, terminalFont);

    // Start the scene focused on the phone and keep the API running with the window.
    camera.Focus(Smartphone3D::PhoneFocus(), 2.45f);
#ifndef __EMSCRIPTEN__
    apiServer.Start();
#endif
    int result = 0;
    while (!WindowShouldClose()) {
        if (IsKeyPressed(KEY_F11)) ToggleFullscreen();
        const AppLayout layout = GetLayout();
        if (!EnsureSceneTexture(layout.scene)) {
            std::cerr << "Unable to resize the 3D scene render target.\n";
            result = 1;
            break;
        }
        DrawScene();
#ifdef __EMSCRIPTEN__
        if (EM_ASM_INT({ return !!Module.dirty; })) {
            FlushBrowserDatabase();
        }
#endif
    }

    // Release every resource that was created during startup.
#ifndef __EMSCRIPTEN__
    apiServer.Stop();
#endif
    environment.Shutdown();
    if (sceneTexture.id != 0) UnloadRenderTexture(sceneTexture);
    UnloadRenderTexture(phoneTexture);
    UnloadRenderTexture(workstationTexture);
    if (unloadBankFont) UnloadFont(bankFont);
    if (unloadTerminalFont) UnloadFont(terminalFont);
    CloseWindow();
    return result;
}
