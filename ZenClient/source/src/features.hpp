#pragma once
#include <string>
#include "state.hpp"

int NpcTypeCount();                // enemy types known to the hitboxes; the index is a bit of Config::espNpcMask
const char* NpcTypeName(int i);

bool FeaturesInit();            // call from a thread attached to il2cpp, after MinHook init

// UI-thread entry points (they post work to the Unity main thread)
void ActionGiveCoins(double amount, bool set);  // set=true: balance = amount
void ActionGame(int act);       // BA_Restart, BA_Pause, BA_ToMenu: the methods of the game's own pause menu
void ActionPvp(bool start);     // game modes: start the chosen one / leave to the main menu
void ActionGiveItem(int i);      // index in kGameItems (items.hpp): into the hands of the player
void ActionUiPress(const UiElem& e, int dir = 0, float value = 0.f);  // dir: dropdown step

// Render-thread hooks for the dev command channel
void DevPostRender(const std::string& cmd);
bool DevPopRender(std::string& out);
