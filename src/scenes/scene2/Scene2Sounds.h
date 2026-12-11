#pragma once
// The Morgue's sounds (added by Member B, same approach as Scene1Sounds). Uses miniaudio.
//
//   fridge_hum.mp3       loops all the time from the fridge: quiet normally, full in horror
//   fridge_banging.mp3   horror only: banging from inside the fridge, on top of the hum
//
// Volume = distance fade (full next to the fridge, silent at MAX_DIST) x the mode's level.
// Horror changes fade over about a second, and every volume change is smoothed, so nothing clicks.

#include "miniaudio.h"
#include <glm/glm.hpp>
#include <algorithm>
#include <iostream>
#include <string>

class Scene2Sounds
{
public:
    static constexpr float MAX_DIST = 12.0f;     // metres: silent from here on
    static constexpr float HUM_NORMAL = 0.25f;   // the hum's level outside horror mode
    static constexpr float HUM_HORROR = 1.0f;
    static constexpr float BANGING = 1.0f;

    bool init(const std::string& soundDir, glm::vec3 fridgePos)
    {
        if (ma_engine_init(nullptr, &engine) != MA_SUCCESS)
        {
            std::cerr << "[Sound] could not start the audio device; continuing without sound" << std::endl;
            return false;
        }
        engineOk = true;
        pos = fridgePos;
        load(hum, soundDir + "/fridge_hum.mp3");
        load(bang, soundDir + "/fridge_banging.mp3");
        return true;
    }

    void update(glm::vec3 listener, float dt, bool horror)
    {
        if (!engineOk) return;
        horrorMix += glm::clamp((horror ? 1.0f : 0.0f) - horrorMix, -dt, dt);
        float fade = std::max(0.0f, 1.0f - glm::length(listener - pos) / MAX_DIST);
        fade *= fade;   // squared: drops off faster towards the edge
        set(hum, fade * glm::mix(HUM_NORMAL, HUM_HORROR, horrorMix), dt);
        set(bang, fade * BANGING * horrorMix, dt);
    }

    void shutdown()
    {
        for (Source* s : { &hum, &bang })
            if (s->ok) ma_sound_uninit(&s->sound);
        if (engineOk) ma_engine_uninit(&engine);
        engineOk = false;
    }

private:
    struct Source { ma_sound sound; float volume = 0.0f; bool ok = false; };

    ma_engine engine;
    bool engineOk = false;
    Source hum, bang;
    glm::vec3 pos{ 0.0f };
    float horrorMix = 0.0f;

    void set(Source& s, float target, float dt)
    {
        if (!s.ok) return;
        s.volume += (target - s.volume) * std::min(1.0f, dt * 8.0f);
        ma_sound_set_volume(&s.sound, s.volume);
    }

    void load(Source& s, const std::string& file)
    {
        // Stream from disk, loop forever, our own volume maths instead of miniaudio's 3D sound.
        if (ma_sound_init_from_file(&engine, file.c_str(), MA_SOUND_FLAG_STREAM, nullptr, nullptr, &s.sound) != MA_SUCCESS)
        {
            std::cerr << "[Sound] could not load " << file << std::endl;
            return;
        }
        ma_sound_set_looping(&s.sound, MA_TRUE);
        ma_sound_set_spatialization_enabled(&s.sound, MA_FALSE);
        ma_sound_set_volume(&s.sound, 0.0f);
        ma_sound_start(&s.sound);
        s.ok = true;
    }
};
