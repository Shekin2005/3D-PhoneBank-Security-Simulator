// Implements the 3D phone and workstation models and screen picking.
#include "Smartphone3D.h"
#include "raymath.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float phoneX = -1.05f;
constexpr float phoneY = 0.84f;
constexpr float phoneZ = 0.48f;
constexpr float phoneBodyWidth = 0.72f;
constexpr float phoneBodyHeight = 1.54f;
constexpr float phoneScreenWidth = 0.60f;
constexpr float phoneScreenHeight = 1.30f;
constexpr float phoneScreenZ = 0.57f;
constexpr float monitorX = 0.98f;
constexpr float monitorY = 0.82f;
constexpr float monitorZ = -0.53f;
constexpr float monitorScreenWidth = 1.40f;
constexpr float monitorScreenHeight = 0.7875f;
constexpr float monitorScreenZ = -0.447f;
const BoundingBox phoneBounds{
    {phoneX - phoneBodyWidth / 2.0f, phoneY - phoneBodyHeight / 2.0f, phoneZ - 0.08f},
    {phoneX + phoneBodyWidth / 2.0f, phoneY + phoneBodyHeight / 2.0f, phoneZ + 0.08f}};
const BoundingBox computerBounds{{0.18f, 0.20f, -0.60f}, {1.78f, 1.40f, -0.40f}};

// Allocates and uploads the reusable quad used to display device screens.
Mesh MakeScreenMesh() {
    Mesh mesh{};
    mesh.vertexCount = 4;
    mesh.triangleCount = 2;
    mesh.vertices = static_cast<float*>(MemAlloc(sizeof(float) * 12));
    mesh.texcoords = static_cast<float*>(MemAlloc(sizeof(float) * 8));
    mesh.normals = static_cast<float*>(MemAlloc(sizeof(float) * 12));
    mesh.indices = static_cast<unsigned short*>(MemAlloc(sizeof(unsigned short) * 6));
    if (!mesh.vertices || !mesh.texcoords || !mesh.normals || !mesh.indices) {
        if (mesh.vertices) MemFree(mesh.vertices);
        if (mesh.texcoords) MemFree(mesh.texcoords);
        if (mesh.normals) MemFree(mesh.normals);
        if (mesh.indices) MemFree(mesh.indices);
        return {};
    }
    const float vertices[] = {
        -0.5f, -0.5f, 0.0f, 0.5f, -0.5f, 0.0f,
         0.5f,  0.5f, 0.0f, -0.5f, 0.5f, 0.0f
    };
    const float texcoords[] = {0.0f, 0.0f, 1.0f, 0.0f,
                               1.0f, 1.0f, 0.0f, 1.0f};
    const float normals[] = {
        0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f,
        0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f
    };
    const unsigned short indices[] = {0, 1, 2, 0, 2, 3};
    std::copy(vertices, vertices + 12, mesh.vertices);
    std::copy(texcoords, texcoords + 8, mesh.texcoords);
    std::copy(normals, normals + 12, mesh.normals);
    std::copy(indices, indices + 6, mesh.indices);
    UploadMesh(&mesh, false);
    return mesh;
}

// Draws a rounded rectangular device body from cubes and corner spheres.
void DrawRoundedPrism(Vector3 center, float width, float height, float depth,
                      float radius, Color color) {
    radius = std::min(radius, std::min(width, height) * 0.5f);
    DrawCubeV(center, {width - 2.0f * radius, height, depth}, color);
    DrawCubeV(center, {width, height - 2.0f * radius, depth}, color);
    for (const float sideX : {-1.0f, 1.0f}) {
        for (const float sideY : {-1.0f, 1.0f}) {
            DrawSphere({center.x + sideX * (width / 2.0f - radius),
                        center.y + sideY * (height / 2.0f - radius),
                        center.z},
                       radius, color);
        }
    }
}

// Builds a camera ray from a pointer position inside the 3D viewport.
Ray GetViewportMouseRay(Vector2 mouse, const Camera3D& camera, Rectangle viewport) {
    const float normalizedX = 2.0f * (mouse.x - viewport.x) / viewport.width - 1.0f;
    const float normalizedY = 1.0f - 2.0f * (mouse.y - viewport.y) / viewport.height;
    const Vector3 forward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
    const Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, camera.up));
    const Vector3 up = Vector3CrossProduct(right, forward);
    const float halfFov = camera.fovy * DEG2RAD * 0.5f;
    const float verticalScale = std::tan(halfFov);
    const float horizontalScale = verticalScale * viewport.width / viewport.height;
    const Vector3 direction = Vector3Normalize(Vector3Add(
        forward, Vector3Add(Vector3Scale(right, normalizedX * horizontalScale),
                            Vector3Scale(up, normalizedY * verticalScale))));
    return {camera.position, direction};
}
}

