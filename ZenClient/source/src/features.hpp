#pragma once
#include <string>
#include "state.hpp"
#include "world.hpp"
#include "guide.hpp"
#include "nav.hpp"
#include "timer.hpp"

int NpcTypeCount();                // enemy types known to the hitboxes; the index is a bit of Config::espNpcMask
const char* NpcTypeName(int i);

bool FeaturesInit();            // call from a thread attached to il2cpp, after MinHook init

// UI-thread entry points (they post work to the Unity main thread)
void ActionGiveCoins(double amount, bool set);  // set=true: balance = amount
void ActionGame(int act);       // BA_Restart, BA_Pause, BA_ToMenu: the methods of the game's own pause menu
void ActionPvp(bool start, int mode = -1);     // game modes: start the chosen one / leave to the main menu
void ActionGiveItem(int i);      // index in kGameItems (items.hpp): into the hands of the player
enum WorldAct { WA_Goto, WA_Rewind, WA_Mark, WA_GoMark, WA_DelMark, WA_ClearMap, WA_ClearRuns };
void ActionWorld(int act, float x = 0, float y = 0, float z = 0, const std::string& name = "");      // Goto: a place; Rewind: seconds; marks: index, -1 the last
void ActionRules(const std::vector<world::Rule>& r);
inline constexpr int kTabFindId = 17, kTabRouteId = 18;       // the menu tabs that need the things lying in the level
enum GuideAct { GA_Next, GA_Prev, GA_Jump, GA_Find, GA_FindOff, GA_MomentSave, GA_MomentLoad, GA_MomentDrop, GA_TopSpeed };
void ActionGuide(int act, int i = -1, const std::string& name = "");      // Find: index in kGameItems, or -1 and the name of the thing
void ActionRoute(const guide::Route& r, bool keep);         // keep: the same route after an edit
void ActionKit(const guide::Kit& k);
inline constexpr int kTabNaviId = 21, kTabEscapeId = 22, kTabGhostId = 23, kTabHudId = 24, kTabNetId = 25;
enum NavAct { NA_Hide, NA_Rebuild, NA_GhostKeep, NA_GhostPlay, NA_GhostStop, NA_GhostStart, NA_GhostNear, NA_GhostDelete, NA_GhostRename, NA_GhostList, NA_GhostRec };
void ActionNav(int act, const std::string& file = "", const std::string& name = "");      // Hide: the way to a hiding place, on and off; GhostPlay: a file, "" the last run
inline constexpr int kTabHomeId = 11;
enum NetAct { NT_Create, NT_Join, NT_Code, NT_Leave, NT_Invite, NT_Overlay, NT_Refuse, NT_Chat, NT_Ping, NT_Start };
void ActionNet(int act, uint64_t id = 0, const std::string& text = "");      // Join: a room; Invite: a friend; Code, Chat: the text; Start: the run of the room
enum TimerAct { TA_Delete, TA_Clear };
void ActionTimer(int act, int exit = 0, int diff = 0);       // the records of the timer
void ActionUiNative();   // the game's own menu look on / off
void ActionUiPress(const UiElem& e, int dir = 0, float value = 0.f);  // dir: dropdown step

// Render-thread hooks for the dev command channel
void DevPostRender(const std::string& cmd);
bool DevPopRender(std::string& out);
