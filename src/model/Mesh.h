#pragma once
// Mesh: one drawable piece of a model, with its own vertices, indices and textures (Member C).
// Based on the Lab 4 mesh.h / learnopengl "Mesh" chapter.

#include <glm/glm.hpp>
#include <string>
#include <vector>

// One vertex. Its field order IS the vertex layout the GPU reads, so it must match
// the glVertexAttribPointer calls in setupMesh(): 0 = position, 1 = normal, 2 = texcoords.
struct Vertex {
    glm::vec3 Position;
    glm::vec3 Normal;
    glm::vec2 TexCoords;
};

// One loaded texture. type is "texture_diffuse" or "texture_specular".
struct Texture {
    unsigned int id;
    std::string type;
    std::string path;
};

class Mesh {
public:
    std::vector<Vertex>       vertices;
    std::vector<unsigned int> indices;
    std::vector<Texture>      textures;

    std::string name;                     // the node name from the file, e.g. "Drawer_03"
    glm::vec3 boundsMin, boundsMax;       // in the model's own space, for pivots and placement

    Mesh(std::vector<Vertex> vertices, std::vector<unsigned int> indices,
         std::vector<Texture> textures, std::string name);

    // Binds this mesh's textures, then draws it with whatever program is in use.
    // Samplers are named material.texture_diffuse1, material.texture_diffuse2, ...,
    // material.texture_specular1, ... (as in Member B's lit.frag). program is the shader's GL id (shader.ID).
    void draw(unsigned int program) const;

private:
    unsigned int VAO = 0, VBO = 0, EBO = 0;

    void setupMesh();
};
