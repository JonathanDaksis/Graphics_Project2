#pragma once
// The E-key interaction system (Member A).
//
// E picks the nearest object whose range AND viewing angle (from the player's facing) both
// contain the player, and that is in the same room as her: never through a wall (Scene 1's
// fan is in range from the corridor outside the patient room's door). It works the same in
// first and third person, because it is measured from her feet and her facing, not from the
// camera. While an object runs, the player cannot
// move, the camera flies to the object's focus pose (eased, FLY seconds), the object animates
// for `duration`, then it is reset and the camera flies back.
// In Scene 1, when no object qualifies, E opens or closes the nearest room door.

#include <glm/glm.hpp>
#include <cmath>

#include "Contract.h"
#include "core/Player.h"
#include "scenes/scene1/Scene1Corridor.h"

class Interaction
{
public:
    static constexpr float FLY = 0.8f;   // seconds to fly in, and to fly back

    bool running() const { return active != nullptr; }
    const Interactable* current() const { return active; }

    // E pressed. Ignored while an object runs.
    void press(const Player& p, Scene& scene)
    {
        if (active) return;
        active = pick(p, scene);
        if (active) { active->start(); time = 0.0f; returned = false; return; }
        if (auto* corridor = dynamic_cast<Scene1Corridor*>(&scene)) corridor->toggleNearestDoor(p.feet);
    }

    // Each frame: animates the running object and moves the camera between its normal pose
    // (navPos / navTarget) and the object's focus pose.
    void update(float dt, glm::vec3& camPos, glm::vec3& camTarget)
    {
        if (!active) return;
        time += dt;
        active->update(dt);
        float in = ease(time / FLY);
        float back = ease((time - active->duration) / FLY);
        camPos = glm::mix(glm::mix(camPos, active->focusCamPos, in), camPos, back);
        camTarget = glm::mix(glm::mix(camTarget, active->focusCamTarget, in), camTarget, back);
        if (time >= active->duration && !returned) { active->reset(); returned = true; }   // as the camera returns
        if (time >= active->duration + FLY) active = nullptr;
    }

    // Scene switch: stop and restore the running object.
    void cancel()
    {
        if (active && !returned) active->reset();
        active = nullptr;
    }

private:
    Interactable* active = nullptr;
    float time = 0.0f;
    bool returned = false;

    static float ease(float x) { x = glm::clamp(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }

    static Interactable* pick(const Player& p, Scene& scene)
    {
        glm::vec3 facing = p.forward();
        auto* corridor = dynamic_cast<Scene1Corridor*>(&scene);   // the only scene with separate rooms
        Interactable* best = nullptr;
        float bestDist = 1e9f;
        for (Interactable* o : scene.interactables())
        {
            glm::vec3 to = o->position - p.feet;
            to.y = 0.0f;   // measured on the floor
            float dist = glm::length(to);
            if (dist > o->range || dist < 1e-4f) continue;
            if (corridor && corridor->roomAt(o->position) != corridor->roomAt(p.feet)) continue;
            if (glm::dot(facing, to / dist) < std::cos(glm::radians(o->maxAngleDeg))) continue;
            if (dist < bestDist) { bestDist = dist; best = o; }
        }
        return best;
    }
};
