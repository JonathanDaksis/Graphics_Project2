#pragma once
// The Morgue's 4 interactive objects (Member C). Each one keeps its own state and works out
// its model matrix (or tint) from it; Scene2Morgue draws them.
//
// Member A drives an interaction: start(), update(dt) every frame, reset() after `duration`.
// Horror mode is separate: Scene2Morgue calls horror(on, time, dt) every frame, and the object
// moves slowly on its own. An interaction always wins over horror motion, and when horror
// turns off the motion fades out, so the object glides back to where it started.
//
// Animation types: drawer = translation (+ door hinge rotation), body = scaling,
// lamp = rotation, X-ray viewer = colour change.

#include "Contract.h"
#include <glm/glm.hpp>

// Shared timing for all four objects.
class MorgueObject : public Interactable {
public:
    void start() override { active = true; t = 0.0f; horrorWeight = 0.0f; }
    void update(float dt) override { if (active) t += dt; }
    void reset() override { active = false; t = 0.0f; }

    // Called by the scene every frame. `on` is FrameContext::horror.
    void horror(bool on, float time, float dt);

protected:
    bool active = false;      // an interaction is running
    float t = 0.0f;           // seconds since start()
    float horrorWeight = 0.0f;// 0 = still, 1 = full horror motion; eases in and out
    float horrorTime = 0.0f;  // FrameContext::time, for the horror motion
};

// Body drawer: one cell of the refrigerator. Its door swings open on its hinge, then the tray
// slides out and back in, then the door closes. Horror: the door creaks ajar and the tray
// creeps out a little, by itself.
class MorgueDrawer : public MorgueObject {
public:
    glm::mat4 fridgeMatrix{ 1.0f };   // where the whole refrigerator is placed
    glm::vec3 hingeLocal{ 0.0f };     // the door's hinge, in the model file's coordinates
    float hingeSign = 1.0f;           // which way the door swings open
    glm::vec3 slideDir{ 0.0f, 0.0f, 1.0f };   // world direction the tray slides out
    float slideDistance = 1.0f;       // metres

    float doorAngleDeg() const;
    float trayOffset() const;         // metres along slideDir

    glm::mat4 doorMatrix() const;
    glm::mat4 trayMatrix() const;
};

// Covered body on the gurney: the sheet "breathes", scaled about the middle of its base so
// it swells upwards instead of sinking into the gurney.
class MorgueBody : public MorgueObject {
public:
    glm::mat4 placement{ 1.0f };      // the body at rest
    glm::vec3 fixedPoint{ 0.0f };     // world point that stays put while scaling (base centre)

    glm::vec3 scale() const;
    glm::mat4 matrix() const;         // T(fixed) * S * T(-fixed) * placement
};

// Surgical lamp hanging over the autopsy table: swings like a pendulum around the point
// where its cord meets the ceiling.
class MorgueLamp : public MorgueObject {
public:
    glm::mat4 placement{ 1.0f };      // the lamp at rest
    glm::vec3 pivot{ 0.0f };          // world point at the top of the cord
    glm::vec3 bulbLocal{ 0.0f };      // the bulb, in the model file's coordinates

    glm::vec2 swingDeg() const;       // x = around the world X axis, y = around Z
    glm::mat4 matrix() const;         // T(pivot) * R * T(-pivot) * placement
    glm::vec3 bulbPosition() const;   // where the light comes from right now
};

// X-ray viewer on the wall: the film panels light up white, then flicker red.
class MorgueXray : public MorgueObject {
public:
    glm::vec3 tint() const;           // colour mixed over the panels
    float tintAmount() const;         // 0 = their normal look
};
