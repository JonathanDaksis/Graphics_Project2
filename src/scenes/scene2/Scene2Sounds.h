#pragma once
// scenes/scene2/Scene2Sounds.h - the Morgue's looping sounds: which play, how loud, from where (Member B).
// Files: assets/scene2/sounds/. Played by audio/LoopingSounds.h.

#include <glm/glm.hpp>             // vec3 (sound positions)
#include <string>

#include "audio/LoopingSounds.h"   // plays the sounds

class Scene2Sounds
{
public:
    static constexpr float HUM_NORMAL = 0.25f;   // the fridge hum's level outside horror mode

    // ---- SCENE 2 SOUND LIST ----
    // Each line: add(file, volume when normal, volume in horror, { where it comes from }).
    // No position = heard everywhere at the same volume (background).
    bool init(const std::string& dir, glm::vec3 fridgePos, glm::vec3 lampPos)
    {
        if (!sounds.init()) return false;                                               // no audio device: no sounds
        sounds.add(dir + "/fridge_hum.mp3",        HUM_NORMAL, 1.0f, { fridgePos });      // fridge hum (quiet, full in horror)
        sounds.add(dir + "/fridge_banging.mp3",    0.0f, 1.0f, { fridgePos });            // fridge banging (horror only)
        lightIdx[0] = sounds.add(dir + "/light_normal.mp3", 0.6f, 0.0f, { lampPos });     // lamp buzz (normal only)
        lightIdx[1] = sounds.add(dir + "/light_horror.mp3", 0.0f, 0.8f, { lampPos });     // lamp horror sound
        sounds.add(dir + "/ambience_horror.mp3",   0.0f, 0.6f);                           // horror background (everywhere)
        return true;
    }

    // ---- SCENE 2 SOUND VOLUME (called every frame; listener = the player's position) ----
    // lampPos: Scene2Morgue::lights().pointPos (it moves as the lamp swings).
    void update(glm::vec3 listener, glm::vec3 lampPos, float dt, bool horror)
    {
        for (int i : lightIdx) sounds.setPlaces(i, { lampPos });   // the lamp sounds follow the swinging bulb
        sounds.update(dt, horror, [&](glm::vec3 place) { return LoopingSounds::distanceFade(listener, place); });   // volume = distance only (one room)
    }

    void mute(float dt) { sounds.mute(dt); }   // while the other scene is shown
    void shutdown() { sounds.shutdown(); }     // stop and free the sounds

private:
    LoopingSounds sounds;                      // the sound player
    int lightIdx[2] = { -1, -1 };   // the two lamp sounds (they follow the swinging bulb)
};
