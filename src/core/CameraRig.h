#pragma once
// core/CameraRig.h - the camera: first person, third person, Top / Front / Side views (Member A).

#include <glm/glm.hpp>                   // vec3
#include <glm/gtc/matrix_transform.hpp>  // glm::radians
#include <cmath>                         // std::tan

#include "Contract.h"                    // Scene, Bounds
#include "core/Player.h"                 // the player the camera follows

class CameraRig
{
public:
    // ---- CAMERA MODES ----
    enum Mode { FirstPerson, ThirdPerson, Top, Front, Side };   // the five camera views
    Mode mode = FirstPerson;                // Starting camera (FirstPerson or ThirdPerson)
    static constexpr float FOV = 60.0f;     // Field of view (vertical, degrees; zoom in = smaller)

    glm::vec3 pos{ 0.0f }, target{ 0.0f };  // camera position this frame, and the point it looks at

    // ---- SWITCHING VIEWS ----
    // F4 / the Perspective button: back to first or third person from Top / Front / Side;
    // in first or third person, switch between the two.
    void togglePerspective()
    {
        if (isPerspective()) person = (person == FirstPerson) ? ThirdPerson : FirstPerson;   // already in perspective: swap first <-> third
        mode = person;                                                                      // go to that perspective view
        blend = 0.0f;                                                                       // a view change just happened (glide)
    }
    // F1 / F2 / F3: go to a view (remembering first / third person for F4)
    void setView(Mode m) { if (m == FirstPerson || m == ThirdPerson) person = m; mode = m; blend = 0.0f; }
    bool isPerspective() const { return mode == FirstPerson || mode == ThirdPerson; }   // first or third person?
    void snap() { snapNext = true; }                                                     // jump (no glide) next frame

    // The player's model is drawn except in first person, once the camera has left his head.
    bool showsPlayer() const { return mode != FirstPerson && glm::length(pos - eye) > 0.5f; }

    // ---- CAMERA GLIDE (called every frame) ----
    // aspect = window width / height (the Top / Front / Side views fit the scene to it).
    void update(const Player& p, const Scene& scene, float dt, float aspect)
    {
        eye = p.eye();                                                   // the player's eye position
        blend += dt;                                                     // time since the last view change
        glm::vec3 wantPos, wantTarget;                                   // where the camera should be, and look
        if (mode == FirstPerson) { wantPos = eye; wantTarget = eye + p.lookDir(); }   // first person: at his eyes, looking where he looks
        else if (mode == ThirdPerson) thirdPerson(p, scene, wantPos, wantTarget);    // third person: behind him
        else overview(scene, aspect, wantPos, wantTarget);                           // top / front / side

        // First person follows his eyes exactly, except just after a change of view.
        bool glide = mode != FirstPerson || blend < 0.5f;
        if (snapNext || !glide) { pos = wantPos; target = wantTarget; snapNext = false; return; }   // jump straight there
        // Camera smoothness - 8 and 12 = how fast it catches up (bigger = snappier, smaller = floatier).
        pos = glm::mix(pos, wantPos, glm::min(1.0f, 8.0f * dt));         // move part of the way to the wanted position
        target = glm::mix(target, wantTarget, glm::min(1.0f, 12.0f * dt));   // turn part of the way to the wanted target
    }

private:
    // Third person distance - BACK = metres behind his head, UP = metres above it,
    // SIDE = metres to his right (over-the-shoulder).
    static constexpr float BACK = 2.2f, UP = 0.45f, SIDE = 0.35f;
    glm::vec3 eye{ 0.0f };       // the player's eye position (from update)
    float blend = 1.0f;          // seconds since the view changed
    Mode person = FirstPerson;   // the perspective view F4 returns to
    bool snapNext = true;        // true = jump instead of glide next frame