// Creates the reusable screen mesh once.
bool Smartphone3D::Initialize() {
    if (screenModelReady) return true;
    Mesh mesh = MakeScreenMesh();
    if (!mesh.vertices || !mesh.indices) return false;
    screenModel = LoadModelFromMesh(mesh);
    screenModelReady = screenModel.meshCount > 0 && screenModel.materialCount > 0;
    return screenModelReady;
}

// Unloads the reusable screen model.
void Smartphone3D::Shutdown() {
    if (screenModelReady) {
        UnloadModel(screenModel);
        screenModel = {};
        screenModelReady = false;
    }
}

// Returns the phone camera-focus coordinates.
Vector3 Smartphone3D::PhoneFocus() {
    return {phoneX, phoneY, phoneZ};
}

// Returns the monitor camera-focus coordinates.
Vector3 Smartphone3D::ComputerFocus() {
    return {monitorX, monitorY, monitorZ};
}

// Draws the complete 3D workstation scene.
void Smartphone3D::Draw(WorkstationObject hovered, RenderTexture2D phoneScreen,
                        RenderTexture2D monitorScreen) const {
    DrawPlane({0.0f, -0.14f, 0.0f}, {14.0f, 14.0f}, Color{19, 25, 32, 255});
    DrawCubeV({0.0f, -0.02f, 0.0f}, {4.5f, 0.20f, 3.0f}, Color{72, 51, 40, 255});
    for (const float x : {-2.05f, 2.05f}) {
        for (const float z : {-1.30f, 1.30f}) {
            DrawCubeV({x, -0.65f, z}, {0.16f, 1.10f, 0.16f}, Color{48, 36, 31, 255});
        }
    }

    DrawCylinder({-1.78f, 0.12f, 0.58f}, 0.17f, 0.17f, 0.045f, 20,
                 Color{34, 39, 43, 255});
    DrawCylinder({-1.78f, 0.29f, 0.58f}, 0.105f, 0.105f, 0.30f, 16,
                 Color{82, 91, 94, 255});

    DrawCubeV({0.48f, 0.105f, 0.58f}, {1.02f, 0.05f, 0.38f},
              Color{22, 27, 32, 255});
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 11; ++col) {
            DrawCubeV({0.08f + col * 0.08f, 0.143f, 0.45f + row * 0.083f},
                      {0.064f, 0.022f, 0.055f}, Color{91, 101, 109, 255});
        }
    }
    DrawCubeV({1.38f, 0.145f, 0.58f}, {0.16f, 0.09f, 0.24f},
              Color{32, 38, 44, 255});

    DrawCubeV({0.98f, 0.17f, monitorZ + 0.35f}, {1.58f, 0.12f, 0.90f},
              Color{30, 34, 39, 255});
    DrawCubeV({0.98f, 0.235f, monitorZ + 0.35f}, {1.46f, 0.018f, 0.78f},
              Color{65, 72, 78, 255});
    DrawCubeV({monitorX, monitorY, monitorZ}, {1.58f, 1.10f, 0.10f},
              hovered == WorkstationObject::Computer ? Color{81, 127, 163, 255} :
                                                       Color{31, 37, 42, 255});
    DrawCubeV({monitorX, monitorY, monitorZ + 0.064f}, {1.46f, 0.82f, 0.018f},
              Color{2, 11, 12, 255});
    if (screenModelReady) {
        SetMaterialTexture(&screenModel.materials[0], MATERIAL_MAP_DIFFUSE,
                           monitorScreen.texture);
        DrawModelEx(screenModel, {monitorX, monitorY, monitorScreenZ},
                    {0.0f, 0.0f, 1.0f}, 0.0f,
                    {monitorScreenWidth, monitorScreenHeight, 1.0f}, WHITE);
    }
    DrawCubeV({monitorX, 0.31f, monitorZ + 0.18f}, {0.32f, 0.16f, 0.27f},
              Color{43, 49, 56, 255});
    DrawCubeV({monitorX, 0.21f, monitorZ + 0.18f}, {0.92f, 0.03f, 0.10f},
              Color{103, 111, 115, 255});
    DrawSphere({1.63f, 0.24f, monitorZ + 0.35f}, 0.025f,
               Color{32, 220, 126, 255});

    DrawSphere({1.78f, 1.82f, -0.74f}, 0.12f, Color{255, 194, 123, 255});
    DrawCylinder({1.78f, 1.58f, -0.74f}, 0.035f, 0.035f, 0.42f, 12,
                 Color{78, 70, 59, 255});
    DrawCylinder({1.78f, 1.37f, -0.62f}, 0.22f, 0.02f, 0.16f, 16,
                 Color{78, 70, 59, 255});

    DrawPhone(hovered, phoneScreen.texture);
}

