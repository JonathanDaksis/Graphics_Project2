#pragma once
// Scene 1's looping sounds. Member B. Played by LoopingSounds (miniaudio).
//
//   sound                      comes from               normal   horror
//   heart_monitor.mp3          heart monitor            on       fades out
//   heart_monitor_horror.mp3   heart monitor            -        on
//   mri.mp3                    MRI machine              on       on
//   mri_horror.flac            MRI machine              -        on (on top of mri.mp3)
//   light_normal.mp3           nearest ceiling lamp     on       fades out
//   light_horror.mp3           nearest ceiling lamp     -        on
//   ambience_horror.mp3        everywhere (background)  -        on
//
// How loud a sound is heard, worked out every frame from where the player is:
//   1. Distance: full volume next to the source, fading smoothly to silence at 12 m.
//   2. Same room as the source: distance only.
//      Anywhere else: also multiplied by how open the doors in between are, so a closing
//      door fades the sound out and a closed door makes it silent. From the other room the
//      sound passes through both rooms' doors.
//   3. Changes are smoothed over a fraction of a second, so nothing clicks; horror
//      switches crossfade over about a second.
// The lamps swing in horror, so the light sound follows them.

#include <glm/glm.hpp>
#include <cstdlib>
#include <iostream>
#include <string>

#include "audio/LoopingSounds.h"
#include "scenes/scene1/Scene1Corridor.h"

class Scene1Sounds
{
public:
    static constexpr float THROUGH_DOOR = 0.7f;   // an open doorway still muffles a little

    bool init(const std::string& dir, const Scene1Corridor& scene)
    {
        if (!sounds.init()) return false;
        glm::vec3 heart = scene.heartMonitorSound(), mri = scene.mriSound();
        heartIdx = sounds.add(dir + "/heart_monitor.mp3",        1.0f, 0.0f, { heart });
        sounds.add(dir + "/heart_monitor_horror.mp3",            0.0f, 1.0f, { heart });
        mriIdx = sounds.add(dir + "/mri.mp3",                    0.8f, 0.8f, { mri });
        sounds.add(dir + "/mri_horror.flac",                     0.0f, 1.0f, { mri });
        lightIdx[0] = sounds.add(dir + "/light_normal.mp3",      0.6f, 0.0f, scene.lampPositions());
        lightIdx[1] = sounds.add(dir + "/light_horror.mp3",      0.0f, 0.8f, scene.lampPositions());
        sounds.add(dir + "/ambience_horror.mp3",                 0.0f, 0.6f);
        return true;
    }

    void update(const Scene1Corridor& scene, glm::vec3 listener, float dt, bool horror)
    {
        for (int i : lightIdx) sounds.setPlaces(i, scene.lampPositions());   // swinging lamps
        int listenerRoom = scene.roomAt(listener);
        sounds.update(dt, horror, [&](glm::vec3 place)
        {
            float h = LoopingSounds::distanceFade(listener, place);       // rule 1
            int room = scene.roomAt(place);
            if (room != listenerRoom)                                     // rule 2
            {
                if (room >= 0)         h *= scene.doorOpenness(room) * THROUGH_DOOR;          // out through its door
                if (listenerRoom >= 0) h *= scene.doorOpenness(listenerRoom) * THROUGH_DOOR;  // in through yours
            }
            return h;
        });

        // Set SOUND_DEBUG=1 to print some volumes once a second (handy to check the rules).
        static bool debug = std::getenv("SOUND_DEBUG") != nullptr;
        debugTimer += dt;
        if (debug && debugTimer >= 1.0f)
        {
            debugTimer = 0.0f;
            std::cout << "[Sound] room " << listenerRoom << "  heart monitor " << sounds.volume(heartIdx)
                      << "  MRI " << sounds.volume(mriIdx) << "  lights " << sounds.volume(lightIdx[0]) << std::endl;
        }
    }

    void mute(float dt) { sounds.mute(dt); }   // while the other scene is shown
    void shutdown() { sounds.shutdown(); }

private:
    LoopingSounds sounds;
    int heartIdx = -1, mriIdx = -1, lightIdx[2] = { -1, -1 };
    float debugTimer = 0.0f;
};
