// ZenClient Launcher - updates from GitHub (branch ZEN_BRANCH). Two channels, each with its own repository:
//   stable (ZEN_REPO)      - update.json decides whether an update is required (min_version)
//   beta   (ZEN_BETA_REPO) - early access, every update is required
// The choice and the channel the installed files came from are kept in ZenClient\launcher.ini.
// update.json in the root of the repository names the version; an update replaces the whole client with the
// contents of the repository. The version update.json states is the one that counts, also after the installation.
#pragma once
#include <cstdint>
#include <functional>
#include <string>

namespace upd {

enum Channel { Stable = 0, Beta = 1 };
enum class State { Checking, Latest, Available, Downloading, Installing, Restart, Failed };
struct Info {
    State state = State::Checking;
    std::string current, version, notes, error;
    int channel = Stable;     // the chosen one
    bool found = false;       // there is something to install (also after a failed installation)
    bool required = false;    // the installed version is older than min_version, or the channel is beta
    bool back = false;        // from beta back to the stable version, which may have a lower number
    uint64_t bytes = 0;       // downloaded so far
};

void Start(const std::wstring& dir, unsigned long waitPid);   // async: tidies up after the last update, then checks
bool SetChannel(int channel); // async: remembers the choice and checks again; false while an update is being installed
bool Recheck();
void Install();               // async; ends with Restart (start the new ZenClient.exe) or Failed
Info Get();
bool Busy();                  // downloading or replacing files: do not start the game
bool Swapping();              // files are being replaced: do not exit

// ---- building blocks (also used by the tests). dir ends with a backslash
void Recover(const std::wstring& dir);     // finishes the rollback of an installation that was cut off
bool InstallZip(const std::wstring& dir, const std::string& zip, const std::string& current, std::string* err, bool anyVersion = false);
std::string CurrentVersion(const std::wstring& dir);
int VersionCompare(const std::string& a, const std::string& b);   // <0, 0, >0
bool ParseManifest(const std::string& json, std::string& version, std::string& minVersion, std::string& notes, std::string* err);
uint32_t Crc32(const std::string& s);
// Downloads one address. status = HTTP code, 0 = no connection
using Fetch = std::function<bool(const std::string& url, uint64_t limit, const std::function<void(uint64_t)>& got, std::string& out, int& status)>;
extern Fetch g_fetch;
extern int g_cutAfter;        // tests only: the "power" goes off after this many moved files

} // namespace upd
