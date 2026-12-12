// model/Mesh.cpp - one drawable piece of a model (Member C). Declared in Mesh.h.
#include "model/Mesh.h"

#include <glad/glad.h>   // OpenGL functions
#include <cfloat>        // FLT_MAX
#include <cstddef>       // offsetof

Mesh::Mesh(std::vector<Vertex> vertices, std::vector<unsigned int> indices,
           std::vector<Texture> textures, std::string name)
    : vertices(std::move(vertices)), indices(std::move(indices)),
      textures(std::move(textures)), name(std::move(name))
{
    boundsMin = glm::vec3(FLT_MAX);              // the mesh's box: start inside-out
    boundsMax = glm::vec3(-FLT_MAX);
    for (const Vertex& v : this->vertices)        // grow it around every vertex
    {
        boundsMin = glm::min(boundsMin, v.Position);
        boundsMax = glm::max(boundsMax, v.Position);
    }

    setupMesh();                                  // send it to the GPU
}

// Draw the mesh with its textures.
void Mesh::draw(unsigned int program) const
{
    unsigned int diffuseNr = 1;                   // counts diffuse textures: texture_diffuse1, 2, ...
    unsigned int specularNr = 1;                  // counts specular textures

    for (unsigned int i = 0; i < textures.size(); i++)   // each texture
    {
        glActiveTexture(GL_TEXTURE0 + i); // activate texture unit i before binding

        std::string number;                       // its number in the uniform name
        const std::string& type = textures[i].type;
        if (type == "texture_diffuse")
            number = std::to_string(diffuseNr++);
        else if (type == "texture_specular")
            number = std::to_string(specularNr++);

        glUniform1i(glGetUniformLocation(program, ("material." + type + number).c_str()), i);   // e.g. material.texture_diffuse1 = unit i
        glBindTexture(GL_TEXTURE_2D, textures[i].id);                                           // the texture on unit i
    }
    glActiveTexture(GL_TEXTURE0); // reset to a sane default for whatever draws next

    glBindVertexArray(VAO);                                                       // this mesh's vertices
    glDrawElements(GL_TRIANGLES, (GLsizei)indices.size(), GL_UNSIGNED_INT, 0);    // draw its triangles
    glBindVertexArray(0);
}

// Create the GPU buffers and describe the vertex layout (learnopengl Mesh::setupMesh).
void Mesh::setupMesh()
{
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glGenBuffers(1, &EBO);

    glBindVertexArray(VAO);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);   // vertices to the GPU

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);   // indices to the GPU

    // Vertex is a plain struct, so offsetof() finds where each field starts.
    glEnableVertexAttribArray(0); // position
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Position));

    glEnableVertexAttribArray(1); // normal
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Normal));

    glEnableVertexAttribArray(2); // texture coordinates
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, TexCoords));

    glBindVertexArray(0);
}
