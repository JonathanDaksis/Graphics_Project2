#include "scenes/scene2/MorgueObjects.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace {

const float PI = 3.14159265f;

// Eases 0 -> 1 as x goes from a to b, starting and stopping gently (smoothstep: the cubic
// curve 3x^2 - 2x^3, which has zero slope at both ends).
float ease(float x, float a, float b)
{
    float s = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return s * s * (3.0f - 2.0f * s);
}

// A repeatable "random" number in [0, 1) for a whole number n (for flicker).
float noise(int n)
{
    unsigned int h = (unsigned int)n * 374761393u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xFFFF) / 65536.0f;
}

} // namespace

// ---------------------------------------------------------------------------------------------
void MorgueObject::horror(bool on, float time, float dt)
{
    horrorTime = time;
    if (active) return;   // the interaction owns the object; horror waits
    // Fade the horror motion in or out over ~2 s, so the object never jumps.
    float target = on ? 1.0f : 0.0f;
    float step = 0.5f * dt;
    horrorWeight += std::clamp(target - horrorWeight, -step, step);
}

// ---------------------------------------------------------------------------------------------
// Drawer: open the door (0 - 15%), slide out (15 - 40%), hold, slide in (55 - 80%),
// close the door (82 - 97%). The phases are fractions of `duration`, so it always ends closed.
float MorgueDrawer::doorAngleDeg() const
{
    if (active)
    {
        float d = duration;
        return 100.0f * (ease(t, 0.0f, 0.15f * d) - ease(t, 0.82f * d, 0.97f * d));
    }
    // Horror: creaks ajar between 5 and 30 degrees.
    return horrorWeight * (17.5f + 12.5f * std::sin(0.7f * horrorTime));
}

float MorgueDrawer::trayOffset() const
{
    if (active)
    {
        float d = duration;
        return slideDistance * (ease(t, 0.15f * d, 0.40f * d) - ease(t, 0.55f * d, 0.80f * d));
    }
    // Horror: creeps out up to 25 cm and back, slowly.
    return horrorWeight * 0.25f * 0.5f * (1.0f - std::cos(0.45f * horrorTime));
}

glm::mat4 MorgueDrawer::doorMatrix() const
{
    // Rotate about the hinge line, not the door's own middle (3D rotation, general case):
    // move the hinge to the origin, rotate, move it back. Done in the file's coordinates,
    // where the hinge is vertical, then the fridge's placement puts it in the room.
    glm::mat4 m = fridgeMatrix;
    m = glm::translate(m, hingeLocal);
    m = glm::rotate(m, glm::radians(hingeSign * doorAngleDeg()), glm::vec3(0.0f, 1.0f, 0.0f));
    m = glm::translate(m, -hingeLocal);
    return m;
}

glm::mat4 MorgueDrawer::trayMatrix() const
{
    return glm::translate(glm::mat4(1.0f), slideDir * trayOffset()) * fridgeMatrix;
}

// ---------------------------------------------------------------------------------------------
// Body: three slow breaths, faded in and out so it starts and ends at its normal size.
glm::vec3 MorgueBody::scale() const
{
    float breath = 0.0f;   // 0 = at rest, 1 = fully swollen
    float amount = 0.0f;   // how much a full breath swells (fraction of the height)
    if (active)
    {
        float envelope = ease(t, 0.0f, 0.4f) * (1.0f - ease(t, duration - 0.6f, duration));
        breath = envelope * 0.5f * (1.0f - std::cos(2.0f * PI * t / (duration / 3.0f)));
        amount = 0.45f;
    }
    else
    {
        // Horror: shallow, slow breathing.
        breath = horrorWeight * 0.5f * (1.0f - std::cos(2.0f * PI * horrorTime / 3.5f));
        amount = 0.18f;
    }
    return glm::vec3(1.0f + 0.05f * amount * breath, 1.0f + amount * breath, 1.0f + 0.05f * amount * breath);
}

glm::mat4 MorgueBody::matrix() const
{
    // Scaling about a fixed point (3D scaling, general case): translate the fixed point to
    // the origin, scale, translate back.
    glm::mat4 m(1.0f);
    m = glm::translate(m, fixedPoint);
    m = glm::scale(m, scale());
    m = glm::translate(m, -fixedPoint);
    return m * placement;
}

// ---------------------------------------------------------------------------------------------
// Lamp: pushed, it swings 35 degrees, and the swing is faded out over the last 40% of
// `duration` so it hangs still again when the interaction ends.
glm::vec2 MorgueLamp::swingDeg() const
{
    if (active)
    {
        float fade = 1.0f - ease(t, 0.6f * duration, duration);
        return glm::vec2(35.0f * std::sin(2.4f * t) * fade, 0.0f);
    }
    // Horror: a slow, uneven sway on both axes.
    float a = 9.0f * std::sin(0.9f * horrorTime) + 3.0f * std::sin(2.3f * horrorTime);
    float b = 4.0f * std::sin(0.63f * horrorTime + 1.0f);
    return horrorWeight * glm::vec2(a, b);
}

glm::mat4 MorgueLamp::matrix() const
{
    // Rotation about a pivot (3D rotation, general case): T(pivot) * R * T(-pivot).
    glm::vec2 s = swingDeg();
    glm::mat4 m(1.0f);
    m = glm::translate(m, pivot);
    m = glm::rotate(m, glm::radians(s.x), glm::vec3(1.0f, 0.0f, 0.0f));
    m = glm::rotate(m, glm::radians(s.y), glm::vec3(0.0f, 0.0f, 1.0f));
    m = glm::translate(m, -pivot);
    return m * placement;
}

glm::vec3 MorgueLamp::bulbPosition() const
{
    return glm::vec3(matrix() * glm::vec4(bulbLocal, 1.0f));
}

// ---------------------------------------------------------------------------------------------
// X-ray viewer: switches on to a cold white glow (0 - 45%), then flickers red until the end.
glm::vec3 MorgueXray::tint() const
{
    if (active)
        return t < 0.45f * duration ? glm::vec3(0.92f, 0.97f, 1.0f) : glm::vec3(0.85f, 0.05f, 0.03f);
    // Horror: a sickly red flicker.
    return glm::vec3(0.75f, 0.08f, 0.05f);
}

float MorgueXray::tintAmount() const
{
    if (active)
    {
        if (t < 0.45f * duration)
            return 0.85f * ease(t, 0.0f, 0.3f);
        // Flicker: a new random brightness 14 times a second, fading out at the end.
        float fade = 1.0f - ease(t, duration - 0.4f, duration);
        return fade * (0.25f + 0.65f * noise((int)(t * 14.0f)));
    }
    // Horror: mostly dark, with a short flash now and then.
    int tick = (int)(horrorTime * 10.0f);
    float flash = noise(tick) > 0.82f ? 0.75f : 0.08f * noise(tick + 7);
    return horrorWeight * flash;
}
