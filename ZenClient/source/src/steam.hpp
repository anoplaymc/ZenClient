// ZenClient - the Steam that the game itself has started: friends, rooms (lobbies), invitations and the messages between
// the players. Only the exports of the game's own steam_api64.dll are called; nothing is started or shut down here.
#pragma once
#include <string>
#include <vector>
#include "net.hpp"

namespace steam {
using net::Id;
using Finder = void* (*)(const char* name);
enum Access { AC_Friends, AC_Invite, AC_Code };
enum EventKind { EV_Entered, EV_Failed, EV_Left, EV_Invited, EV_Accepted };      // Invited: a friend asks; Accepted: the invitation was accepted in Steam
struct Event { int kind = 0; Id who = 0, room = 0; std::string text; };

bool Attach(Finder f, std::string& missing);        // false: an export is missing
// The game takes the callbacks of Steam out of a queue; the hook only looks at what passes by.
void* NextTarget();
extern bool (*o_Next)(int pipe, void* msg);
bool hk_Next(int pipe, void* msg);

void Tick(double now);                              // the main thread, every frame
int State();                                        // net::SteamState
std::string Why();
std::string MyName();
bool Busy();                                        // a room is being opened or entered
bool Create(int access, int size);
bool Join(Id room);
void Leave();
Id Room();
bool Invite(Id who);
bool InviteWindow();                                // the overlay of Steam; false: it is not there
int Size();                                         // how many the room holds
bool Friends(std::vector<net::FriendView>& out, int most);      // the list, at most so many of them in one call; true: it is complete
std::shared_ptr<const net::Picture> PictureOf(Id who);          // nullptr: there is none, or not yet
bool Take(Event& e);
net::Wire& Line();
struct Counts { long long seen = 0; bool own = false; };      // how often the queue was asked; own: the queue is emptied here
Counts Stats();
} // namespace steam
