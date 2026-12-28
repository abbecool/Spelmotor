#include <motor/Audio.hpp>

#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>

#include <iostream>
#include <stdexcept>
#include <utility>

namespace motor
{
void AudioDeleter::operator()(MIX_Audio* audio) const noexcept
{
    if (audio)
    {
        MIX_DestroyAudio(audio);
    }
}

void TrackDeleter::operator()(MIX_Track* track) const noexcept
{
    if (track)
    {
        MIX_DestroyTrack(track);
    }
}

namespace
{
using AudioResource = std::unique_ptr<MIX_Audio, AudioDeleter>;
using TrackResource = std::unique_ptr<MIX_Track, TrackDeleter>;

template <typename Resources>
MIX_Audio* findResource(const Resources& resources, const std::string& name,
                        const char* kind)
{
    try
    {
        return resources.at(name).get();
    }
    catch (const std::out_of_range&)
    {
        std::cerr << kind << " not found: " << name << std::endl;
        throw;
    }
}

AudioResource loadResource(MIX_Mixer* mixer, const std::string& name,
                           const std::string& path, const char* kind)
{
    AudioResource resource(MIX_LoadAudio(mixer, path.c_str(), true));
    if (!resource)
    {
        std::cerr << "Failed to load " << kind << " '" << name << "' from "
                  << path << "! SDL_Error: " << SDL_GetError() << std::endl;
    }
    return resource;
}
} // namespace

Audio::~Audio()
{
    m_musicTracks.clear();
    m_audio.clear();
    m_music.clear();

    if (m_mixer)
    {
        MIX_DestroyMixer(m_mixer);
        m_mixer = nullptr;
    }
    if (m_mixerInitialized)
    {
        MIX_Quit();
        m_mixerInitialized = false;
    }
    if (m_audioSubsystemInitialized)
    {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        m_audioSubsystemInitialized = false;
    }
}

bool Audio::ensureMixer()
{
    if (m_mixer)
    {
        return true;
    }
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
    {
        std::cerr << "Failed to initialize SDL audio! SDL_Error: "
                  << SDL_GetError() << std::endl;
        return false;
    }
    m_audioSubsystemInitialized = true;

    if (!MIX_Init())
    {
        std::cerr << "Failed to initialize SDL_mixer! SDL_Error: "
                  << SDL_GetError() << std::endl;
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        m_audioSubsystemInitialized = false;
        return false;
    }
    m_mixerInitialized = true;

    m_mixer = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    if (!m_mixer)
    {
        std::cerr << "Failed to create audio mixer! SDL_Error: "
                  << SDL_GetError() << std::endl;
        MIX_Quit();
        m_mixerInitialized = false;
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        m_audioSubsystemInitialized = false;
        return false;
    }
    return true;
}

void Audio::loadAudio(const std::string& name, const std::string& path)
{
    if (!ensureMixer())
    {
        return;
    }
    AudioResource audio = loadResource(m_mixer, name, path, "audio");
    if (!audio)
    {
        return;
    }
    m_audio.insert_or_assign(name, std::move(audio));
}

void Audio::loadMusic(const std::string& name, const std::string& path)
{
    if (!ensureMixer())
    {
        return;
    }
    AudioResource music = loadResource(m_mixer, name, path, "music");
    if (!music)
    {
        return;
    }

    auto currentMusic = m_music.find(name);
    auto currentTrack = m_musicTracks.find(name);
    if (currentMusic == m_music.end())
    {
        m_music.emplace(name, std::move(music));
        return;
    }

    if (currentTrack == m_musicTracks.end() || !currentTrack->second)
    {
        currentMusic->second = std::move(music);
        return;
    }

    // Prepare the replacement track before touching either live entry. This
    // keeps the old music usable if track creation or attachment fails.
    TrackResource replacementTrack(MIX_CreateTrack(m_mixer));
    if (!replacementTrack)
    {
        std::cerr << "Failed to create music track: " << name
                  << ", SDL_Error: " << SDL_GetError() << std::endl;
        return;
    }
    if (!MIX_SetTrackAudio(replacementTrack.get(), music.get()))
    {
        std::cerr << "Failed to set music track: " << name
                  << ", SDL_Error: " << SDL_GetError() << std::endl;
        return;
    }

    TrackResource oldTrack = std::move(currentTrack->second);
    currentTrack->second = std::move(replacementTrack);
    AudioResource oldMusic = std::move(currentMusic->second);
    currentMusic->second = std::move(music);
    oldTrack.reset();
    oldMusic.reset();
}

void Audio::playAudio(const std::string& name)
{
    if (!ensureMixer())
    {
        return;
    }
    MIX_Audio* audio = findResource(m_audio, name, "Audio");
    if (!MIX_PlayAudio(m_mixer, audio))
    {
        std::cerr << "Failed to play audio: " << name
                  << ", SDL_Error: " << SDL_GetError() << std::endl;
    }
}

void Audio::playMusic(const std::string& name, int loops)
{
    if (!ensureMixer())
    {
        return;
    }
    MIX_Audio* music = findResource(m_music, name, "Music");
    auto trackIt = m_musicTracks.find(name);
    if (trackIt == m_musicTracks.end())
    {
        TrackResource track(MIX_CreateTrack(m_mixer));
        if (!track)
        {
            std::cerr << "Failed to create music track: " << name
                      << ", SDL_Error: " << SDL_GetError() << std::endl;
            return;
        }
        trackIt = m_musicTracks.emplace(name, std::move(track)).first;
    }
    MIX_Track* track = trackIt->second.get();
    if (!MIX_SetTrackAudio(track, music))
    {
        std::cerr << "Failed to set music track: " << name
                  << ", SDL_Error: " << SDL_GetError() << std::endl;
        return;
    }

    SDL_PropertiesID options = SDL_CreateProperties();
    if (!options)
    {
        std::cerr << "Failed to create music playback options: " << name
                  << ", SDL_Error: " << SDL_GetError() << std::endl;
        return;
    }
    const bool loopCountSet =
        SDL_SetNumberProperty(options, MIX_PROP_PLAY_LOOPS_NUMBER, loops);
    const bool played = loopCountSet && MIX_PlayTrack(track, options);
    SDL_DestroyProperties(options);
    if (!played)
    {
        std::cerr << "Failed to play music: " << name
                  << ", SDL_Error: " << SDL_GetError() << std::endl;
    }
}
} // namespace motor
