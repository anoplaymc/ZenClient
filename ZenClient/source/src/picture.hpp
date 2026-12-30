// ZenClient - the pictures of the Steam accounts as textures. Render thread only.
#pragma once
#include "imgui.h"
#include <cstdint>
#include <memory>
struct ID3D11Device;
namespace net { struct Picture; }

void PictureDevice(ID3D11Device* dev);           // before every frame; another device: all the textures are made again
ImTextureID PictureOf(uint64_t who, const std::shared_ptr<const net::Picture>& p);      // 0: there is none
void PictureShutdown();