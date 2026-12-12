#pragma once
// The camera attached to the player (Member A). Each mode gives a position and a point to
// look at, for glm::lookAt (as in the labs' camera).
//
// First person: the camera is the nurse's eyes (position = eye, target = eye + direction);
// her model is not drawn.
// Third person: behind and above her shoulder, so her upper body is in view:
// position = head - forward * distance + right * side + up * height. If a wall is between her
// and that spot (Scene 1's corridor is only 3 m wide), the next closer of five distances is used, and the
// camera is clamped inside the scene with glm::clamp.
// Top / Front / Side (F1 / F2 / F3, or the buttons): above the middle of the scene, high
// enough that the whole scene fits in the 60 degree view; the scenes leave the ceiling out
// when the camera is above it (Scene 1 also its upper walls: a cut-away view). Top looks
// straight down, Front from the +Z side towards -Z, Side from the +X side towards -X. The
// player keeps walking normally and is always drawn. F4 returns to first or third person; in
// those, F4 switches between the two.
//
// The camera glides to each new position: every frame it moves part of the way there with
// glm::mix (the part grows with dt, so the speed is the same at any frame rate).
// snap() jumps straight there (scene switch).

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
        if (mode == FirstPerson) { wantPos = eye; wantTarget = eye + p.lookDir(); }
        else if (mode == ThirdPerson) thirdPerson(p, scene, wantPos, wantTarget);
        else overview(scene, aspect, wantPos, wantTarget);

        // First person follows her eyes exactly, except just after a change of view.
        bool glide = mode != FirstPerson || blend < 0.5f;
        if (snapNext || !glide) { pos = wantPos; target = wantTarget; snapNext = false; return; }
        pos = glm::mix(pos, wantPos, glm::min(1.0f, 8.0f * dt));
        target = glm::mix(target, wantTarget, glm::min(1.0f, 12.0f * dt));
    }

private:
    static constexpr float BACK = 2.2f, UP = 0.45f, SIDE = 0.35f;
    glm::vec3 eye{ 0.0f };
    float blend = 1.0f;          // seconds since the view changed
    Mode person = FirstPerson;   // the perspective view F4 returns to
    bool snapNext = true;

    // Top / Front / Side: the middle of the scene, seen from `height` metres away along the
    // view's direction. The height makes the larger of the scene's width (over the window's
    // aspect) and depth fill the 60 degree view: half the size / tan(30 degrees).
    void overview(const Scene& scene, float aspect, glm::vec3& wantPos, glm::vec3& wantTarget)
    {
        Bounds b = scene.bounds();
        const float wall = 0.5f;   // bounds() stop short of the walls; show the walls too
        float width = b.maxX - b.minX + 2.0f * wall, depth = b.maxZ - b.minZ + 2.0f * wall;
        glm::vec3 centre((b.minX + b.maxX) * 0.5f, 0.0f, (b.minZ + b.maxZ) * 0.5f);

        glm::vec3 dir;         // the way the camera looks
        float across, along;   // the scene's size across the picture and up the picture
        if (mode == Top)
        {
            dir = glm::normalize(glm::vec3(0.0f, -1.0f, -0.02f));   // a hair off vertical: the far side at the top
            across = width; along = depth;
        }
        else if (mode == Front)
        {
            dir = glm::normalize(glm::vec3(0.0f, -1.4f, -1.0f));    // from the front, looking down at 55 degrees
            across = width; along = depth;
        }
        else
        {
            dir = glm::normalize(glm::vec3(-1.0f, -1.4f, 0.0f));    // from the side, looking down at 55 degrees
            across = depth; along = width;
        }
        float halfView = std::tan(glm::radians(FOV * 0.5f));
        float height = glm::max(across / aspect, along) * 0.5f / halfView;
        if (mode != Top) height *= 1.2f;   // a slanted view needs a little more room
        wantPos = centre - dir * (height * 1.1f);   // and a small margin
        wantTarget = centre;
    }

    // Third person: behind, above and a little to the right of her head. Every point on the
    // line from her head back to the camera spot (checked every 10 cm) must be inside the
    // scene, at most 0.25 m past where her feet may go, and not in a wall; otherwise the next
    // closer distance is tried.
    void thirdPerson(const Player& p, const Scene& scene, glm::vec3& wantPos, glm::vec3& wantTarget)
    {
        glm::vec3 head = p.feet + glm::vec3(0.0f, Player::HEIGHT - 0.1f, 0.0f);
        glm::vec3 fwd = p.forward();
        glm::vec3 right = glm::normalize(glm::cross(fwd, glm::vec3(0, 1, 0)));
        glm::vec3 look = p.lookDir();
        Bounds b = scene.bounds();
        const float slack = 0.25f;   // the camera may go a little closer to a wall than her feet
        auto open = [&](glm::vec3 c)
        {
            bool inside = c.x >= b.minX - slack && c.x <= b.maxX + slack && c.z >= b.minZ - slack && c.z <= b.maxZ + slack;
            return inside && scene.canStand(glm::clamp(c.x, b.minX, b.maxX), glm::clamp(c.z, b.minZ, b.maxZ));
        };
        auto lineOpen = [&](float dist)
        {
            for (float s = 0.1f; s <= dist; s += 0.1f)
                if (!open(head - fwd * s)) return false;
            return open(head - fwd * dist);
        };

        const float distances[5] = { BACK, 1.8f, 1.4f, 1.0f, 0.6f };
        float d = distances[4];
        for (float tryD : distances)
            if (lineOpen(tryD)) { d = tryD; break; }
        // Closer = higher, looking down over her shoulder.
        wantPos = head - fwd * d + right * SIDE * (d / BACK) + glm::vec3(0.0f, UP + (BACK - d) * 0.5f, 0.0f);
        wantPos.x = glm::clamp(wantPos.x, b.minX - slack, b.maxX + slack);
        wantPos.z = glm::clamp(wantPos.z, b.minZ - slack, b.maxZ + slack);
        wantPos.y = glm::clamp(wantPos.y - look.y * d * 0.5f, 0.4f, 2.8f);   // looking down raises it; under the 3 m ceilings
        // Look past her head where she looks; the closer the camera, the more it looks down at
        // her chest instead, so she stays in the picture.
        float closeness = (BACK - d) / (BACK - distances[4]);   // 0 = full distance, 1 = closest
        wantTarget = glm::mix(head + look * 3.0f, p.feet + glm::vec3(0.0f, 1.0f, 0.0f) + fwd * 0.8f, closeness);
    }
};
