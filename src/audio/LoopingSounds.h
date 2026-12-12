#pragma once
// audio/LoopingSounds.h - the looping sounds of one scene, played with miniaudio (Member B).
// Each scene only says where its sounds are and how loud each is heard.

#include "miniaudio.h"   // the sound library
#include <glm/glm.hpp>   // vec3 (sound positions)
#include <algorithm>     // std::max, std::min
#include <functional>    // std::function (the scene's "how well is it heard" rule)
#include <iostream>      // error messages
#include <memory>        // std::unique_ptr
#include <string>
#include <vector>

class LoopingSounds
{
public:
    // Start the audio device. Returns false (and the game runs silently) if there is none.
    bool init()
    {
        if (ma_engine_init(nullptr, &engine) != MA_SUCCESS)
        {
            std::cerr << "[Sound] could not start the audio device; continuing without sound" << std::endl;
            return false;
        }
        engineOk = true;
        return true;
    }

    // ---- ADD A SOUND ----
    // file, volume in normal mode, volume in horror mode, where it comes from (none = everywhere).
    // Returns the sound's index (for setPlaces), or -1 if it could not be loaded.
    int add(const std::string& file, float normalLevel, float horrorLevel, std::vector<glm::vec3> places = {})
    {
        if (!engineOk) return -1;                                  // no audio device
        auto s = std::make_unique<Source>();                       // a new sound
        // Stream from disk, loop forever, our own volume maths instead of miniaudio's 3D sound.
        if (ma_sound_init_from_file(&engine, file.c_str(), MA_SOUND_FLAG_STREAM, nullptr, nullptr, &s->sound) != MA_SUCCESS)
        {
            std::cerr << "[Sound] could not load " << file << std::endl;
            return -1;
        }
        ma_sound_set_looping(&s->sound, MA_TRUE);                  // loop forever
        ma_sound_set_spatialization_enabled(&s->sound, MA_FALSE);  // no miniaudio 3D (we set the volume ourselves)
        ma_sound_set_volume(&s->sound, 0.0f);                      // start silent, then fade in
        ma_sound_start(&s->sound);                                 // start playing
        s->normal = normalLevel; s->horror = horrorLevel; s->places = std::move(places);   // remember its levels and places
        sources.push_back(std::move(s));
        return (int)sources.size() - 1;                            // its index
    }

    // For sounds whose source moves (swinging lamps).
    void setPlaces(int i, const std::vector<glm::vec3>& places)
    {
        if (i >= 0 && i < (int)sources.size()) sources[i]->places = places;
    }

    // ---- SOUND VOLUME (every frame) ----
    // heard(place) = 0..1, how well a sound at `place` is heard by the player (distance, doors).
    void update(float dt, bool horror, const std::function<float(glm::vec3)>& heard)
    {
        // Moves at most dt per frame, so a full switch takes 1 second (use 0.5f * dt for 2 s).
        horrorMix += glm::clamp((horror ? 1.0f : 0.0f) - horrorMix, -dt, dt);
        for (auto& s : sources)                                    // each sound
        {
            float h = s->places.empty() ? 1.0f : 0.0f;             // background sounds are heard fully
            for (const glm::vec3& p : s->places) h = std::max(h, heard(p));   // the loudest of its places
            setVolume(*s, h * glm::mix(s->normal, s->horror, horrorMix), dt);   // hearing x normal/horror level
        }
    }

    // Fades everything out (e.g. while the other scene is shown).
    void mute(float dt)
    {
        for (auto& s : sources) setVolume(*s, 0.0f, dt);
    }

    // A sound's current volume (for debug prints).
    float volume(int i) const { return (i >= 0 && i < (int)sources.size()) ? sources[i]->volume : 0.0f; }

    // Stop and free every sound and the audio device.
    void shutdown()
    {
        for (auto& s : sources) ma_sound_uninit(&s->sound);
        sources.clear();
        if (engineOk) ma_engine_uninit(&engine);
        engineOk = false;
    }

    // Sound distance fade - the distance rule both scenes use: full volume next to the source, fading smoothly
    // to silence at maxDist (squared, so it drops off faster towards the end).
    static float distanceFade(glm::vec3 listener, glm::vec3 place, float maxDist = 12.0f)
    {
        float f = std::max(0.0f, 1.0f - glm::length(listener - place) / maxDist);   // 1 at the source, 0 at maxDist
        return f * f;
    }

private:
    // One sound: the miniaudio sound, its normal / horror levels, its volume now, where it comes from.
    struct Source { ma_sound sound; float normal = 1.0f, horror = 1.0f, volume = 0.0f; std::vector<glm::vec3> places; };

    ma_engine engine;                               // the miniaudio engine (audio device)
    bool engineOk = false;                          // true if the audio device started
    std::vector<std::unique_ptr<Source>> sources;   // pointers: a playing ma_sound must not move
    float horrorMix = 0.0f;                         // 0 = normal levels, 1 = horror levels (fades)

    // Move a sound's volume part of the way to `target` (8 = how fast), so it never clicks.
    static void setVolume(Source& s, float target, float dt)
    {
        s.volume += (target - s.volume) * std::min(1.0f, dt * 8.0f);
        ma_sound_set_volume(&s.sound, s.volume);
    }
};
