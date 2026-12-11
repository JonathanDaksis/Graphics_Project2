#pragma once
// The camera attached to the player (Member A).
//
// First person: the camera is the nurse's eyes; her model is not drawn.
// Third person: the camera floats behind and above her shoulder, looking past her head, so
// her upper body is in view. If the spot behind her is inside a wall (Scene 1's corridor is
// only 3 m wide), the camera slides in closer and rises to look down over her shoulder.
//
// Smoothness: the third-person camera never jumps. It glides towards where it should be
// (exponential smoothing, so it is the same at any frame rate), pulls in quickly when a wall
// comes between it and her, and backs out slowly when the wall is gone. F4 glides between
// the two views as well. snap() jumps straight there (scene switch).

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>

#include "Contract.h"
#include "core/Player.h"

class CameraRig
{
public:
    enum Mode { FirstPerson, ThirdPerson };
    Mode mode = FirstPerson;

    glm::vec3 pos{ 0.0f }, target{ 0.0f };

    void togglePerspective() { mode = (mode == FirstPerson) ? ThirdPerson : FirstPerson; blend = 0.0f; }
    void snap() { snapNext = true; }

    // Her model is drawn in third person, once the camera has left her head.
    bool showsPlayer() const { return mode != FirstPerson && glm::length(pos - eye) > 0.5f; }

    void update(const Player& p, const Scene& scene, float dt)
    {
        eye = p.eye();
        blend += dt;
        glm::vec3 wantPos, wantTarget;
        if (mode == FirstPerson)
        {
            wantPos = eye;
            wantTarget = eye + p.lookDir();
            distance = BACK;   // third person starts from full distance next time
        }
        else thirdPerson(p, scene, dt, wantPos, wantTarget);

        // First person follows her eyes exactly, except while gliding in from third person.
        bool glide = mode == ThirdPerson || blend < 0.5f;
        if (snapNext || !glide) { pos = wantPos; target = wantTarget; snapNext = false; return; }
        pos += (wantPos - pos) * follow(dt, 9.0f);
        target += (wantTarget - target) * follow(dt, 12.0f);
    }

private:
    static constexpr float BACK = 2.2f, UP = 0.45f, SIDE = 0.35f, CLOSEST = 0.3f;
    glm::vec3 eye{ 0.0f };
    float distance = BACK;   // the smoothed distance behind her
    float blend = 1.0f;      // seconds since F4
    bool snapNext = true;

    // Fraction of the remaining way to move this frame, for a speed `k` (1/s).
    static float follow(float dt, float k) { return 1.0f - std::exp(-k * dt); }

    void thirdPerson(const Player& p, const Scene& scene, float dt, glm::vec3& wantPos, glm::vec3& wantTarget)
    {
        glm::vec3 head = p.feet + glm::vec3(0.0f, Player::HEIGHT - 0.1f, 0.0f);
        glm::vec3 fwd = p.forward();
        glm::vec3 right = glm::normalize(glm::cross(fwd, glm::vec3(0, 1, 0)));
        glm::vec3 look = p.lookDir();
        auto spot = [&](float d) { return head - fwd * d + right * SIDE * (d / BACK); };

        // How far back the camera may be: walk back from her along the line to the camera and
        // stop at the first wall, so it never ends up in the room on the other side of one.
        // The camera may go closer to a wall than her feet may (0.25 m past the player's
        // bounds), but not through it.
        Bounds b = scene.bounds();
        auto open = [&](glm::vec3 c)
        {
            const float slack = 0.25f;
            return c.x >= b.minX - slack && c.x <= b.maxX + slack && c.z >= b.minZ - slack && c.z <= b.maxZ + slack
                && scene.canStand(glm::clamp(c.x, b.minX, b.maxX), glm::clamp(c.z, b.minZ, b.maxZ));
        };
        float allowed = CLOSEST;
        while (allowed + 0.05f <= BACK && open(spot(allowed + 0.05f))) allowed += 0.05f;
        // Pull in fast (a wall is there), back out slowly (no sudden jump when it is gone).
        float k = allowed < distance ? 14.0f : 3.0f;
        distance += (allowed - distance) * follow(dt, k);
        distance = glm::min(distance, allowed + 0.15f);   // never far inside a wall
        float d = distance;

        // Pulled in = higher up, looking down over her shoulder.
        wantPos = spot(d) + glm::vec3(0.0f, UP + (BACK - d) * 0.5f, 0.0f);
        wantPos.y -= look.y * d * 0.5f;                  // looking down raises the camera, looking up lowers it
        wantPos.y = glm::clamp(wantPos.y, 0.4f, 2.8f);   // stay under the 3 m ceilings
        // Aim past her head where she looks; the closer the camera is, the more it aims down
        // at her chest instead, so she stays in the picture.
        float t = (BACK - d) / (BACK - CLOSEST);
        wantTarget = glm::mix(head + look * 3.0f, p.feet + glm::vec3(0.0f, 1.0f, 0.0f) + fwd * 0.8f, t);
    }
};
