#pragma once
// core/Footprint.h - furniture collision: the player cannot walk through models (Member A).
// Axis-aligned boxes (AABB), as in learnopengl's Breakout collision chapter.

#include <glm/glm.hpp>   // vec2, vec3, mat4

namespace footprint
{
    const float PLAYER_RADIUS = 0.25f;   // Player collision size - half the width of his square (metres)
    const float REACHES_DOWN_TO = 1.0f;  // A model whose bottom is higher than this (metres) does not block

    // A box on the floor: its smallest corner (x, z) and its size.
    struct FloorBox { glm::vec2 position, size; };

    // learnopengl's CheckCollision (AABB - AABB): true if the two boxes overlap.
    inline bool checkCollision(const FloorBox& one, const FloorBox& two)
    {
        bool collisionX = one.position.x + one.size.x >= two.position.x && two.position.x + two.size.x >= one.position.x;   // overlap in x?
        bool collisionY = one.position.y + one.size.y >= two.position.y && two.position.y + two.size.y >= one.position.y;   // overlap in z (stored as y)?
        return collisionX && collisionY;   // collide only if they overlap on both
    }

    // The player's collision square when his feet are at (x, z).
    inline FloorBox playerBox(float x, float z)
    {
        return { glm::vec2(x - PLAYER_RADIUS, z - PLAYER_RADIUS), glm::vec2(2.0f * PLAYER_RADIUS) };   // corner, size
    }

    // True if the player at (x, z) collides with the model whose box in its file is lo..hi.
    inline bool blocks(const glm::mat4& model, glm::vec3 lo, glm::vec3 hi, float x, float z)
    {
        // The model's box in the world: around its 8 corners after the model matrix.
        glm::vec3 wlo(1e9f), whi(-1e9f);                                         // world box: smallest / largest corner
        for (int i = 0; i < 8; i++)                                              // the 8 corners of the file's box
        {
            glm::vec3 c((i & 1) ? hi.x : lo.x, (i & 2) ? hi.y : lo.y, (i & 4) ? hi.z : lo.z);   // corner i
            glm::vec3 w = glm::vec3(model * glm::vec4(c, 1.0f));                // where that corner is in the world
            wlo = glm::min(wlo, w);                                              // grow the world box
            whi = glm::max(whi, w);
        }
        if (wlo.y > REACHES_DOWN_TO) return false;                               // hangs too high to walk into (fan, lamp)
        FloorBox furniture{ glm::vec2(wlo.x, wlo.z), glm::vec2(whi.x - wlo.x, whi.z - wlo.z) };   // its box on the floor
        return checkCollision(playerBox(x, z), furniture);                      // does the player's square overlap it?
    }
}
