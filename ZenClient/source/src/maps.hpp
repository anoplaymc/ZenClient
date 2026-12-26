// ZenClient - ZenMap packages: scanning, integrity checks, import and removal. No Unity code here.
// A map is a folder  ZenClient\maps\<id>\  (or the same files in a .zenmap / .zip archive):
//   manifest.json, preview.png, metadata\..., assets\layout.json
#pragma once
#include <string>
#include <vector>
#include <memory>
#include <cstdint>

struct MapDep { std::string id, version; };
struct MapFile { std::string path, sha256; };
enum class MapStatus { Ok, Incompatible, MissingDeps, Corrupt, Invalid };

struct MapInfo {
    std::string id, name, author, version, description;
    std::string layout = "assets/layout.json", preview;
    std::vector<std::string> builds;      // supported game builds (build-guid); empty = any
    std::vector<MapFile> files;
    std::vector<MapDep> deps;
    MapStatus status = MapStatus::Invalid;
    std::string problem;                  // why the map cannot be used
    uint64_t bytes = 0;
    int previewW = 0, previewH = 0;
    std::shared_ptr<std::vector<uint8_t>> previewRgba;
};

struct MapPose { float pos[3] = {0, 0, 0}, rot[3] = {0, 0, 0}, scale[3] = {1, 1, 1}; bool hasPos = false, hasRot = false, hasScale = false; };
struct MapObject { int shape = 3; MapPose pose; float color[4] = {0.6f, 0.6f, 0.62f, 1.f}; bool collider = true, navBlock = false; };  // shape = Unity PrimitiveType
struct MapClone { std::string source; MapPose pose; };
struct MapEdit { std::string target; MapPose pose; };
struct MapLight { float pos[3] = {0, 0, 0}, color[3] = {1, 1, 1}, range = 10.f, intensity = 1.f; };
struct MapLayout {
    std::string id, name;
    bool fromPlayer = false;              // coordinates are relative to where the player starts
    float offset[3] = {0, 0, 0};
    std::vector<MapObject> objects;
    std::vector<MapClone> clones;
    std::vector<MapEdit> moves;
    std::vector<std::string> hide;
    std::vector<MapLight> lights;
    bool hasFog = false, fog = false; float fogColor[3] = {0, 0, 0}, fogStart = 5.f, fogEnd = 40.f;
    bool hasAmbient = false; float ambient[3] = {0.2f, 0.2f, 0.2f};
    bool hasSpawn = false; float spawn[3] = {0, 0, 0};
};

using MapList = std::shared_ptr<const std::vector<MapInfo>>;

// Everything below that is marked async runs on a worker thread; results come as a new list and a toast.
void MapsRefresh();                        // async
MapList MapsGet();                         // never null
bool MapsBusy();
void MapsImport(const std::string& path);  // async: .zenmap/.zip archive or a manifest.json of an unpacked map
void MapsRemove(const std::string& id);    // async
std::string MapsFolder();
std::string MapsGameBuild();               // build-guid of the installed game ("" = unknown)

// Synchronous building blocks (used by the worker and by the tests).
std::vector<MapInfo> MapScan(bool previews);
bool MapInstall(const std::string& path, std::string* id, std::string* err);
bool MapDelete(const std::string& id, std::string* err);
bool MapParseManifest(const std::string& json, MapInfo& out, std::string* err);
bool MapParseLayout(const std::string& json, MapLayout& out, std::string* err);
bool MapLoadLayout(const std::string& id, MapLayout& out, std::string* err);   // verifies the package first
std::string MapSha256(const std::string& data);
