#pragma once

void UiInit(float width, float height);
void UiOnResize(float width, float height);
void UiPreFrame();            // before ImGui::NewFrame (font rebuilds)
bool UiWantsBlur();       // the look uses the blurred picture: prepare it before UiFrame
void UiFrame(float dt);
int UiMenuKeyVk();
const char* UiMenuKeyName();
bool UiWantsInput();          // ZenClient menu open or the custom main-menu UI is shown
void UiSetMenuOpen(bool open);
bool UiPauseActive();         // the custom pause menu is on screen and interactive
bool UiCapturingKey();        // the key bind tab waits for a key
void UiCancelKey();
bool UiKeyUsed(int vk);       // the key is bound to something
void UiKeyDown(int vk);       // a key was pressed: assigns it or runs its action
bool UiCustomActive();        // the custom main-menu UI is on screen and interactive
