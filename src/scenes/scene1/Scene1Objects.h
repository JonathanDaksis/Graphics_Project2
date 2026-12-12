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
#include <algorithm>
#include <cmath>
#include <cstdlib>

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
        horrorOn = on;
        if (!active) haunt(time, dt);
    }

protected:
    bool active = false;
    float t = 0.0f;
    float horrorWeight = 0.0f;
    bool horrorOn = false;

    virtual void animate(float progress, float dt) = 0;   // progress 0..1 over `duration`
    virtual void restore() = 0;
    virtual void haunt(float time, float dt) = 0;          // horror motion, scaled by horrorWeight

    static float outAndBack(float progress) { return std::sin(glm::pi<float>() * progress); }   // 0 -> 1 -> 0
};

// A random number from 0 to 1, with C's rand() (as in learnopengl's Instancing chapter).
inline float random01() { return (float)std::rand() / (float)RAND_MAX; }

// A smooth wander between -1 and 1 for horror motion: two sines at unrelated speeds, so it
// does not look like a plain back-and-forth.
inline float wobble(float t) { return 0.6f * std::sin(t) + 0.4f * std::sin(t * 2.3f + 1.0f); }

// Horror: something that keeps slamming open and shut. Returns the new angle; `open` and
// `next` remember the state between frames. Each open or shut lasts 0.4 to 2 seconds.
inline float slamDoor(float angle, float openDeg, float weight, float time, float dt, bool& open, float& next)
{
    if (time >= next) { open = !open; next = time + 0.4f + 1.6f * random01(); }
    float goal = open ? openDeg * weight : 0.0f;
    float step = 260.0f * dt;   // degrees per second: fast, like a slam
    return std::abs(goal - angle) <= step ? goal : angle + (goal > angle ? step : -step);
}

// Translation: rolls 1.5 m forward and back.
// Horror: races down the corridor, spins 180 degrees at the end so it faces the way it will
// go, races back, spins again, and so on. When horror ends it drives home and turns back to
// its starting direction.
class Wheelchair : public Scene1Object
{
public:
    glm::vec3 home{ 0.0f };                   // where it stands (its pivot for spinning)
    glm::vec3 rollDir{ -1.0f, 0.0f, 0.0f };   // the way the model faces at rest: down the corridor (-X)
    float runLength = 10.0f;                  // metres from home to the far end of the run

    glm::mat4 apply(const glm::mat4& base) const
    {
        // Spin around its own centre, then move: along the corridor (run) and forward (E).
        glm::mat4 m = glm::translate(glm::mat4(1.0f), home + rollDir * run + facing() * offset);
        m = glm::rotate(m, glm::radians(yawDeg), glm::vec3(0, 1, 0));
        return glm::translate(m, -home) * base;
    }

protected:
    float offset = 0.0f;    // E interaction: metres forward along the way it faces
    float run = 0.0f;       // horror: metres from home along rollDir
    float yawDeg = 0.0f;    // extra turn: 0 = facing rollDir, 180 = facing back home
    float speed = 0.0f;     // m/s, builds up during a run
    bool outward = true;    // running away from home (true) or back (false)
    bool spinning = false;
    float spinTarget = 0.0f;

    glm::vec3 facing() const
    {
        float a = glm::radians(yawDeg);   // rotate rollDir by yawDeg around Y
        return glm::vec3(rollDir.x * std::cos(a) + rollDir.z * std::sin(a), 0.0f, -rollDir.x * std::sin(a) + rollDir.z * std::cos(a));
    }

    void animate(float p, float) override { offset = 1.5f * outAndBack(p); }
    void restore() override { offset = 0.0f; }

    void haunt(float, float dt) override
    {
        const float topSpeed = 5.5f, accel = 7.0f, spinSpeed = 400.0f;   // m/s, m/s^2, deg/s
        if (spinning)
        {
            float step = spinSpeed * dt;
            yawDeg = std::abs(spinTarget - yawDeg) <= step ? spinTarget : yawDeg + step;
            if (yawDeg == spinTarget) { spinning = false; yawDeg = std::fmod(yawDeg, 360.0f); }
            return;
        }
        bool home0 = !outward && run == 0.0f;
        if (!horrorOn)
        {
            if (run == 0.0f && yawDeg == 0.0f) { speed = 0.0f; return; }   // resting at home
            if (outward) { turnAround(); return; }                         // head home now
            if (home0) { turnAround(); return; }                           // face the start again
        }
        float goal = outward ? runLength : 0.0f;
        speed = std::min(topSpeed, speed + accel * dt);
        float step = speed * dt;
        run = std::abs(goal - run) <= step ? goal : run + (goal > run ? step : -step);
        if (run == goal && horrorOn) turnAround();
    }

    // Stops, then spins half a turn (always the same way) and runs the other way.
    void turnAround()
    {
        spinning = true;
        speed = 0.0f;
        spinTarget = yawDeg + 180.0f;
        outward = !outward;
    }
};

// Rotation: the fan speeds up, then slows to a stop.
class CeilingFan : public Scene1Object
{
public:
    glm::vec3 axisPoint{ 0.0f };   // the fan's centre: it turns around the vertical line through here
    float angleDeg = 0.0f;
    glm::vec3 shake{ 0.0f };       // horror: x/z tilt in degrees, y unused
    glm::vec3 drift{ 0.0f };       // horror: offset in metres

