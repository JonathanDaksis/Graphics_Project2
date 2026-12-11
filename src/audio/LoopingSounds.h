#pragma once
// LoopingSounds: the looping sounds of one scene, played with miniaudio (Member B).
// Scene1Sounds and Scene2Sounds use it; each scene only says where its sounds are and how
// loud each one is heard from where the player stands.
//
// Every sound has a level for normal mode and one for horror mode (0 = silent there), and
// optionally places it comes from (several = whichever is heard loudest, e.g. a row of lamps;
// none = background, heard the same everywhere).
// Each frame: target = how well it is heard (scene rules) x mix(normal level, horror level).
// Horror switches fade over about a second, and every volume change is smoothed, so nothing clicks.

#include "miniaudio.h"
#include <glm/glm.hpp>
#include <algorithm>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

class LoopingSounds
{
public:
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

    // Returns the sound's index (for setPlaces), or -1 if it could not be loaded.
    int add(const std::string& file, float normalLevel, float horrorLevel, std::vector<glm::vec3> places = {})
    {
        if (!engineOk) return -1;
        auto s = std::make_unique<Source>();
        // Stream from disk, loop forever, our own volume maths instead of miniaudio's 3D sound.
        if (ma_sound_init_from_file(&engine, file.c_str(), MA_SOUND_FLAG_STREAM, nullptr, nullptr, &s->sound) != MA_SUCCESS)
        {
            std::cerr << "[Sound] could not load " << file << std::endl;
            return -1;
        }
        ma_sound_set_looping(&s->sound, MA_TRUE);
        ma_sound_set_spatialization_enabled(&s->sound, MA_FALSE);
        ma_sound_set_volume(&s->sound, 0.0f);
        ma_sound_start(&s->sound);
        s->normal = normalLevel; s->horror = horrorLevel; s->places = std::move(places);
        sources.push_back(std::move(s));
        return (int)sources.size() - 1;
    }

    // For sounds whose source moves (swinging lamps).
    void setPlaces(int i, const std::vector<glm::vec3>& places)
    {
        if (i >= 0 && i < (int)sources.size()) sources[i]->places = places;
    }

    // heard(place) = 0..1, how well a sound at `place` is heard by the player (distance, doors).
    void update(float dt, bool horror, const std::function<float(glm::vec3)>& heard)
    {
        horrorMix += glm::clamp((horror ? 1.0f : 0.0f) - horrorMix, -dt, dt);
        for (auto& s : sources)
        {
            float h = s->places.empty() ? 1.0f : 0.0f;
            for (const glm::vec3& p : s->places) h = std::max(h, heard(p));
            setVolume(*s, h * glm::mix(s->normal, s->horror, horrorMix), dt);
        }
    }

    // Fades everything out (e.g. while the other scene is shown).
    void mute(float dt)
    {
        for (auto& s : sources) setVolume(*s, 0.0f, dt);
    }

    float volume(int i) const { return (i >= 0 && i < (int)sources.size()) ? sources[i]->volume : 0.0f; }

    void shutdown()
    {
        for (auto& s : sources) ma_sound_uninit(&s->sound);
        sources.clear();
        if (engineOk) ma_engine_uninit(&engine);
        engineOk = false;
    }

    // The distance rule both scenes use: full volume next to the source, fading smoothly
    // to silence at maxDist (squared, so it drops off faster towards the end).
    static float distanceFade(glm::vec3 listener, glm::vec3 place, float maxDist = 12.0f)
    {
        float f = std::max(0.0f, 1.0f - glm::length(listener - place) / maxDist);
        return f * f;
    }

private:
    struct Source { ma_sound sound; float normal = 1.0f, horror = 1.0f, volume = 0.0f; std::vector<glm::vec3> places; };

    ma_engine engine;
    bool engineOk = false;
    std::vector<std::unique_ptr<Source>> sources;   // pointers: a playing ma_sound must not move
    float horrorMix = 0.0f;

    static void setVolume(Source& s, float target, float dt)
    {
        s.volume += (target - s.volume) * std::min(1.0f, dt * 8.0f);
        ma_sound_set_volume(&s.sound, s.volume);
    }
};
