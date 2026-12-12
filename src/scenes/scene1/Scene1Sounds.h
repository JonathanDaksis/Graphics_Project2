#pragma once
// scenes/scene1/Scene1Sounds.h - Scene 1's looping sounds: which play, how loud, from where (Member B).
// Files: assets/scene1/sounds/. Played by audio/LoopingSounds.h.

#include <glm/glm.hpp>                     // vec3 (sound positions)
#include <cstdlib>                         // std::getenv (SOUND_DEBUG)
#include <iostream>                        // debug prints
#include <string>

#include "audio/LoopingSounds.h"           // plays the sounds
#include "scenes/scene1/Scene1Corridor.h"  // rooms and doors (for the volume rules)

class Scene1Sounds
{
public:
    static constexpr float THROUGH_DOOR = 0.7f;   // an open doorway still muffles a little

    // ---- SCENE 1 SOUND LIST ----
    // Each line: add(file, volume when normal, volume in horror, { where it comes from }).
    // No position = heard everywhere at the same volume (background).
    bool init(const std::string& dir, const Scene1Corridor& scene)
    {
        if (!sounds.init()) return false;                                     // no audio device: no sounds
        glm::vec3 heart = scene.heartMonitorSound(), mri = scene.mriSound();   // where the monitor and the MRI are
        heartIdx = sounds.add(dir + "/heart_monitor.mp3",        1.0f, 0.0f, { heart });   // heart monitor beep (normal only)
        sounds.add(dir + "/heart_monitor_horror.mp3",            0.0f, 1.0f, { heart });   // heart monitor horror sound
        mriIdx = sounds.add(dir + "/mri.mp3",                    0.8f, 0.8f, { mri });     // MRI hum (always)
        sounds.add(dir + "/mri_horror.flac",                     0.0f, 1.0f, { mri });     // MRI horror sound
        sounds.add(dir + "/ambience_horror.mp3",                 0.0f, 0.6f);              // horror background (everywhere)
        return true;
    }

    // ---- SCENE 1 SOUND VOLUME RULES (called every frame; listener = the player's position) ----
    void update(const Scene1Corridor& scene, glm::vec3 listener, float dt, bool horror)
    {
        int listenerRoom = scene.roomAt(listener);                        // the room the player is in (-1 = corridor)
        sounds.update(dt, horror, [&](glm::vec3 place)                     // how well a sound at `place` is heard:
        {
            float h = LoopingSounds::distanceFade(listener, place);       // rule 1
            int room = scene.roomAt(place);                               // the room the sound is in
            if (room != listenerRoom)                                     // rule 2
            {
                if (room >= 0)         h *= scene.doorOpenness(room) * THROUGH_DOOR;          // out through its door
                if (listenerRoom >= 0) h *= scene.doorOpenness(listenerRoom) * THROUGH_DOOR;  // in through yours
            }
            return h;                                                     // 0 = silent, 1 = full
        });

        // Set SOUND_DEBUG=1 to print some volumes once a second (handy to check the rules).
        static bool debug = std::getenv("SOUND_DEBUG") != nullptr;
        debugTimer += dt;                                                 // seconds since the last print
        if (debug && debugTimer >= 1.0f)
        {
            debugTimer = 0.0f;
            std::cout << "[Sound] room " << listenerRoom << "  heart monitor " << sounds.volume(heartIdx)
                      << "  MRI " << sounds.volume(mriIdx) << std::endl;
        }
    }

    void mute(float dt) { sounds.mute(dt); }   // while the other scene is shown
    void shutdown() { sounds.shutdown(); }     // stop and free the sounds

private:
    LoopingSounds sounds;                      // the sound player
    int heartIdx = -1, mriIdx = -1;   // which entries of `sounds` are the heart monitor and the MRI (for the debug print)
    float debugTimer = 0.0f;                   // for the once-a-second debug print
};
