#pragma once
#include <string>
#include "state.hpp"
#include "world.hpp"
#include "guide.hpp"

int NpcTypeCount();                // enemy types known to the hitboxes; the index is a bit of Config::espNpcMask
const char* NpcTypeName(int i);

bool FeaturesInit();            // call from a thread attached to il2cpp, after MinHook init

// UI-thread entry points (they post work to the Unity main thread)
void ActionGiveCoins(double amount, bool set);  // set=true: balance = amount
void ActionGame(int act);       // BA_Restart, BA_Pause, BA_ToMenu: the methods of the game's own pause menu
void ActionPvp(bool start);     // game modes: start the chosen one / leave to the main menu
void ActionGiveItem(int i);      // index in kGameItems (items.hpp): into the hands of the player
enum WorldAct { WA_Goto, WA_Rewind, WA_Mark, WA_GoMark, WA_DelMark, WA_ClearMap, WA_ClearRuns };
void ActionWorld(int act, float x = 0, float y = 0, float z = 0, const std::string& name = "");      // Goto: a place; Rewind: seconds; marks: index, -1 the last
void ActionRules(const std::vector<world::Rule>& r);
inline constexpr int kTabFindId = 17, kTabRouteId = 18;       // the menu tabs that need the things lying in the level
enum GuideAct { GA_Next, GA_Prev, GA_Jump, GA_Find, GA_FindOff, GA_MomentSave, GA_MomentLoad, GA_MomentDrop, GA_TopSpeed };
void ActionGuide(int act, int i = -1, const std::string& name = "");      // Find: index in kGameItems, or -1 and the name of the thing
void ActionRoute(const guide::Route& r, bool keep);         // keep: the same route after an edit
void ActionKit(const guide::Kit& k);
void ActionUiPress(const UiElem& e, int dir = 0, float value = 0.f);  // dir: dropdown step

// Render-thread hooks for the dev command channel
void DevPostRender(const std::string& cmd);
bool DevPopRender(std::string& out);