    glm::mat4 apply(const glm::mat4& base) const
    {
        glm::mat4 m = glm::translate(glm::mat4(1.0f), axisPoint + drift);
        m = glm::rotate(m, glm::radians(shake.x), glm::vec3(1, 0, 0));
        m = glm::rotate(m, glm::radians(shake.z), glm::vec3(0, 0, 1));
        m = glm::rotate(m, glm::radians(angleDeg), glm::vec3(0, 1, 0));
        return glm::translate(m, -axisPoint) * base;
    }

    void start() override { Scene1Object::start(); shake = drift = glm::vec3(0.0f); }

protected:
    void animate(float p, float dt) override { angleDeg = std::fmod(angleDeg + 900.0f * outAndBack(p) * dt, 360.0f); }
    void restore() override { angleDeg = 0.0f; shake = drift = glm::vec3(0.0f); }
    // Spins far too fast and lurches about on its mount: tilts and drifts that wander at
    // random, with a hard jolt now and then.
    void haunt(float time, float dt) override
    {
        float w = horrorWeight;
        float speed = 1100.0f + 350.0f * std::sin(time * 2.3f);   // degrees per second
        angleDeg = std::fmod(angleDeg + w * speed * dt, 360.0f);
        float jolt = std::sin(time * 1.7f) > 0.92f ? 2.5f : 1.0f;   // a hard jolt for a moment every ~3.7 s
        shake = w * jolt * glm::vec3(9.0f * wobble(time * 2.7f), 0.0f, 9.0f * wobble(time * 2.3f + 17.0f));
        drift = w * jolt * glm::vec3(0.06f * wobble(time * 3.1f + 5.0f), 0.0f, 0.06f * wobble(time * 2.9f + 41.0f));
    }
};

// Rotation (and translation): the medical cart rolls out from the wall, turns one slow full
// circle, and rolls back. It must leave the wall first: turning in place would swing its
// long end through it. What stands on its top shelf moves with it (same matrix).
// Horror: it shudders and twitches on its wheels.
class MedicalCart : public Scene1Object
{
public:
    glm::vec3 centre{ 0.0f };      // the vertical line it turns around (its middle, on the floor)
    glm::vec3 outDir{ 1.0f, 0.0f, 0.0f };   // away from the wall
    float outDistance = 0.5f;      // metres
    float swingRadius = 0.7f;      // half its diagonal: how far its corners reach while it turns
    float angleDeg = 0.0f;
    float offset = 0.0f;           // metres along outDir
    glm::vec3 shake{ 0.0f };       // horror: x = yaw jitter (degrees), y/z unused
    glm::vec3 drift{ 0.0f };       // horror: offset in metres

    glm::mat4 apply(const glm::mat4& base) const
    {
        glm::mat4 m = glm::translate(glm::mat4(1.0f), centre + outDir * offset + drift);
        m = glm::rotate(m, glm::radians(angleDeg + shake.x), glm::vec3(0, 1, 0));
        return glm::translate(m, -centre) * base;
    }

    void start() override { Scene1Object::start(); shake = drift = glm::vec3(0.0f); }

protected:
    // 0 - 20%: roll out; 20 - 85%: one turn, easing in and out; 85 - 100%: roll back.
    void animate(float p, float) override
    {
        offset = outDistance * (glm::smoothstep(0.0f, 0.2f, p) - glm::smoothstep(0.85f, 1.0f, p));
        angleDeg = 360.0f * glm::smoothstep(0.2f, 0.85f, p);
    }
    void restore() override { angleDeg = 0.0f; offset = 0.0f; shake = drift = glm::vec3(0.0f); }
    void haunt(float time, float) override
    {
        float w = horrorWeight;
        float jolt = std::sin(time * 1.3f + 2.0f) > 0.9f ? 3.0f : 1.0f;   // now and then a sharp twitch
        shake = w * jolt * glm::vec3(1.5f * wobble(time * 9.0f), 0.0f, 0.0f);
        drift = w * jolt * glm::vec3(0.02f * wobble(time * 11.0f + 3.0f), 0.0f, 0.02f * wobble(time * 10.0f + 29.0f));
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
    float strike = -1.0f, r = 0.0f;   // the current strike's number and its random 0..1
    // Lightning: every 0.7 s a strike of one to three quick flashes that die away fast,
    // over a dim red glow.
    void haunt(float time, float) override
    {
        const float period = 0.7f;
        float n = std::floor(time / period), local = time - n * period;
        if (n != strike) { strike = n; r = random01(); }   // a new strike: how many flashes
        auto flash = [&](float at) { return local < at ? 0.0f : glm::max(0.0f, 1.0f - (local - at) * 10.0f); };   // fades in 0.1 s
        float v = flash(0.0f);
        if (r > 0.3f)  v = std::max(v, 0.8f * flash(0.09f));
        if (r > 0.65f) v = std::max(v, flash(0.2f));
        tintAmount = horrorWeight * glm::clamp(0.15f + 0.85f * v, 0.0f, 0.95f);
    }
};

