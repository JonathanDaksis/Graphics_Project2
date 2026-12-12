#pragma once
// render/Lights.h - the lights: moonlight, lamps, flashlight, horror flicker, I / O / P / L keys (Member B).
// Sets every light uniform of lit.frag once per frame, for any scene.

#include <GLFW/glfw3.h>      // GLFW_KEY_I / O / P / L
#include <glm/glm.hpp>       // vec3, glm::mix, glm::clamp
#include <cmath>             // std::sin, std::cos
#include <string>            // std::string, std::to_string (uniform names)

#include "Contract.h"        // SceneLights, FrameContext
#include "render/Shader.h"   // Shader (to set the uniforms)

class Lights
{
public:
    // ---- LIGHT KEYS (I / O / P / L) ----
    // Brightness levels that I / O / P cycle through (0 = off, 1 = full).
    static constexpr float LEVELS[4] = { 0.0f, 0.3f, 0.7f, 1.0f };
    int dirLevel = 3, pointLevel = 3, spotLevel = 3;   // moonlight / lamp / flashlight level: index into LEVELS; all start at full
    bool autoEffect = false;                           // L key: automatic lamp colour effect on/off

    // Light keys (I / O / P / L). Returns true if the key was a light key.
    bool onKey(int key)
    {
        switch (key)
        {
        case GLFW_KEY_I: dirLevel   = (dirLevel + 1) % 4;   return true;   // I: next moonlight level (wraps 3 -> 0)
        case GLFW_KEY_O: pointLevel = (pointLevel + 1) % 4; return true;   // O: next lamp level
        case GLFW_KEY_P: spotLevel  = (spotLevel + 1) % 4;  return true;   // P: next flashlight level
        case GLFW_KEY_L: autoEffect = !autoEffect;          return true;   // L: colour effect on / off
        default: return false;                                             // not a light key
        }
    }

    // ---- APPLY LIGHTS (every frame) ----
    // flashlight = false turns the spotlight off (e.g. in the top / front / side views).
    void apply(const Shader& s, const SceneLights& L, const FrameContext& f, bool flashlight = true)
    {
        // Ease horror in and out so the switch isn't a hard cut.
        float target = f.horror ? 1.0f : 0.0f;                      // 1 = horror on, 0 = off
        float step = f.dt * 1.5f;   // How fast horror lighting fades in / out (bigger = faster)
        horror += glm::clamp(target - horror, -step, step);         // move towards the target, at most `step`
        const float t = f.time;                                      // seconds since start (for flicker / effects)

        // ---- MOONLIGHT (directional light) ----
        // Moonlight strength - ambient (light everywhere) / diffuse / specular multipliers;
        // horror dims it to 0.15. Its direction and colour: the scene's lights().
        s.setVec3("dirLight.direction", L.dirDirection);                 // moonlight direction
        s.setVec3("dirLight.ambient",  L.dirColor * 0.15f);              // moonlight ambient (light everywhere)
        s.setVec3("dirLight.diffuse",  L.dirColor * 0.5f);               // moonlight diffuse (on surfaces facing it)
        s.setVec3("dirLight.specular", L.dirColor * 0.2f);               // moonlight specular (shine)
        s.setFloat("dirLight.intensity", LEVELS[dirLevel] * glm::mix(1.0f, 0.15f, horror));   // I level, dimmed in horror

        // ---- LAMPS (point lights) ----
        glm::vec3 color = L.pointColor;                                  // lamp colour from the scene
        // Lamp automatic colour effect (L key): the 3 speeds are red, green, blue.
        if (autoEffect)   // each channel between 0.2 and 1, at its own speed
            color *= 0.6f + 0.4f * glm::vec3(std::sin(t * 2.0f), std::sin(t * 0.7f), std::sin(t * 1.3f));

        // Lamp horror flicker - fast sines at odd speeds, plus short drops to almost nothing
        // (0.55 = how often it drops out: bigger = rarer; 0.08 = how dark it gets).
        float flicker = 0.65f + 0.35f * std::sin(t * 13.7f) * std::sin(t * 7.3f + 1.3f);   // flicker brightness 0.3..1
        if (std::sin(t * 1.7f) * std::sin(t * 5.1f + 0.4f) > 0.55f) flicker *= 0.08f;       // sometimes almost goes out
        float pointI = LEVELS[pointLevel] * glm::mix(1.0f, flicker, horror);               // lamp intensity: O level x flicker

        int n = 1 + (int)L.morePointPos.size();                          // number of lamps: the main one + extras
        if (n > MAX_POINT_LIGHTS) n = MAX_POINT_LIGHTS;                  // at most 8 (lit.frag's array size)
        s.setInt("numPointLights", n);                                   // tell the shader how many
        for (int i = 0; i < n; i++)                                      // each lamp
        {
            std::string p = "pointLights[" + std::to_string(i) + "].";   // uniform name prefix, e.g. "pointLights[2]."
            s.setVec3(p + "position", i == 0 ? L.pointPos : L.morePointPos[i - 1]);   // lamp position
            s.setFloat(p + "constant", 1.0f);                            // attenuation constant term
            s.setFloat(p + "linear", L.pointLinear);                     // attenuation linear term (reach)
            s.setFloat(p + "quadratic", L.pointQuadratic);               // attenuation quadratic term (reach)
            // Lamp ambient (0.05) / specular (0.5); diffuse = brightness (pointStrength in the scene).
            s.setVec3(p + "ambient",  color * 0.05f);
            s.setVec3(p + "diffuse",  color * L.pointStrength);
            s.setVec3(p + "specular", color * 0.5f);
            s.setFloat(p + "intensity", pointI);                         // O level and horror flicker
        }

        // ---- FLASHLIGHT (spotlight from the camera) ----
        // Flashlight colour - torch (normal) and the red it turns in horror.
        glm::vec3 dir = f.camFront;                                      // points where the camera looks
        dir += horror * glm::vec3(std::sin(t * 1.9f) * 0.05f, std::sin(t * 2.7f) * 0.035f, std::cos(t * 1.3f) * 0.05f);   // horror: the beam wobbles
        glm::vec3 torch = glm::mix(glm::vec3(1.0f, 1.0f, 0.93f), glm::vec3(1.0f, 0.18f, 0.12f), horror * 0.8f);          // warm white -> red in horror

        s.setVec3("spotLight.position", f.camPos);                       // the flashlight is at the camera
        s.setVec3("spotLight.direction", glm::normalize(dir));           // beam direction
        // Flashlight cone size - bright inside 12.5 degrees, fading out to 17.5 degrees.
        s.setFloat("spotLight.cutOff", glm::cos(glm::radians(12.5f)));
        s.setFloat("spotLight.outerCutOff", glm::cos(glm::radians(17.5f)));
        s.setFloat("spotLight.constant", 1.0f);                          // attenuation constant term
        s.setFloat("spotLight.linear", 0.09f);   // Flashlight reach (smaller linear / quadratic = further)
        s.setFloat("spotLight.quadratic", 0.032f);
        s.setVec3("spotLight.ambient", 0.0f, 0.0f, 0.0f);                // no light outside the beam
        s.setVec3("spotLight.diffuse", torch);                           // beam colour
        s.setVec3("spotLight.specular", torch * 0.8f);                   // shine colour
        s.setFloat("spotLight.intensity", flashlight ? LEVELS[spotLevel] : 0.0f);   // P level, or off in Top / Front / Side
    }

private:
    static constexpr int MAX_POINT_LIGHTS = 8;   // most lamps at once - same as lit.frag
    float horror = 0.0f;                         // horror light fade: 0 = normal, 1 = full horror
};
