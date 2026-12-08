// Implements shared drawing, text, and input helpers for UI screens.
#include "UIComponents.h"
#include <algorithm>
#include <cmath>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <cstdlib>
EM_ASYNC_JS(char*, EditTouchField, (const char* label, const char* current, int secret), {
    const dialog = document.createElement('dialog');
    const form = document.createElement('form');
    form.method = 'dialog';
    const caption = document.createElement('label');
    caption.textContent = UTF8ToString(label);
    const field = document.createElement('input');
    field.type = secret ? 'password' : 'text';
    field.value = UTF8ToString(current);
    field.maxLength = 64;
    caption.append(field);
    const done = document.createElement('button');
    done.value = 'save'; done.textContent = 'Done';
    form.append(caption, done);
    dialog.append(form);
    document.body.append(dialog);
    const result = new Promise(resolve => dialog.addEventListener('close', resolve, { once: true }));
    // Keep typing in the form out of raylib's canvas keyboard queue.
    for (const type of ['keydown','keypress','keyup'])
        dialog.addEventListener(type, event => event.stopPropagation());
    dialog.showModal();
    field.focus();
    await result;
    const value = dialog.returnValue === 'save' ? stringToNewUTF8(field.value) : 0;
    dialog.remove();
    return value;
});
#endif

namespace UIComponents {
namespace {
Font bankingFont{};
Font terminalFont{};
FontProfile activeProfile = FontProfile::Banking;
float fontScale = 1.0f;
Vector2 pointer{};
bool pointerPressed = false;
bool pointerReleased = false;
bool keyboardEnabled = true;
float wheel = 0.0f;

// Chooses the active UI font, falling back to raylib's default font.
Font ActiveFont() {
    const Font selected = activeProfile == FontProfile::Banking ? bankingFont : terminalFont;
    return selected.texture.id == 0 ? GetFontDefault() : selected;
}

// Draws text with the selected font and current UI scale.
void DrawTextUI(const std::string& text, Vector2 position, float size, Color color) {
    DrawTextEx(ActiveFont(), text.c_str(), position, size * fontScale, 0.0f, color);
}
}

void SetFonts(Font banking, Font terminal) {
    bankingFont = banking;
    terminalFont = terminal;
}

void SetFontProfile(FontProfile profile, float scale) {
    activeProfile = profile;
    fontScale = scale > 0.0f ? scale : 1.0f;
}

float FontScale() {
    return fontScale;
}

void SetInput(Vector2 mappedPointer, bool pressed, bool released, float pointerWheel, bool acceptKeyboard) {
    pointer = mappedPointer;
    pointerPressed = pressed;
    pointerReleased = released;
    wheel = pointerWheel;
    keyboardEnabled = acceptKeyboard;
}

Vector2 Pointer() {
    return pointer;
}

bool PointerPressed() {
    return pointerPressed;
}

bool PointerReleased() {
    return pointerReleased;
}

bool KeyboardEnabled() {
    return keyboardEnabled;
}

float Wheel() {
    return wheel;
}

void DrawPanel(Rectangle bounds, const char* title, Color accent) {
    DrawRectangleRounded(bounds, 0.035f, 14, Color{13, 19, 26, 244});
    DrawRectangleRoundedLinesEx(bounds, 0.035f, 14, 2.0f, Color{81, 100, 111, 210});
    DrawRectangleRec({bounds.x + 1.0f, bounds.y + 1.0f, bounds.width - 2.0f, 5.0f}, accent);
    DrawTextUI(title, {bounds.x + 20.0f, bounds.y + 17.0f}, 22.0f, RAYWHITE);
}

void DrawLabel(float x, float y, const std::string& text, int size, Color color) {
    DrawTextUI(text, {x, y}, static_cast<float>(size), color);
}

bool Button(Rectangle bounds, const std::string& text, bool enabled, Color accent) {
    const bool hovered = CheckCollisionPointRec(pointer, bounds);
    const Color fill = !enabled ? Color{47, 54, 59, 255} :
        (hovered ? Color{static_cast<unsigned char>(std::min(accent.r + 28, 255)),
                         static_cast<unsigned char>(std::min(accent.g + 28, 255)),
                         static_cast<unsigned char>(std::min(accent.b + 28, 255)), 255} : accent);
    DrawRectangleRounded(bounds, 0.2f, 8, fill);
    const float fontSize = 16.0f * fontScale;
    const Vector2 textSize = MeasureTextEx(ActiveFont(), text.c_str(), fontSize, 0.0f);
    DrawTextEx(ActiveFont(), text.c_str(),
               {bounds.x + (bounds.width - textSize.x) / 2.0f,
                bounds.y + (bounds.height - textSize.y) / 2.0f},
               fontSize, 0.0f, enabled ? RAYWHITE : Color{154, 161, 164, 255});
    return enabled && hovered && PointerReleased();
}

bool TextField(Rectangle bounds, const char* label, std::string& value, bool& focused, bool secret) {
    DrawTextUI(label, {bounds.x, bounds.y - 20.0f}, 14.0f, Color{173, 188, 195, 255});
    const bool mousePressed = PointerPressed();
    const bool clicked = mousePressed && CheckCollisionPointRec(pointer, bounds);
    if (mousePressed && !clicked) focused = false;
    if (clicked) focused = true;
#ifdef __EMSCRIPTEN__
    if (clicked && EM_ASM_INT({ return matchMedia('(pointer: coarse)').matches; })) {
        if (char* entered = EditTouchField(label, value.c_str(), secret)) {
            value.assign(entered);
            std::free(entered);
        }
        while (GetCharPressed() > 0) {}
    }
#endif
    DrawRectangleRounded(bounds, 0.12f, 6, Color{22, 29, 36, 255});
    DrawRectangleRoundedLinesEx(bounds, 0.12f, 6, focused ? 2.0f : 1.0f,
                                focused ? Color{73, 198, 161, 255} : Color{64, 77, 86, 255});
    std::string shown = secret ? std::string(value.size(), '*') : value;
    const int maxChars = std::max(1, static_cast<int>(
        (bounds.width - 20.0f) / (9.0f * fontScale)));
    if (shown.size() > static_cast<size_t>(maxChars)) shown = shown.substr(shown.size() - maxChars);
    DrawTextUI(shown, {bounds.x + 10.0f, bounds.y + 11.0f}, 18.0f, RAYWHITE);
    if (focused && keyboardEnabled) {
        int key = GetCharPressed();
        while (key > 0) {
            if (key >= 32 && key <= 125 && value.size() < 64) value.push_back(static_cast<char>(key));
            key = GetCharPressed();
        }
        if (IsKeyPressed(KEY_BACKSPACE) && !value.empty()) value.pop_back();
    }
    return clicked;
}

void DrawNotice(Rectangle bounds, const std::string& text, bool success) {
    if (text.empty()) return;
    const unsigned char warning = static_cast<unsigned char>(112 + 24 * (0.5 + 0.5 * sin(GetTime() * 7.0)));
    const Color tint = success ? Color{21, 95, 70, 240} : Color{warning, 42, 39, 240};
    DrawRectangleRounded(bounds, 0.1f, 6, tint);
    DrawTextUI(text, {bounds.x + 10.0f, bounds.y + 8.0f}, 14.0f, RAYWHITE);
}

}
