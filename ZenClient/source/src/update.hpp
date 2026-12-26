// ZenClient - updates from the files of the GitHub repository (ZEN_REPO, branch ZEN_BRANCH): update.json in its root
// lists the new files, which lie at their usual places in the repository. Prepared by tools\New-Update.ps1.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

enum class UpState { Idle, Checking, Latest, Available, Downloading, Ready, Failed };   // Ready = installed, works after a restart
struct UpInfo {
    UpState state = UpState::Idle;
    std::string version, notes, error;
    bool required = false;      // the installed version is older than min_version of update.json
    bool found = false;         // a newer version is known (also after a failed download)
    float progress = 0.f;
    uint64_t bytes = 0;
};
UpInfo UpdateGet();             // any thread
void UpdateStart();             // once per launch: tidies up after the last update and checks for a new one
void UpdateCheck();             // async
void UpdateInstall();           // async: downloads, verifies and replaces the files

// ---- building blocks (also used by the tests)
struct UpFile { std::string path, sha256; uint64_t size = 0; };
struct UpManifest { std::string version, minVersion, notes, ref; std::vector<UpFile> files; };
int VersionCompare(const std::string& a, const std::string& b);   // <0, 0, >0
bool UpdateParse(const std::string& json, UpManifest& out, std::string* err);
std::string Sha256Hex(const std::string& data);
bool UpdateApply(const std::vector<UpFile>& files, std::string* err);   // moves verified files from update\ into place, all or none
void UpdateTidy();
// Downloads one address. status = HTTP code, 0 = no connection. Replaced by the tests.
using UpFetch = std::function<bool(const std::string& url, uint64_t limit, const std::function<void(uint64_t)>& got, std::string& out, int& status)>;
extern UpFetch g_updateFetch;
