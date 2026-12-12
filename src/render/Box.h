#pragma once
// render/Box.h - a textured box between two corners, for floors, walls, ceilings and lamps.
// Texture coordinates are in metres divided by tileSize, so the texture repeats
// every tileSize metres (needs GL_REPEAT) instead of stretching over the whole wall.
// Vertex layout matches lit.vert: position (3), normal (3), texcoords (2).

#include <glad/glad.h>   // OpenGL functions
#include <glm/glm.hpp>   // vec2, vec3
#include <vector>        // std::vector (the vertex list)

class Box
{
public:
    glm::vec3 min, max;   // the box's smallest and largest corner (world, metres)

    // Build a box between corners a and b; the texture repeats every tileSize metres.
    Box(glm::vec3 a, glm::vec3 b, float tileSize)
        : min(glm::min(a, b)), max(glm::max(a, b))
    {
        std::vector<float> v;          // the vertices: 8 floats each (position, normal, texcoords)
        glm::vec3 s = max - min;       // box size in x, y, z
        float t = tileSize;            // texture tile size (metres)

        // One face = 2 triangles. Corners are given counter-clockwise seen from outside;
        // uv is the corner's position on the face, in metres.
        auto face = [&](glm::vec3 n, glm::vec3 p0, glm::vec3 p1, glm::vec3 p2, glm::vec3 p3,
                        glm::vec2 size)
        {
            glm::vec3 p[4] = { p0, p1, p2, p3 };                                    // the face's 4 corners
            glm::vec2 uv[4] = { {0, 0}, {size.x, 0}, {size.x, size.y}, {0, size.y} };   // their texture positions (metres)
            int order[6] = { 0, 1, 2, 2, 3, 0 };                                    // two triangles from 4 corners
            for (int i : order)
            {
                v.insert(v.end(), { p[i].x, p[i].y, p[i].z, n.x, n.y, n.z, uv[i].x / t, uv[i].y / t });   // position, normal, texcoords
            }
        };

        glm::vec3 lo = min, hi = max;   // shorter names for the corners
        // +Z and -Z faces (width along X, height along Y)
        face({0, 0, 1},  {lo.x, lo.y, hi.z}, {hi.x, lo.y, hi.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z}, {s.x, s.y});
        face({0, 0, -1}, {hi.x, lo.y, lo.z}, {lo.x, lo.y, lo.z}, {lo.x, hi.y, lo.z}, {hi.x, hi.y, lo.z}, {s.x, s.y});
        // +X and -X faces (width along Z)
        face({1, 0, 0},  {hi.x, lo.y, hi.z}, {hi.x, lo.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, hi.y, hi.z}, {s.z, s.y});
        face({-1, 0, 0}, {lo.x, lo.y, lo.z}, {lo.x, lo.y, hi.z}, {lo.x, hi.y, hi.z}, {lo.x, hi.y, lo.z}, {s.z, s.y});
        // +Y and -Y faces (floor top / ceiling underside)
        face({0, 1, 0},  {lo.x, hi.y, hi.z}, {hi.x, hi.y, hi.z}, {hi.x, hi.y, lo.z}, {lo.x, hi.y, lo.z}, {s.x, s.z});
        face({0, -1, 0}, {lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, lo.y, hi.z}, {lo.x, lo.y, hi.z}, {s.x, s.z});

        vertexCount = (int)(v.size() / 8);                               // 8 floats per vertex
        glGenVertexArrays(1, &VAO);                                      // create the VAO and VBO
        glGenBuffers(1, &VBO);
        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STATIC_DRAW);   // vertices to the GPU
        const int stride = 8 * sizeof(float);                            // bytes per vertex
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);                     // 0: position
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));   // 1: normal
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));   // 2: texture coordinates
        glEnableVertexAttribArray(2);
        glBindVertexArray(0);
    }

    // The box is built in world coordinates, so draw it with model = identity.
    void draw() const
    {
        glBindVertexArray(VAO);
        glDrawArrays(GL_TRIANGLES, 0, vertexCount);   // 6 faces x 2 triangles
        glBindVertexArray(0);
    }

private:
    unsigned int VAO = 0, VBO = 0;   // GPU buffers
    int vertexCount = 0;             // number of vertices (36)
};
