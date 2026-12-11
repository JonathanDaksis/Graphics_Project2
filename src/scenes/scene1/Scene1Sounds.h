#pragma once
// Scene 1's looping sounds: the heart monitor (patient room) and the MRI machine (MRI room).
// Member B. Uses miniaudio (external/miniaudio). Member C's Audio module can take this over.
//
// Volume rules, worked out every frame from where the player is:
//   1. Distance: full volume next to the source, fading smoothly to silence at MAX_DIST.
//   2. Same room as the source: distance only.
//      Anywhere else: also multiplied by how open that room's door is, so a closing door
//      fades the sound out and a closed door makes it silent. From the other room the
//      sound passes through both rooms' doors.
//   3. Changes are smoothed over a fraction of a second, so nothing clicks.
//   4. Horror mode crossfades: the normal heart beeps give way to a ventricular
//      fibrillation alarm, and banging fades in over the MRI hum
//      (both made by sounds/make_horror_sounds.py).

#include "miniaudio.h"
#include <glm/glm.hpp>
#include <string>
#include <iostream>
#include <algorithm>
#include <cstdlib>

#include "scenes/scene1/Scene1Corridor.h"

class Scene1Sounds
{
public:
    static constexpr float MAX_DIST = 12.0f;       // metres: silent from here on
    static constexpr float THROUGH_DOOR = 0.7f;    // an open doorway still muffles a little

    bool init(const std::string& soundDir, const Scene1Corridor& scene)
    {
        if (ma_engine_init(nullptr, &engine) != MA_SUCCESS)
        {
            std::cerr << "[Sound] could not start the audio device; continuing without sound" << std::endl;
            return false;
        }
        engineOk = true;
        load(sources[0], soundDir + "/heart_monitor.mp3", scene.heartMonitorSound(), 0, 1.0f);
        load(sources[1], soundDir + "/mri.mp3",           scene.mriSound(),          1, 0.8f);
        load(sources[2], soundDir + "/heart_monitor_vfib.wav", scene.heartMonitorSound(), 0, 1.0f, true);
        load(sources[3], soundDir + "/mri_banging.wav",   scene.mriSound(),          1, 1.0f, true);
        return true;
    }

    void update(const Scene1Corridor& scene, glm::vec3 listener, float dt, bool horror)
    {
        if (!engineOk) return;
        horrorMix += glm::clamp((horror ? 1.0f : 0.0f) - horrorMix, -dt, dt);   // rule 4, ~1 s
        int listenerRoom = scene.roomAt(listener);
        for (Source& s : sources)
        {
            if (!s.ok) continue;

            float d = glm::length(listener - s.pos);
            float fade = std::max(0.0f, 1.0f - d / MAX_DIST);
            float target = fade * fade;                       // rule 1 (squared: drops off faster near the end)
            if (listenerRoom != s.room)                       // rule 2
            {
                // Out of the source's room: through its door...
                target *= scene.doorOpenness(s.room) * THROUGH_DOOR;
                // ...and if you are in the other room, through your own room's door too.
                if (listenerRoom >= 0)
                    target *= scene.doorOpenness(listenerRoom) * THROUGH_DOOR;
            }
            target *= s.gain;
            if (s.horrorOnly) target *= horrorMix;
            else if (&s == &sources[0]) target *= 1.0f - horrorMix;   // the normal beeps stop

            s.volume += (target - s.volume) * std::min(1.0f, dt * 8.0f);   // rule 3
            ma_sound_set_volume(&s.sound, s.volume);
        }

        // Set SOUND_DEBUG=1 to print the volumes once a second (handy to check the rules).
        static bool debug = std::getenv("SOUND_DEBUG") != nullptr;
        debugTimer += dt;
        if (debug && debugTimer >= 1.0f)
        {
            debugTimer = 0.0f;
            std::cout << "[Sound] room " << listenerRoom << "  heart monitor " << sources[0].volume
                      << "  MRI " << sources[1].volume << std::endl;
        }
    }

    void shutdown()
    {
        for (Source& s : sources)
            if (s.ok) ma_sound_uninit(&s.sound);
        if (engineOk) ma_engine_uninit(&engine);
        engineOk = false;
    }

private:
    struct Source { ma_sound sound; glm::vec3 pos{ 0.0f }; int room = 0; float gain = 1.0f; float volume = 0.0f; bool ok = false; bool horrorOnly = false; };

    ma_engine engine;
    bool engineOk = false;
    Source sources[4];   // heart monitor, MRI, then their horror versions
    float debugTimer = 0.0f;
    float horrorMix = 0.0f;

    void load(Source& s, const std::string& file, glm::vec3 pos, int room, float gain, bool horrorOnly = false)
    {
        // Stream from disk (no need to decode the whole file first), loop forever, and do our
        // own volume maths instead of miniaudio's 3D sound.
        if (ma_sound_init_from_file(&engine, file.c_str(), MA_SOUND_FLAG_STREAM, nullptr, nullptr, &s.sound) != MA_SUCCESS)
        {
            std::cerr << "[Sound] could not load " << file << std::endl;
            return;
        }
        ma_sound_set_looping(&s.sound, MA_TRUE);
        ma_sound_set_spatialization_enabled(&s.sound, MA_FALSE);
        ma_sound_set_volume(&s.sound, 0.0f);
        ma_sound_start(&s.sound);
        s.pos = pos; s.room = room; s.gain = gain; s.ok = true; s.horrorOnly = horrorOnly;
    }
};
