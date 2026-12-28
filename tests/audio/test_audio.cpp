#include <motor/Audio.hpp>

#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>

#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

struct MIX_Audio
{
    int id;
};

struct MIX_Mixer
{
    int unused = 0;
};

struct MIX_Track
{
    MIX_Audio* audio = nullptr;
    int id;
};

namespace
{
int nextAudioId = 0;
int nextTrackId = 0;
int destroyedMixers = 0;
int mixerQuitCalls = 0;
int audioSubsystemQuitCalls = 0;
int nextPropertiesId = 0;
bool failTrackAudio = false;
bool failTrackCreation = false;
MIX_Audio* lastPlayedAudio = nullptr;
std::map<int, int> audioDestructions;
std::map<int, int> trackDestructions;
std::vector<MIX_Track*> liveTracks;
bool destroyedAudioWhileReferenced = false;

void require(bool condition, const char* message)
{
    if (!condition)
    {
        throw std::runtime_error(message);
    }
}
} // namespace

bool SDL_InitSubSystem(std::uint32_t)
{
    return true;
}

void SDL_QuitSubSystem(std::uint32_t)
{
    ++audioSubsystemQuitCalls;
}

const char* SDL_GetError()
{
    return "fake SDL error";
}

SDL_PropertiesID SDL_CreateProperties()
{
    return static_cast<SDL_PropertiesID>(++nextPropertiesId);
}

bool SDL_SetNumberProperty(SDL_PropertiesID, const char*, Sint64)
{
    return true;
}

void SDL_DestroyProperties(SDL_PropertiesID)
{
}

bool MIX_Init()
{
    return true;
}

void MIX_Quit()
{
    ++mixerQuitCalls;
}

MIX_Mixer* MIX_CreateMixerDevice(SDL_AudioDeviceID, const void*)
{
    return new MIX_Mixer;
}

void MIX_DestroyMixer(MIX_Mixer* mixer)
{
    ++destroyedMixers;
    delete mixer;
}

MIX_Audio* MIX_LoadAudio(MIX_Mixer*, const char* path, bool)
{
    if (std::string(path).starts_with("missing"))
    {
        return nullptr;
    }
    return new MIX_Audio{++nextAudioId};
}

void MIX_DestroyAudio(MIX_Audio* audio)
{
    for (const MIX_Track* track : liveTracks)
    {
        if (track->audio == audio)
        {
            destroyedAudioWhileReferenced = true;
        }
    }
    ++audioDestructions[audio->id];
    delete audio;
}

MIX_Track* MIX_CreateTrack(MIX_Mixer*)
{
    if (failTrackCreation)
    {
        return nullptr;
    }
    auto* track = new MIX_Track{nullptr, ++nextTrackId};
    liveTracks.push_back(track);
    return track;
}

void MIX_DestroyTrack(MIX_Track* track)
{
    ++trackDestructions[track->id];
    for (auto it = liveTracks.begin(); it != liveTracks.end(); ++it)
    {
        if (*it == track)
        {
            liveTracks.erase(it);
            break;
        }
    }
    delete track;
}

bool MIX_SetTrackAudio(MIX_Track* track, MIX_Audio* audio)
{
    if (failTrackAudio)
    {
        return false;
    }
    track->audio = audio;
    return true;
}

bool MIX_PlayAudio(MIX_Mixer*, MIX_Audio* audio)
{
    lastPlayedAudio = audio;
    return true;
}

bool MIX_PlayTrack(MIX_Track* track, SDL_PropertiesID)
{
    lastPlayedAudio = track->audio;
    return true;
}

int main()
{
    try
    {
        int originalSound = 0;
        int replacementSound = 0;
        int originalMusic = 0;
        int failedMusicCandidate = 0;
        int replacementMusic = 0;
        {
            motor::Audio audio;
            audio.loadAudio("effect", "effect-one");
            originalSound = nextAudioId;
            audio.playAudio("effect");
            require(lastPlayedAudio && lastPlayedAudio->id == originalSound,
                    "initial sound did not load");

            audio.loadAudio("effect", "missing-effect");
            audio.playAudio("effect");
            require(lastPlayedAudio->id == originalSound,
                    "failed sound replacement removed the valid sound");

            audio.loadAudio("effect", "effect-two");
            replacementSound = nextAudioId;
            require(audioDestructions[originalSound] == 1,
                    "successful sound replacement did not release its old resource once");
            audio.playAudio("effect");
            require(lastPlayedAudio->id == replacementSound,
                    "successful sound replacement did not install the new sound");

            bool missingSoundThrew = false;
            try
            {
                audio.playAudio("missing-name");
            }
            catch (const std::out_of_range&)
            {
                missingSoundThrew = true;
            }
            require(missingSoundThrew,
                    "missing sound did not preserve its out_of_range behavior");

            audio.loadMusic("theme", "theme-one");
            originalMusic = nextAudioId;
            audio.playMusic("theme");
            require(lastPlayedAudio->id == originalMusic,
                    "initial music did not load and play");

            failTrackAudio = true;
            audio.loadMusic("theme", "theme-candidate");
            failedMusicCandidate = nextAudioId;
            failTrackAudio = false;
            require(audioDestructions[failedMusicCandidate] == 1,
                    "failed music replacement leaked its temporary audio");
            require(trackDestructions[2] == 1,
                    "failed music replacement leaked its temporary track");
            audio.playMusic("theme");
            require(lastPlayedAudio->id == originalMusic,
                    "failed music replacement removed the valid music");

            audio.loadMusic("theme", "theme-two");
            replacementMusic = nextAudioId;
            require(audioDestructions[originalMusic] == 1,
                    "successful music replacement did not release old music once");
            require(trackDestructions[1] == 1,
                    "successful music replacement did not invalidate its old track once");
            audio.playMusic("theme");
            require(lastPlayedAudio->id == replacementMusic,
                    "successful music replacement did not install the new music");

            audio.loadMusic("effect", "music-sharing-sound-name");
            const int sameNameMusic = nextAudioId;
            audio.playAudio("effect");
            require(lastPlayedAudio->id == replacementSound,
                    "music and sound names were not kept in separate namespaces");
            audio.playMusic("effect");
            require(lastPlayedAudio->id == sameNameMusic,
                    "music did not load under a name already used by a sound");

            audio.loadMusic("track-failure", "track-failure-music");
            const int trackFailureMusic = nextAudioId;
            failTrackCreation = true;
            audio.playMusic("track-failure");
            failTrackCreation = false;
            audio.playMusic("track-failure");
            require(lastPlayedAudio->id == trackFailureMusic,
                    "music could not play after track creation recovered");
        }

        for (int id = 1; id <= nextAudioId; ++id)
        {
            require(audioDestructions[id] == 1,
                    "audio resource was not released exactly once at shutdown");
        }
        for (int id = 1; id <= nextTrackId; ++id)
        {
            require(trackDestructions[id] == 1,
                    "track resource was not released exactly once at shutdown");
        }
        require(liveTracks.empty(), "a music track remained alive after shutdown");
        require(!destroyedAudioWhileReferenced,
                "music audio was destroyed while a live track still referenced it");
        require(destroyedMixers == 1 && mixerQuitCalls == 1 &&
                    audioSubsystemQuitCalls == 1,
                "audio shutdown did not release mixer state exactly once");
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
