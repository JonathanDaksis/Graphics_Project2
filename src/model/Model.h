#pragma once
// model/Model.h - Model: loads a model file (.obj, .fbx, .gltf/.glb) with Assimp into Meshes (Member C).
// Based on the Lab 4 model.h / learnopengl "Model" chapter, plus fixes for downloaded models.

#include "model/Mesh.h"   // Mesh, Vertex, Texture

#include <glm/glm.hpp>
#include <string>
#include <vector>

// Assimp's types, declared here so this header doesn't need Assimp (Model.cpp includes it).
struct aiNode;
struct aiScene;
struct aiMesh;
struct aiMaterial;

class Model {
public:
    std::vector<Mesh> meshes;         // the model's parts
    std::string path;                 // the model file
    std::string directory;            // its folder (textures are looked for there)
    glm::vec3 boundsMin, boundsMax;   // whole model, in its own space

    explicit Model(const std::string& path);   // load the model file

    // Draws every mesh. program is the shader's GL id (shader.ID).
    void draw(unsigned int program) const;

    // Draws only the meshes whose name contains `part` (or all others when exclude = true).
    // Lets one file hold a moving part, e.g. draw the cabinet without "Drawer", then the
    // drawer again with its own model matrix.
    void drawPart(unsigned int program, const std::string& part, bool exclude = false) const;

    // false if the file couldn't be read. Draw a placeholder cube instead.
    bool ok() const { return !meshes.empty(); }

    // A matrix that puts the model's bottom centre at the origin and scales it so it is
    // `height` metres tall. Downloaded models come in any size and offset; multiply your
    // translate * rotate * scale by this and the model sits on the floor at real size.
    glm::mat4 fitToHeight(float height) const;

    // Same, but scales so the longest side is `length` metres.
    glm::mat4 fitToLength(float length) const;

    glm::vec3 size() const { return boundsMax - boundsMin; }   // model size in file units

private:
    int texturedMeshes = 0;   // how many parts have a texture (0 -> warning)

    void loadModel();                       // read the file with Assimp
    void processNode(const aiNode* node, const aiScene* scene, const glm::mat4& parentTransform);
    Mesh processMesh(const aiMesh* mesh, const aiScene* scene, const glm::mat4& transform, const std::string& name);
    std::vector<Texture> loadMaterialTextures(const aiMaterial* mat, int type, const std::string& typeName,
                                              const aiScene* scene);
    unsigned int loadOneTexture(const std::string& fileInModel, const aiScene* scene);
};
