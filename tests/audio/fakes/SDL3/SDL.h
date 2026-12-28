#pragma once

#include <cstdint>

using SDL_PropertiesID = std::uint32_t;
using SDL_AudioDeviceID = std::uint32_t;
using Sint64 = std::int64_t;

constexpr std::uint32_t SDL_INIT_AUDIO = 0x10;
constexpr SDL_AudioDeviceID SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK = 0;

bool SDL_InitSubSystem(std::uint32_t flags);
void SDL_QuitSubSystem(std::uint32_t flags);
const char* SDL_GetError();
SDL_PropertiesID SDL_CreateProperties();
bool SDL_SetNumberProperty(SDL_PropertiesID properties, const char* name,
                           Sint64 value);
void SDL_DestroyProperties(SDL_PropertiesID properties);
