#pragma once
// Scene 1's four interactive objects. Member B.
//
// The same pattern for all four:
//   start()   t = 0, active
//   update()  t += dt, the animation is computed from t
//   reset()   everything back to the starting position, angle and colour
// Horror is separate: Scene1Corridor calls horror(on, time, dt) every frame and the object
// moves a little on its own. An interaction wins over horror motion, and the horror motion
// fades in and out (horrorWeight) so turning horror off returns everything to normal.
//
// Each object only computes its state (offset, angle, tint); Scene1Corridor turns that
// into the model matrix when it draws.

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/constants.hpp>
#include <cmath>

#include "Contract.h"

class Scene1Object : public Interactable
{
public:
    void start() override { active = true; t = 0.0f; }
    void update(float dt) override
    {
        if (!active) return;
        t += dt;
        animate(glm::clamp(t / duration, 0.0f, 1.0f), dt);
    }
    void reset() override { active = false; t = 0.0f; restore(); }

    void horror(bool on, float time, float dt)
    {
        float step = dt * 0.7f;   // ~1.5 s to fade in or out
        horrorWeight += glm::clamp((on ? 1.0f : 0.0f) - horrorWeight, -step, step);
        if (!active) haunt(time, dt);
    }

protected:
    bool active = false;
    float t = 0.0f;
    float horrorWeight = 0.0f;

    virtual void animate(float progress, float dt) = 0;   // progress 0..1 over `duration`
    virtual void restore() = 0;
    virtual void haunt(float time, float dt) = 0;          // horror motion, scaled by horrorWeight

    static float outAndBack(float progress) { return std::sin(glm::pi<float>() * progress); }   // 0 -> 1 -> 0
};

// Translation: rolls 1.5 m down the corridor and back.
class Wheelchair : public Scene1Object
{
public:
    glm::vec3 rollDir{ -1.0f, 0.0f, 0.0f };   // down the corridor (world space)
    float offset = 0.0f;                      // metres along rollDir

    glm::mat4 apply(const glm::mat4& base) const { return glm::translate(glm::mat4(1.0f), rollDir * offset) * base; }

protected:
    void animate(float p, float) override { offset = 1.5f * outAndBack(p); }
    void restore() override { offset = 0.0f; }
    // Creeps slowly back and forth, up to 0.7 m.
    void haunt(float time, float) override { offset = horrorWeight * 0.35f * (1.0f - std::cos(time * 0.5f)); }
};

// Rotation: the fan speeds up, then slows to a stop.
class CeilingFan : public Scene1Object
{
public:
    glm::vec3 axisPoint{ 0.0f };   // the fan's centre: it turns around the vertical line through here
    float angleDeg = 0.0f;

    glm::mat4 apply(const glm::mat4& base) const
    {
        glm::mat4 m = glm::translate(glm::mat4(1.0f), axisPoint);
        m = glm::rotate(m, glm::radians(angleDeg), glm::vec3(0, 1, 0));
        return glm::translate(m, -axisPoint) * base;
    }

protected:
    void animate(float p, float dt) override { angleDeg = std::fmod(angleDeg + 900.0f * outAndBack(p) * dt, 360.0f); }
    void restore() override { angleDeg = 0.0f; }
    // Slow and uneven, as if the motor is failing.
    void haunt(float time, float dt) override
    {
        float speed = 55.0f + 45.0f * std::sin(time * 1.1f) * std::sin(time * 0.37f);   // 10..100 deg/s
        angleDeg = std::fmod(angleDeg + horrorWeight * speed * dt, 360.0f);
    }
};

// Colour change: the screen pulses red (tint / tintAmount in lit.frag).
class HeartMonitor : public Scene1Object
{
public:
    glm::vec3 tintColor{ 1.0f, 0.05f, 0.05f };
    float tintAmount = 0.0f;

protected:
    void animate(float, float) override { tintAmount = 0.75f * (0.5f - 0.5f * std::cos(t * 2.0f * glm::pi<float>() * 1.2f)); }
    void restore() override { tintAmount = 0.0f; }
    // A short red flash every 3 seconds.
    void haunt(float time, float) override { tintAmount = horrorWeight * (std::fmod(time, 3.0f) < 0.3f ? 0.85f : 0.0f); }
};

// Hinge rotation: the entrance door creaks open on its hinge edge and swings shut.
// Scene1Corridor draws it with translate(hinge) * rotate(angle) * translate(-hinge).
class EntranceDoor : public Scene1Object
{
public:
    float angleDeg = 0.0f;   // + swings into the corridor

protected:
    void animate(float p, float) override { angleDeg = 70.0f * outAndBack(p); }
    void restore() override { angleDeg = 0.0f; }
    // Drifts a little ajar by itself.
    void haunt(float time, float) override { angleDeg = horrorWeight * (9.0f + 7.0f * std::sin(time * 0.8f)); }
};
