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
//
// Top / Front / Side (F1 / F2 / F3, or the buttons): fixed cameras that frame the whole
// scene, worked out from its bounds() and the window's shape, so they fit both scenes. All
// three look down from above the roof, so the scenes leave the ceiling out (Scene 1 also its
// upper walls, a cut-away view) and the camera sees into every room: Top straight down,
// Front from the +Z side looking towards -Z, Side from the +X side looking towards -X. The
// player keeps walking normally and is always drawn. F4 returns to the perspective view she
// was in (first or third person); in the perspective view F4 switches between the two.

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>

#include "Contract.h"
#include "core/Player.h"

class CameraRig
{
public:
    enum Mode { FirstPerson, ThirdPerson, Top, Front, Side };
    Mode mode = FirstPerson;
    static constexpr float FOV = 60.0f;   // vertical field of view, degrees

    glm::vec3 pos{ 0.0f }, target{ 0.0f };

    // F4 / the Perspective button: back to first or third person from Top / Front / Side;
    // in first or third person, switch between the two.
    void togglePerspective()
    {
        if (isPerspective()) person = (person == FirstPerson) ? ThirdPerson : FirstPerson;
        mode = person;
        blend = 0.0f;
    }
    void setView(Mode m) { if (m == FirstPerson || m == ThirdPerson) person = m; mode = m; blend = 0.0f; }
    bool isPerspective() const { return mode == FirstPerson || mode == ThirdPerson; }
    void snap() { snapNext = true; }

    // Her model is drawn except in first person, once the camera has left her head.
    bool showsPlayer() const { return mode != FirstPerson && glm::length(pos - eye) > 0.5f; }

    // aspect = window width / height (the Top / Front / Side views fit the scene to it).
    void update(const Player& p, const Scene& scene, float dt, float aspect)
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
        else if (mode == ThirdPerson) thirdPerson(p, scene, dt, wantPos, wantTarget);
        else overview(scene, aspect, wantPos, wantTarget);

        // First person follows her eyes exactly, except while gliding in from third person.
        bool glide = mode != FirstPerson || blend < 0.5f;
        if (snapNext || !glide) { pos = wantPos; target = wantTarget; snapNext = false; return; }
        pos += (wantPos - pos) * follow(dt, 9.0f);
        target += (wantTarget - target) * follow(dt, 12.0f);
    }

private:
    static constexpr float BACK = 2.2f, UP = 0.45f, SIDE = 0.35f, CLOSEST = 0.3f;
    glm::vec3 eye{ 0.0f };
    float distance = BACK;   // the smoothed distance behind her
    float blend = 1.0f;      // seconds since the view changed
    Mode person = FirstPerson;   // the perspective view F4 returns to
    bool snapNext = true;

    // Fraction of the remaining way to move this frame, for a speed `k` (1/s).
    static float follow(float dt, float k) { return 1.0f - std::exp(-k * dt); }

    // Top / Front / Side: looks at the middle of the scene from the view's direction, just
    // far enough away that every corner of the scene (floor to 2 m, so she is in it too) fits
    // in the picture.
    void overview(const Scene& scene, float aspect, glm::vec3& wantPos, glm::vec3& wantTarget)
    {
        Bounds b = scene.bounds();
        const float wall = 0.5f;   // bounds() stop short of the walls; show the walls too
        glm::vec3 lo(b.minX - wall, 0.0f, b.minZ - wall), hi(b.maxX + wall, 2.0f, b.maxZ + wall);
        glm::vec3 centre = (lo + hi) * 0.5f;

        const float down = glm::radians(55.0f);   // Front / Side look down this steeply
        glm::vec3 dir;
        if (mode == Top) dir = glm::normalize(glm::vec3(0.0f, -1.0f, -0.02f));   // a hair off vertical: far side at the top
        else if (mode == Front) dir = glm::vec3(0.0f, -std::sin(down), -std::cos(down));
        else dir = glm::vec3(-std::cos(down), -std::sin(down), 0.0f);
        glm::vec3 right = glm::normalize(glm::cross(dir, glm::vec3(0, 1, 0)));
        glm::vec3 up = glm::cross(right, dir);

        float ty = std::tan(glm::radians(FOV) * 0.5f), tx = ty * aspect;
        float d = 1.0f;
        for (int i = 0; i < 8; i++)
        {
            glm::vec3 c((i & 1) ? hi.x : lo.x, (i & 2) ? hi.y : lo.y, (i & 4) ? hi.z : lo.z);
            glm::vec3 q = c - centre;
            float depth = glm::dot(q, dir);   // further than the centre = positive
            d = glm::max(d, std::abs(glm::dot(q, right)) / tx - depth);
            d = glm::max(d, std::abs(glm::dot(q, up)) / ty - depth);
        }
        d *= 1.06f;   // a small margin round the edges
        wantPos = centre - dir * d;
        wantTarget = centre;
    }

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