    // ---- OVERVIEW: Top / Front / Side views ----
    // Top view / front view / side view - the `dir` vectors below are the directions the
    // camera looks (change -1.4 to tilt Front / Side more or less steeply).
    // Top / Front / Side: the middle of the scene, seen from `height` metres away along the
    // view's direction. The height makes the larger of the scene's width (over the window's
    // aspect) and depth fill the 60 degree view: half the size / tan(30 degrees).
    void overview(const Scene& scene, float aspect, glm::vec3& wantPos, glm::vec3& wantTarget)
    {
        Bounds b = scene.bounds();                                       // the scene's walkable limits
        const float wall = 0.5f;   // bounds() stop short of the walls; show the walls too
        float width = b.maxX - b.minX + 2.0f * wall, depth = b.maxZ - b.minZ + 2.0f * wall;   // scene size in X and Z
        glm::vec3 centre((b.minX + b.maxX) * 0.5f, 0.0f, (b.minZ + b.maxZ) * 0.5f);         // scene centre on the floor

        glm::vec3 dir;         // the way the camera looks
        float across, along;   // the scene's size across the picture and up the picture
        if (mode == Top)       // top view
        {
            dir = glm::normalize(glm::vec3(0.0f, -1.0f, -0.02f));   // a hair off vertical: the far side at the top
            across = width; along = depth;
        }
        else if (mode == Front)   // front view
        {
            dir = glm::normalize(glm::vec3(0.0f, -1.4f, -1.0f));    // from the front, looking down at 55 degrees
            across = width; along = depth;
        }
        else                      // side view
        {
            dir = glm::normalize(glm::vec3(-1.0f, -1.4f, 0.0f));    // from the side, looking down at 55 degrees
            across = depth; along = width;
        }
        float halfView = std::tan(glm::radians(FOV * 0.5f));         // tan(half the field of view)
        float height = glm::max(across / aspect, along) * 0.5f / halfView;   // distance at which the scene fits the view
        if (mode != Top) height *= 1.2f;   // a slanted view needs a little more room
        wantPos = centre - dir * (height * 1.1f);   // and a small margin
        wantTarget = centre;                        // look at the scene centre
    }

    // ---- THIRD PERSON CAMERA ----
    // Third person: behind, above and a little to the right of his head. Every point on the
    // line from his head back to the camera spot (checked every 10 cm) must be inside the
    // scene, at most 0.25 m past where his feet may go, and not in a wall; otherwise the next
    // closer distance is tried.
    void thirdPerson(const Player& p, const Scene& scene, glm::vec3& wantPos, glm::vec3& wantTarget)
    {
        glm::vec3 head = p.feet + glm::vec3(0.0f, Player::HEIGHT - 0.1f, 0.0f);   // his head (10 cm below the top)
        glm::vec3 fwd = p.forward();                                             // the way he faces
        glm::vec3 right = glm::normalize(glm::cross(fwd, glm::vec3(0, 1, 0)));   // his right
        glm::vec3 look = p.lookDir();                                            // the way he looks (with up/down)
        Bounds b = scene.bounds();                                               // the scene's walkable limits
        const float slack = 0.25f;   // the camera may go a little closer to a wall than his feet
        auto open = [&](glm::vec3 c)                                             // is point c free (not in a wall)?
        {
            bool inside = c.x >= b.minX - slack && c.x <= b.maxX + slack && c.z >= b.minZ - slack && c.z <= b.maxZ + slack;
            return inside && scene.canStand(glm::clamp(c.x, b.minX, b.maxX), glm::clamp(c.z, b.minZ, b.maxZ));
        };
        auto lineOpen = [&](float dist)                                          // is the line from his head back dist metres free?
        {
            for (float s = 0.1f; s <= dist; s += 0.1f)                           // every 10 cm
                if (!open(head - fwd * s)) return false;
            return open(head - fwd * dist);
        };

        // Third person - the distances tried, farthest first (closer ones when a wall is in the way).
        const float distances[5] = { BACK, 1.8f, 1.4f, 1.0f, 0.6f };
        float d = distances[4];                                                  // the closest, if none is free
        for (float tryD : distances)
            if (lineOpen(tryD)) { d = tryD; break; }                             // the farthest free distance
        // Closer = higher, looking down over his shoulder.
        wantPos = head - fwd * d + right * SIDE * (d / BACK) + glm::vec3(0.0f, UP + (BACK - d) * 0.5f, 0.0f);
        wantPos.x = glm::clamp(wantPos.x, b.minX - slack, b.maxX + slack);      // keep it inside the scene (x)
        wantPos.z = glm::clamp(wantPos.z, b.minZ - slack, b.maxZ + slack);      // keep it inside the scene (z)
        wantPos.y = glm::clamp(wantPos.y - look.y * d * 0.5f, 0.4f, 2.8f);   // looking down raises it; under the 3 m ceilings
        // Look past his head where he looks; the closer the camera, the more it looks down at
        // his chest instead, so he stays in the picture.
        float closeness = (BACK - d) / (BACK - distances[4]);   // 0 = full distance, 1 = closest
        wantTarget = glm::mix(head + look * 3.0f, p.feet + glm::vec3(0.0f, 1.0f, 0.0f) + fwd * 0.8f, closeness);
    }
};
