#include "model/Model.h"
#include "model/Texture.h"

#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cfloat>
#include <filesystem>
#include <iostream>

namespace fs = std::filesystem;

// Assimp matrices are row-major, GLM's are column-major, so the rows become columns.
static glm::mat4 toGlm(const aiMatrix4x4& m)
{
    return glm::mat4(m.a1, m.b1, m.c1, m.d1,
                     m.a2, m.b2, m.c2, m.d2,
                     m.a3, m.b3, m.c3, m.d3,
                     m.a4, m.b4, m.c4, m.d4);
}

Model::Model(const std::string& path) : path(path)
{
    loadModel();
}

void Model::draw(unsigned int program) const
{
    for (const Mesh& mesh : meshes)
        mesh.draw(program);
}

void Model::drawPart(unsigned int program, const std::string& part, bool exclude) const
{
    for (const Mesh& mesh : meshes)
    {
        bool matches = mesh.name.find(part) != std::string::npos;
        if (matches != exclude)
            mesh.draw(program);
    }
}

glm::mat4 Model::fitToHeight(float height) const
{
    glm::vec3 s = size();
    float scale = s.y > 1e-6f ? height / s.y : 1.0f;
    glm::vec3 bottomCentre((boundsMin.x + boundsMax.x) * 0.5f, boundsMin.y, (boundsMin.z + boundsMax.z) * 0.5f);
    return glm::scale(glm::mat4(1.0f), glm::vec3(scale)) * glm::translate(glm::mat4(1.0f), -bottomCentre);
}

glm::mat4 Model::fitToLength(float length) const
{
    glm::vec3 s = size();
    float longest = std::max({ s.x, s.y, s.z });
    float scale = longest > 1e-6f ? length / longest : 1.0f;
    glm::vec3 bottomCentre((boundsMin.x + boundsMax.x) * 0.5f, boundsMin.y, (boundsMin.z + boundsMax.z) * 0.5f);
    return glm::scale(glm::mat4(1.0f), glm::vec3(scale)) * glm::translate(glm::mat4(1.0f), -bottomCentre);
}

void Model::loadModel()
{
    Assimp::Importer importer;
    // Triangulate: our pipeline only draws triangles.
    // FlipUVs: images store the top row first, OpenGL expects the bottom row first.
    // GenSmoothNormals: makes normals for models that ship without them, so lighting works.
    // JoinIdenticalVertices: shares vertices between triangles, so the index buffer is smaller.
    const aiScene* scene = importer.ReadFile(path,
        aiProcess_Triangulate | aiProcess_FlipUVs | aiProcess_GenSmoothNormals | aiProcess_JoinIdenticalVertices);

    if (!scene || scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE || !scene->mRootNode)
    {
        std::cerr << "ERROR::ASSIMP:: " << path << ": " << importer.GetErrorString() << std::endl;
        return;
    }
    directory = fs::path(path).parent_path().string();

    processNode(scene->mRootNode, scene, glm::mat4(1.0f));

    boundsMin = glm::vec3(FLT_MAX);
    boundsMax = glm::vec3(-FLT_MAX);
    for (const Mesh& mesh : meshes)
    {
        boundsMin = glm::min(boundsMin, mesh.boundsMin);
        boundsMax = glm::max(boundsMax, mesh.boundsMax);
    }

    glm::vec3 s = size();
    std::cout << "[Model] " << path << ": " << meshes.size() << " meshes, size "
              << s.x << " x " << s.y << " x " << s.z << std::endl;
    if (texturedMeshes == 0)
        std::cerr << "[Model] WARNING: " << path << " has NO textures. Untextured models don't count!" << std::endl;
}

// Walks the node tree. Each node has a transform relative to its parent (this is how a
// multi-part model places its parts). We multiply them down the tree and bake the result
// into the vertices, so every mesh comes out where the artist put it.
void Model::processNode(const aiNode* node, const aiScene* scene, const glm::mat4& parentTransform)
{
    glm::mat4 transform = parentTransform * toGlm(node->mTransformation);

    for (unsigned int i = 0; i < node->mNumMeshes; i++)
    {
        const aiMesh* mesh = scene->mMeshes[node->mMeshes[i]];
        meshes.push_back(processMesh(mesh, scene, transform, node->mName.C_Str()));
    }
    for (unsigned int i = 0; i < node->mNumChildren; i++)
        processNode(node->mChildren[i], scene, transform);
}

