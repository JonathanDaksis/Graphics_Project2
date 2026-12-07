#pragma once
// Model: loads a model file (.obj, .fbx, .gltf/.glb) with Assimp and turns it into Meshes (Member C).
// Based on the Lab 4 model.h / learnopengl "Model" chapter, with fixes for downloaded models:
//  - node transforms are applied, so multi-part FBX files come out assembled
//  - textures embedded inside .fbx / .glb files are loaded
//  - glTF-style "base color" textures are used when there is no diffuse texture
//  - Windows (\) and absolute texture paths in the file are handled
//  - a warning is printed for any part with no texture (untextured models don't count)
//
// Usage:
//   Model table(PROJECT_ROOT "/assets/scene2/autopsy_table/table.fbx");
//   glm::mat4 m = translate * rotate * scale * table.fitToHeight(0.9f);
//   shader.setMat4("uModel", m);
//   table.draw(shader.ID);

#include "model/Mesh.h"

#include <glm/glm.hpp>
#include <string>
#include <vector>

struct aiNode;
struct aiScene;
struct aiMesh;
struct aiMaterial;

class Model {
public:
    std::vector<Mesh> meshes;
    std::string path;
    std::string directory;
    glm::vec3 boundsMin, boundsMax;   // whole model, in its own space

    explicit Model(const std::string& path);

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

    glm::vec3 size() const { return boundsMax - boundsMin; }

private:
    int texturedMeshes = 0;

    void loadModel();
    void processNode(const aiNode* node, const aiScene* scene, const glm::mat4& parentTransform);
    Mesh processMesh(const aiMesh* mesh, const aiScene* scene, const glm::mat4& transform, const std::string& name);
    std::vector<Texture> loadMaterialTextures(const aiMaterial* mat, int type, const std::string& typeName,
                                              const aiScene* scene);
    unsigned int loadOneTexture(const std::string& fileInModel, const aiScene* scene);
};
