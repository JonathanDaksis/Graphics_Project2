#pragma once
// The Morgue's looping sounds (added by Member B, same rules as Scene1Sounds). Played by
// LoopingSounds (miniaudio).
//
//   sound                  comes from              normal      horror
//   fridge_hum.mp3         the fridge              quiet       full
//   fridge_banging.mp3     the fridge              -           on (on top of the hum)
//   light_normal.mp3       the hanging lamp        on          fades out
//   light_horror.mp3       the hanging lamp        -           on
//   ambience_horror.mp3    everywhere (background) -           on
//
// Volume: full next to the source, fading smoothly to silence at 12 m (the Morgue is one
// room, so there are no doors in between). Changes are smoothed; horror crossfades over ~1 s.
// The lamp swings, so its sound follows the bulb.

#include <glm/glm.hpp>
#include <string>

#include "audio/LoopingSounds.h"

class Scene2Sounds
{
public:
    static constexpr float HUM_NORMAL = 0.25f;   // the fridge hum's level outside horror mode

    bool init(const std::string& dir, glm::vec3 fridgePos, glm::vec3 lampPos)
    {
        if (!sounds.init()) return false;
        sounds.add(dir + "/fridge_hum.mp3",        HUM_NORMAL, 1.0f, { fridgePos });
        sounds.add(dir + "/fridge_banging.mp3",    0.0f, 1.0f, { fridgePos });
        lightIdx[0] = sounds.add(dir + "/light_normal.mp3", 0.6f, 0.0f, { lampPos });
        lightIdx[1] = sounds.add(dir + "/light_horror.mp3", 0.0f, 0.8f, { lampPos });
        sounds.add(dir + "/ambience_horror.mp3",   0.0f, 0.6f);
        return true;
    }

    // lampPos: Scene2Morgue::lights().pointPos (it moves as the lamp swings).
    void update(glm::vec3 listener, glm::vec3 lampPos, float dt, bool horror)
    {
        for (int i : lightIdx) sounds.setPlaces(i, { lampPos });
        sounds.update(dt, horror, [&](glm::vec3 place) { return LoopingSounds::distanceFade(listener, place); });
    }

    void mute(float dt) { sounds.mute(dt); }   // while the other scene is shown
    void shutdown() { sounds.shutdown(); }

private:
    LoopingSounds sounds;
    int lightIdx[2] = { -1, -1 };
};
