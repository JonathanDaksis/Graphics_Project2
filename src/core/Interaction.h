#pragma once
// core/Interaction.h - the E key: picks an object, flies the camera to it, runs it (Member A).
// Each object's settings are in its scene (Scene1Corridor.h / Scene2Morgue.cpp).

#include <glm/glm.hpp>                       // vec3, glm::mix, glm::smoothstep
#include <cmath>                             // std::cos

#include "Contract.h"                        // Interactable, Scene
#include "core/Player.h"                     // the player (position and facing)
#include "scenes/scene1/Scene1Corridor.h"    // Scene 1 (rooms and doors)

class Interaction
{
public:
    static constexpr float FLY = 0.8f;   // Camera fly time - seconds to fly to the object, and back

    bool running() const { return active != nullptr; }      // is an object animating now?
    const Interactable* current() const { return active; }  // the object animating now (or nullptr)

    // ---- PRESS E ----
    // E pressed. Ignored while an object runs.
    void press(const Player& p, Scene& scene)
    {
        if (active) return;                                                     // an object is already running
        active = pick(p, scene);                                                // the object E applies to (or none)
        if (active) { active->start(); time = 0.0f; returned = false; return; } // start its animation
        if (auto* corridor = dynamic_cast<Scene1Corridor*>(&scene)) corridor->toggleNearestDoor(p.feet);   // Scene 1, no object: open/close a door
    }

    // ---- INTERACTION CAMERA FLY (called every frame) ----
    // Each frame: animates the running object and moves the camera between its normal pose
    // (navPos / navTarget) and the object's focus pose.
    void update(float dt, glm::vec3& camPos, glm::vec3& camTarget)
    {
        if (!active) return;                                                    // nothing running
        time += dt;                                                             // seconds since E
        active->update(dt);                                                     // animate the object
        float in = glm::smoothstep(0.0f, FLY, time);   // fly-in progress 0..1, eased: slow, fast, slow
        float back = glm::smoothstep(active->duration, active->duration + FLY, time);   // fly-back progress 0..1
        camPos = glm::mix(glm::mix(camPos, active->focusCamPos, in), camPos, back);           // camera position: to the object, then back
        camTarget = glm::mix(glm::mix(camTarget, active->focusCamTarget, in), camTarget, back);   // where it looks: at the object, then back
        if (time >= active->duration && !returned) { active->reset(); returned = true; }   // as the camera returns: reset the object
        if (time >= active->duration + FLY) active = nullptr;                   // camera back: the interaction is over
    }

    // Cancel (scene switch): stop and restore the running object.
    void cancel()
    {
        if (active && !returned) active->reset();   // put the object back to its start
        active = nullptr;                           // nothing running
    }

private:
    Interactable* active = nullptr;   // the object running now (nullptr = none)
    float time = 0.0f;                // seconds since it started
    bool returned = false;            // true once the object has been reset (the camera is flying back)

    // ---- PICK OBJECT (range and angle check) ----
    // Interaction range / angle are per object (range, maxAngleDeg in its scene's setup);
    // the checks are here: in range, in the same room, within the angle, nearest wins.
    static Interactable* pick(const Player& p, Scene& scene)
    {
        glm::vec3 facing = p.forward();                            // the way the player faces
        auto* corridor = dynamic_cast<Scene1Corridor*>(&scene);   // the only scene with separate rooms
        Interactable* best = nullptr;                              // nearest object found so far
        float bestDist = 1e9f;                                     // its distance
        for (Interactable* o : scene.interactables())              // every E object in the scene
        {
            glm::vec3 to = o->position - p.feet;                   // from the player to the object
            to.y = 0.0f;   // measured on the floor
            float dist = glm::length(to);                          // distance to the object (metres)
            if (dist > o->range || dist < 1e-4f) continue;         // range check: too far away
            if (corridor && corridor->roomAt(o->position) != corridor->roomAt(p.feet)) continue;   // same-room check: not through a wall
            if (glm::dot(facing, to / dist) < std::cos(glm::radians(o->maxAngleDeg))) continue;    // angle check: not facing it enough
            if (dist < bestDist) { bestDist = dist; best = o; }    // nearest so far
        }
        return best;
    }
};
