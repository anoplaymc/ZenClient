// ZenClient - blurred copy of what is already on the screen ("frosted glass"). Used by the menu and by the launcher.
// BlurCapture puts a command into a draw list: when it is executed, everything drawn so far is copied and blurred into
// one texture. BlurRect then paints a piece of that texture. Several captures in a frame are allowed: each one is valid
// for what is drawn after it.
#pragma once
#include "imgui.h"
struct ID3D11Device;
struct ID3D11DeviceContext;

// Before the frame is built. Creates or resizes the textures for a target of this size and DXGI format; false = no blur
// (nothing is drawn then, the interface falls back to plain colours).
bool BlurPrepare(ID3D11Device* dev, ID3D11DeviceContext* ctx, int w, int h, int format);
void BlurOff();                  // no blur in this frame
bool BlurReady();
void BlurSettings(float power, float saturation);       // power 0..1, saturation 0 (grey) .. 2
void BlurCapture(ImDrawList* dl);
void BlurRect(ImDrawList* dl, ImVec2 a, ImVec2 b, float rounding, float alpha, ImDrawFlags flags = 0);
void BlurShutdown();
