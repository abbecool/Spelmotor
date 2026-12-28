#pragma once

#include <SDL3/SDL.h>

struct MIX_Audio;
struct MIX_Mixer;
struct MIX_Track;

constexpr const char* MIX_PROP_PLAY_LOOPS_NUMBER = "loops";

bool MIX_Init();
void MIX_Quit();
MIX_Mixer* MIX_CreateMixerDevice(SDL_AudioDeviceID device, const void* spec);
void MIX_DestroyMixer(MIX_Mixer* mixer);
MIX_Audio* MIX_LoadAudio(MIX_Mixer* mixer, const char* path, bool predecode);
void MIX_DestroyAudio(MIX_Audio* audio);
MIX_Track* MIX_CreateTrack(MIX_Mixer* mixer);
void MIX_DestroyTrack(MIX_Track* track);
bool MIX_SetTrackAudio(MIX_Track* track, MIX_Audio* audio);
bool MIX_PlayAudio(MIX_Mixer* mixer, MIX_Audio* audio);
bool MIX_PlayTrack(MIX_Track* track, SDL_PropertiesID options);
