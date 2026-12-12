#pragma once
// Furniture collision (Member A), with axis-aligned bounding boxes (AABB) as in learnopengl's
// Breakout "Collision detection" chapter: two boxes collide when they overlap on both axes.
// Here the boxes lie on the floor (x and z): the player is a small square around her feet,
// and each model is the box around its corners after its model matrix. Only things that
// start low enough to walk into count: a ceiling fan, a hanging lamp or a wall clock does not
// block.

#include <glm/glm.hpp>

namespace footprint
{
    const float PLAYER_RADIUS = 0.25f;   // half the width of the player's square
    const float REACHES_DOWN_TO = 1.0f;  // a model whose bottom is higher than this does not block

    // A box on the floor: its smallest corner (x, z) and its size.
    struct FloorBox { glm::vec2 position, size; };

    // learnopengl's CheckCollision (AABB - AABB).
    inline bool checkCollision(const FloorBox& one, const FloorBox& two)
    {
        bool collisionX = one.position.x + one.size.x >= two.position.x && two.position.x + two.size.x >= one.position.x;
        bool collisionY = one.position.y + one.size.y >= two.position.y && two.position.y + two.size.y >= one.position.y;
        return collisionX && collisionY;
    }

    // The player's square when her feet are at (x, z).
    inline FloorBox playerBox(float x, float z)
    {
        return { glm::vec2(x - PLAYER_RADIUS, z - PLAYER_RADIUS), glm::vec2(2.0f * PLAYER_RADIUS) };
    }

    // True if the player at (x, z) collides with the model whose box in its file is lo..hi.
    inline bool blocks(const glm::mat4& model, glm::vec3 lo, glm::vec3 hi, float x, float z)
    {
        // The model's box in the world: around its 8 corners after the model matrix.
        glm::vec3 wlo(1e9f), whi(-1e9f);
        for (int i = 0; i < 8; i++)
        {
            glm::vec3 c((i & 1) ? hi.x : lo.x, (i & 2) ? hi.y : lo.y, (i & 4) ? hi.z : lo.z);
            glm::vec3 w = glm::vec3(model * glm::vec4(c, 1.0f));
            wlo = glm::min(wlo, w);
            whi = glm::max(whi, w);
        }
        if (wlo.y > REACHES_DOWN_TO) return false;
        FloorBox furniture{ glm::vec2(wlo.x, wlo.z), glm::vec2(whi.x - wlo.x, whi.z - wlo.z) };
        return checkCollision(playerBox(x, z), furniture);
    }
}