Mesh Model::processMesh(const aiMesh* mesh, const aiScene* scene, const glm::mat4& transform, const std::string& name)
{
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
    std::vector<Texture> textures;

    // Normals must use the inverse transpose, or a non-uniform scale bends them.
    glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(transform)));

    vertices.reserve(mesh->mNumVertices);
    for (unsigned int i = 0; i < mesh->mNumVertices; i++)
    {
        Vertex vertex;
        glm::vec3 p(mesh->mVertices[i].x, mesh->mVertices[i].y, mesh->mVertices[i].z);
        vertex.Position = glm::vec3(transform * glm::vec4(p, 1.0f));

        if (mesh->HasNormals())
        {
            glm::vec3 n(mesh->mNormals[i].x, mesh->mNormals[i].y, mesh->mNormals[i].z);
            n = normalMatrix * n;
            vertex.Normal = glm::length(n) > 1e-8f ? glm::normalize(n) : glm::vec3(0.0f, 1.0f, 0.0f);
        }
        else
            vertex.Normal = glm::vec3(0.0f, 1.0f, 0.0f);

        // Assimp supports up to 8 sets of texture coordinates per vertex; we use the first.
        if (mesh->mTextureCoords[0])
            vertex.TexCoords = glm::vec2(mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y);
        else
            vertex.TexCoords = glm::vec2(0.0f, 0.0f);

        vertices.push_back(vertex);
    }

    // Faces are triangles after aiProcess_Triangulate; flatten them into one index list.
    // Lines and points (1-2 indices) are skipped: we only draw triangles.
    for (unsigned int i = 0; i < mesh->mNumFaces; i++)
    {
        const aiFace& face = mesh->mFaces[i];
        if (face.mNumIndices != 3) continue;
        for (unsigned int j = 0; j < 3; j++)
            indices.push_back(face.mIndices[j]);
    }

    // mMaterialIndex is unsigned, so check it against the material count instead of >= 0.
    if (mesh->mMaterialIndex < scene->mNumMaterials)
    {
        const aiMaterial* material = scene->mMaterials[mesh->mMaterialIndex];

        std::vector<Texture> diffuseMaps = loadMaterialTextures(material, aiTextureType_DIFFUSE, "texture_diffuse", scene);
        // Models converted from glTF keep their colour map as "base color" instead of "diffuse".
        if (diffuseMaps.empty())
            diffuseMaps = loadMaterialTextures(material, aiTextureType_BASE_COLOR, "texture_diffuse", scene);

        if (!diffuseMaps.empty())
            texturedMeshes++;
        else
        {
            // No texture: draw the part in its material colour (e.g. plain metal), and say so.
            aiColor4D c(0.8f, 0.8f, 0.8f, 1.0f);
            if (material->Get(AI_MATKEY_BASE_COLOR, c) != AI_SUCCESS)
                material->Get(AI_MATKEY_COLOR_DIFFUSE, c);
            diffuseMaps.push_back({ solidColorTexture(glm::vec3(c.r, c.g, c.b)), "texture_diffuse", "#material-colour" });
            std::cerr << "[Model] note: " << path << " part '" << name << "' has no texture, using its material colour" << std::endl;
        }
        textures.insert(textures.end(), diffuseMaps.begin(), diffuseMaps.end());

        std::vector<Texture> specularMaps = loadMaterialTextures(material, aiTextureType_SPECULAR, "texture_specular", scene);
        textures.insert(textures.end(), specularMaps.begin(), specularMaps.end());
    }

    return Mesh(std::move(vertices), std::move(indices), std::move(textures), name);
}

std::vector<Texture> Model::loadMaterialTextures(const aiMaterial* mat, int type, const std::string& typeName,
                                                 const aiScene* scene)
{
    std::vector<Texture> textures;
    aiTextureType textureType = (aiTextureType)type;
    for (unsigned int i = 0; i < mat->GetTextureCount(textureType); i++)
    {
        aiString str;
        mat->GetTexture(textureType, i, &str);

        unsigned int id = loadOneTexture(str.C_Str(), scene);
        if (id != 0)
            textures.push_back({ id, typeName, str.C_Str() });
    }
    return textures;
}

// Finds and loads one texture named in the model file. Textures are cached by
// Texture.cpp, so the same image used by many meshes or models is loaded once.
unsigned int Model::loadOneTexture(const std::string& fileInModel, const aiScene* scene)
{
    // 1. Embedded in the file (.glb, many .fbx): the name is "*0", "*1", ... or the
    //    original file name. GetEmbeddedTexture handles both.
    if (const aiTexture* embedded = scene->GetEmbeddedTexture(fileInModel.c_str()))
    {
        std::string key = path + "|" + fileInModel;
        if (embedded->mHeight == 0)   // compressed (png/jpg bytes), mWidth = byte count
            return loadTextureFromMemory(reinterpret_cast<const unsigned char*>(embedded->pcData),
                                         (int)embedded->mWidth, key);

        // Uncompressed: mWidth x mHeight texels stored as BGRA.
        std::vector<unsigned char> rgba(embedded->mWidth * embedded->mHeight * 4);
        for (unsigned int t = 0; t < embedded->mWidth * embedded->mHeight; t++)
        {
            const aiTexel& texel = embedded->pcData[t];
            rgba[t * 4 + 0] = texel.r;
            rgba[t * 4 + 1] = texel.g;
            rgba[t * 4 + 2] = texel.b;
            rgba[t * 4 + 3] = texel.a;
        }
        return loadTextureFromPixels(rgba.data(), (int)embedded->mWidth, (int)embedded->mHeight, key);
    }

    // 2. A file next to the model. Files from other people's machines often hold
    //    Windows paths ("textures\wood.png") or absolute ones ("C:\Users\artist\wood.png"),
    //    so try the path as written, then just the file name, then a textures/ folder.
    std::string cleaned = fileInModel;
    std::replace(cleaned.begin(), cleaned.end(), '\\', '/');
    std::string fileName = fs::path(cleaned).filename().string();

    const std::string candidates[] = {
        directory + "/" + cleaned,
        directory + "/" + fileName,
        directory + "/textures/" + fileName,
        directory + "/Textures/" + fileName,
    };
    for (const std::string& candidate : candidates)
    {
        std::error_code ec;
        if (fs::exists(candidate, ec))
            return loadTexture(candidate);
    }

    std::cerr << "[Model] texture not found: '" << fileInModel << "' (looked in " << directory
              << "). Put the image next to the model." << std::endl;
    return 0;
}
