// ZenClient - builds the selected ZenMap inside the game's level.
#pragma once
#include <string>
#include "unity.hpp"

void ActionMapSelect(const std::string& id);   // any thread; "" = original level. The package is verified first
std::string MapWorldStatus();                  // any thread; one line for the Maps tab

// Unity main thread
void MapWorldInit();
// player = the MobileFPS component (may be null); active = the player is being updated (awake, not caught)
void MapWorldTick(bool inGame, Il2CppObject* player, bool active, int day, void (*teleport)(U::V3));
