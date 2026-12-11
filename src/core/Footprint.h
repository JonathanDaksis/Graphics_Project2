#pragma once
// Floor footprints of furniture, so the player cannot walk through it (Member A).
//
// A model's box (its min / max corners in its own file's coordinates) is moved by its model
// matrix; the 8 corners give a box on the floor in world space. Only things that start low
// enough to walk into count: a ceiling fan, a hanging lamp or a wall clock does not block.

#include <glm/glm.hpp>
#include <algorithm>

namespace footprint
{
    const float PLAYER_RADIUS = 0.25f;   // how close her centre may come to furniture
    const float REACHES_DOWN_TO = 1.0f;  // a model whose bottom is higher than this does not block

    // True if the floor point (x, z) is inside the model's footprint, grown by the player's radius.
    inline bool blocks(const glm::mat4& model, glm::vec3 lo, glm::vec3 hi, float x, float z)
    {
        glm::vec3 wlo(1e9f), whi(-1e9f);
        for (int i = 0; i < 8; i++)
        {
            glm::vec3 c((i & 1) ? hi.x : lo.x, (i & 2) ? hi.y : lo.y, (i & 4) ? hi.z : lo.z);
            glm::vec3 w = glm::vec3(model * glm::vec4(c, 1.0f));
            wlo = glm::min(wlo, w);
            whi = glm::max(whi, w);
        }
        if (wlo.y > REACHES_DOWN_TO) return false;
        const float r = PLAYER_RADIUS;
        return x > wlo.x - r && x < whi.x + r && z > wlo.z - r && z < whi.z + r;
    }
}