// Draws the complete 3D workstation scene.
void Smartphone3D::DrawPhone(WorkstationObject hovered, Texture2D screen) const {
    const Color frame = hovered == WorkstationObject::Phone ?
        Color{69, 113, 140, 255} : Color{27, 31, 36, 255};
    // Draws a rounded-looking rectangular prism from cubes and spheres.
    DrawRoundedPrism({phoneX, phoneY, phoneZ}, phoneBodyWidth, phoneBodyHeight,
                     0.14f, 0.085f, frame);
    DrawCubeV({phoneX, phoneY, phoneZ + 0.079f}, {0.65f, 1.43f, 0.018f},
              Color{4, 7, 11, 255});
    if (screenModelReady) {
        SetMaterialTexture(&screenModel.materials[0], MATERIAL_MAP_DIFFUSE, screen);
        DrawModelEx(screenModel, {phoneX, phoneY, phoneScreenZ},
                    {0.0f, 0.0f, 1.0f}, 0.0f,
                    {phoneScreenWidth, phoneScreenHeight, 1.0f}, WHITE);
    }
    DrawCubeV({phoneX, phoneY + 0.755f, phoneZ + 0.093f},
              {0.12f, 0.018f, 0.012f}, Color{60, 67, 74, 255});
    DrawCubeV({phoneX + 0.377f, phoneY + 0.23f, phoneZ},
              {0.035f, 0.16f, 0.055f}, Color{83, 91, 96, 255});
    DrawCubeV({phoneX - 0.377f, phoneY + 0.30f, phoneZ},
              {0.035f, 0.12f, 0.055f}, Color{83, 91, 96, 255});
    DrawCubeV({phoneX - 0.377f, phoneY + 0.08f, phoneZ},
              {0.035f, 0.12f, 0.055f}, Color{83, 91, 96, 255});
}

// Ray-tests phone and monitor bounding boxes.
WorkstationObject Smartphone3D::Pick(const Camera3D& camera, Vector2 mouse,
                                     Rectangle viewport) const {
    if (viewport.width <= 0.0f || viewport.height <= 0.0f) return WorkstationObject::None;
    const Ray ray = GetViewportMouseRay(mouse, camera, viewport);
    const RayCollision phone = GetRayCollisionBox(ray, phoneBounds);
    const RayCollision computer = GetRayCollisionBox(ray, computerBounds);
    if (phone.hit && (!computer.hit || phone.distance < computer.distance))
        return WorkstationObject::Phone;
    if (computer.hit) return WorkstationObject::Computer;
    return WorkstationObject::None;
}

// Maps mouse rays onto one device screen texture.
bool Smartphone3D::ScreenCoordinates(const Camera3D& camera, Vector2 mouse,
                                     Rectangle viewport, WorkstationObject object,
                                     int textureWidth, int textureHeight,
                                     Vector2& coordinates) const {
    if (textureWidth <= 0 || textureHeight <= 0 ||
        viewport.width <= 0.0f || viewport.height <= 0.0f)
        return false;
    float centerX = 0.0f;
    float centerY = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
    float z = 0.0f;
    if (object == WorkstationObject::Phone) {
        centerX = phoneX;
        centerY = phoneY;
        width = phoneScreenWidth;
        height = phoneScreenHeight;
        z = phoneScreenZ;
    } else if (object == WorkstationObject::Computer) {
        centerX = monitorX;
        centerY = monitorY;
        width = monitorScreenWidth;
        height = monitorScreenHeight;
        z = monitorScreenZ;
    } else {
        return false;
    }

    const Vector3 bottomLeft{centerX - width / 2.0f, centerY - height / 2.0f, z};
    const Vector3 bottomRight{centerX + width / 2.0f, centerY - height / 2.0f, z};
    const Vector3 topRight{centerX + width / 2.0f, centerY + height / 2.0f, z};
    const Vector3 topLeft{centerX - width / 2.0f, centerY + height / 2.0f, z};
    const RayCollision collision = GetRayCollisionQuad(
        // Converts viewport mouse coordinates into a 3D camera ray.
        GetViewportMouseRay(mouse, camera, viewport),
        bottomLeft, bottomRight, topRight, topLeft);
    if (!collision.hit) return false;

    const float u = std::clamp((collision.point.x - bottomLeft.x) / width, 0.0f, 1.0f);
    const float v = std::clamp((topLeft.y - collision.point.y) / height, 0.0f, 1.0f);
    coordinates = {u * static_cast<float>(textureWidth),
                   v * static_cast<float>(textureHeight)};
    return true;
}
