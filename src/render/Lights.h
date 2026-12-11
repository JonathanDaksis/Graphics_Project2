#pragma once
// Lights: sets every light uniform of lit.frag once per frame, for any scene.
// Member B.
//
//   Lights lights;
//   key callback:   lights.onKey(key);                 // I / O / P / L (call it on GLFW_PRESS only)
//   every frame:    shader.use(); lights.apply(shader, scene->lights(), frame);
//
// I / O / P   cycle the moonlight / lamps / flashlight intensity: 1 -> 0 -> 0.3 -> 0.7 -> 1
// L           automatic effect on/off: the lamp colour drifts with sin(time), a different
//             speed per channel (Lab 5 Manual section 3)
// Horror      (FrameContext::horror) moonlight dims, the lamps flicker and sometimes almost
//             go out, the flashlight wobbles and turns red. Fades in and out over ~1 second.

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <cmath>
#include <string>

#include "Contract.h"
#include "render/Shader.h"

class Lights
{
public:
    static constexpr float LEVELS[4] = { 0.0f, 0.3f, 0.7f, 1.0f };
    int dirLevel = 3, pointLevel = 3, spotLevel = 3;   // index into LEVELS; all start at full
    bool autoEffect = false;                           // L key

    // Returns true if the key was a light key.
    bool onKey(int key)
    {
        switch (key)
        {
        case GLFW_KEY_I: dirLevel   = (dirLevel + 1) % 4;   return true;
        case GLFW_KEY_O: pointLevel = (pointLevel + 1) % 4; return true;
        case GLFW_KEY_P: spotLevel  = (spotLevel + 1) % 4;  return true;
        case GLFW_KEY_L: autoEffect = !autoEffect;          return true;
        default: return false;
        }
    }

    // flashlight = false turns the spotlight off (e.g. in the top / front / side views).
    void apply(const Shader& s, const SceneLights& L, const FrameContext& f, bool flashlight = true)
    {
        // Ease horror in and out so the switch isn't a hard cut.
        float target = f.horror ? 1.0f : 0.0f;
        float step = f.dt * 1.5f;
        horror += glm::clamp(target - horror, -step, step);
        const float t = f.time;

        // ---- Directional: moonlight ----
        s.setVec3("dirLight.direction", L.dirDirection);
        s.setVec3("dirLight.ambient",  L.dirColor * 0.15f);
        s.setVec3("dirLight.diffuse",  L.dirColor * 0.5f);
        s.setVec3("dirLight.specular", L.dirColor * 0.2f);
        s.setFloat("dirLight.intensity", LEVELS[dirLevel] * glm::mix(1.0f, 0.15f, horror));

        // ---- Point: the room's lamps ----
        glm::vec3 color = L.pointColor;
        if (autoEffect)   // each channel between 0.2 and 1, at its own speed
            color *= 0.6f + 0.4f * glm::vec3(std::sin(t * 2.0f), std::sin(t * 0.7f), std::sin(t * 1.3f));

        // Flicker: fast sines at odd speeds, plus short drops to almost nothing.
        float flicker = 0.65f + 0.35f * std::sin(t * 13.7f) * std::sin(t * 7.3f + 1.3f);
        if (std::sin(t * 1.7f) * std::sin(t * 5.1f + 0.4f) > 0.55f) flicker *= 0.08f;
        float pointI = LEVELS[pointLevel] * glm::mix(1.0f, flicker, horror);

        int n = 1 + (int)L.morePointPos.size();
        if (n > MAX_POINT_LIGHTS) n = MAX_POINT_LIGHTS;
        s.setInt("numPointLights", n);
        for (int i = 0; i < n; i++)
        {
            std::string p = "pointLights[" + std::to_string(i) + "].";
            s.setVec3(p + "position", i == 0 ? L.pointPos : L.morePointPos[i - 1]);
            s.setFloat(p + "constant", 1.0f);
            s.setFloat(p + "linear", L.pointLinear);
            s.setFloat(p + "quadratic", L.pointQuadratic);
            s.setVec3(p + "ambient",  color * 0.05f);
            s.setVec3(p + "diffuse",  color * L.pointStrength);
            s.setVec3(p + "specular", color * 0.5f);
            s.setFloat(p + "intensity", pointI);
        }

        // ---- Spot: the player's flashlight ----
        glm::vec3 dir = f.camFront;
        dir += horror * glm::vec3(std::sin(t * 1.9f) * 0.05f, std::sin(t * 2.7f) * 0.035f, std::cos(t * 1.3f) * 0.05f);
        glm::vec3 torch = glm::mix(glm::vec3(1.0f, 1.0f, 0.93f), glm::vec3(1.0f, 0.18f, 0.12f), horror * 0.8f);

        s.setVec3("spotLight.position", f.camPos);
        s.setVec3("spotLight.direction", glm::normalize(dir));
        s.setFloat("spotLight.cutOff", glm::cos(glm::radians(12.5f)));
        s.setFloat("spotLight.outerCutOff", glm::cos(glm::radians(17.5f)));
        s.setFloat("spotLight.constant", 1.0f);
        s.setFloat("spotLight.linear", 0.09f);
        s.setFloat("spotLight.quadratic", 0.032f);
        s.setVec3("spotLight.ambient", 0.0f, 0.0f, 0.0f);
        s.setVec3("spotLight.diffuse", torch);
        s.setVec3("spotLight.specular", torch * 0.8f);
        s.setFloat("spotLight.intensity", flashlight ? LEVELS[spotLevel] : 0.0f);
    }

private:
    static constexpr int MAX_POINT_LIGHTS = 8;   // same as lit.frag
    float horror = 0.0f;                         // 0 = normal, 1 = full horror
};
