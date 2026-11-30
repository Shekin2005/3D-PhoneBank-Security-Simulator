// Declares shared UI drawing and input helpers.
#pragma once

#include "raylib.h"
#include <string>

namespace UIComponents {
// Selects which UI font is active.
enum class FontProfile { Banking, Terminal };

// Sets the banking and terminal fonts.
void SetFonts(Font banking, Font terminal);
// Selects a font profile and positive UI scale.
void SetFontProfile(FontProfile profile, float scale);
// Returns the active UI font scale.
float FontScale();
// Updates pointer, wheel, and keyboard input state.
void SetInput(Vector2 pointer, bool pressed, bool released, float wheel, bool keyboardEnabled);
// Returns the current mapped pointer position.
Vector2 Pointer();
// Reports whether the pointer was pressed this frame.
bool PointerPressed();
// Reports whether the pointer was released this frame.
bool PointerReleased();
// Reports whether keyboard input is enabled.
bool KeyboardEnabled();
// Returns the frame's pointer-wheel delta.
float Wheel();
// Draws a rounded panel with a title and accent.
void DrawPanel(Rectangle bounds, const char* title, Color accent);
// Draws text using the active font profile.
void DrawLabel(float x, float y, const std::string& text, int size = 18, Color color = RAYWHITE);
// Draws a button and reports activation on pointer release.
bool Button(Rectangle bounds, const std::string& text, bool enabled = true, Color accent = Color{57, 153, 126, 255});
// Draws and handles a focused text field.
bool TextField(Rectangle bounds, const char* label, std::string& value, bool& focused, bool secret = false);
// Draws a transient success or warning notice.
void DrawNotice(Rectangle bounds, const std::string& text, bool success);
}
