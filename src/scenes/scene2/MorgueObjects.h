#pragma once
// scenes/scene2/MorgueObjects.h - the Morgue's 4 interactive objects (Member C). Code: MorgueObjects.cpp.
// Range / angle / camera / duration are set in Scene2Morgue.cpp (setUpInteractions).

#include "Contract.h"          // Interactable (the base class Member A's E-key code works with)
#include <glm/glm.hpp>         // vec3, mat4

// ---- MORGUE OBJECT (shared timing) ----
// Shared timing for all four objects.
class MorgueObject : public Interactable {
public:
    void start() override { active = true; t = 0.0f; horrorWeight = 0.0f; }   // E pressed: begin from 0 s
    void update(float dt) override { if (active) t += dt; }                    // every frame: advance the clock
    void reset() override { active = false; t = 0.0f; }                        // interaction over: back to rest

    // Called by the scene every frame. `on` is FrameContext::horror.
    void horror(bool on, float time, float dt);

protected:
    bool active = false;       // an interaction is running
    float t = 0.0f;            // seconds since start()
    float horrorWeight = 0.0f; // 0 = still, 1 = full horror motion; eases in and out
    float horrorTime = 0.0f;   // FrameContext::time, for the horror motion
};

// ---- BODY DRAWER ----
// Body drawer: one cell of the refrigerator. Its door swings open on its hinge, then the tray
// slides out and back in, then the door closes. Horror: the door creaks ajar and the tray
// creeps out a little, by itself.
class MorgueDrawer : public MorgueObject {
public:
    glm::mat4 fridgeMatrix{ 1.0f };   // where the whole refrigerator is placed
    glm::vec3 hingeLocal{ 0.0f };     // the door's hinge, in the model file's coordinates
    float hingeSign = 1.0f;           // which way the door swings open (+1 / -1)
    glm::vec3 slideDir{ 0.0f, 0.0f, 1.0f };   // world direction the tray slides out
    float slideDistance = 1.0f;       // how far the tray slides out, metres

    float doorAngleDeg() const;       // the door's opening angle right now, degrees
    float trayOffset() const;         // the tray's slide right now, metres along slideDir

    glm::mat4 doorMatrix() const;     // model matrix of the door (rotated about its hinge)
    glm::mat4 trayMatrix() const;     // model matrix of the tray (slid along slideDir)
};

// ---- COVERED BODY ----
// Covered body on the autopsy table: the sheet "breathes", scaled about the middle of its base so
// it swells upwards instead of sinking into the table.
class MorgueBody : public MorgueObject {
public:
    glm::mat4 placement{ 1.0f };      // the body at rest
    glm::vec3 fixedPoint{ 0.0f };     // world point that stays put while scaling (base centre)

    glm::vec3 scale() const;          // the breathing scale right now (x, y, z)
    glm::mat4 matrix() const;         // T(fixed) * S * T(-fixed) * placement
};

// ---- SURGICAL LAMP ----
// Surgical lamp hanging over the autopsy table: swings like a pendulum around the point
// where its cord meets the ceiling.
class MorgueLamp : public MorgueObject {
public:
    glm::mat4 placement{ 1.0f };      // the lamp at rest
    glm::vec3 pivot{ 0.0f };          // world point at the top of the cord
    glm::vec3 bulbLocal{ 0.0f };      // the bulb, in the model file's coordinates

    glm::vec2 swingDeg() const;       // x = around the world X axis, y = around Z (degrees)
    glm::mat4 matrix() const;         // T(pivot) * R * T(-pivot) * placement
    glm::vec3 bulbPosition() const;   // where the light comes from right now
};

// ---- X-RAY VIEWER ----
// X-ray viewer on the wall: the film panels light up white, then flicker red.
class MorgueXray : public MorgueObject {
public:
    glm::vec3 tint() const;           // colour mixed over the panels
    float tintAmount() const;         // 0 = their normal look, 1 = fully the tint colour
};
