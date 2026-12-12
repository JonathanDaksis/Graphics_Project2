#pragma once
// A model with a skeleton (Member A, for the player). Follows learnopengl's "Skeletal
// Animation" chapter: its mesh.h (vertices with bone IDs and weights), model_animation.h
// (ExtractBoneWeightForVertices, the bone info map) and assimp_glm_helpers.h. The skeleton
// (the node tree) is read as in its Animation::ReadHierarchyData, so an animator can walk
// it and work out each bone's matrix (see WalkAnimator.h).
// Textures: each mesh's diffuse texture, loaded with stb_image (model/Texture.h). A model whose
// file does not name its textures is given them by material name; a material with neither
// is drawn in its colour.
// A mesh without bones (the doctor's clipboard and pen) gets its node as its one bone, so it
// moves with whatever that node hangs from (his hand).

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <iostream>
#include <map>
#include <string>
#include <vector>

#include "render/Shader.h"
#include "model/Texture.h"

namespace anim
{
    const int MAX_BONE_INFLUENCE = 4;   // bones per vertex
    const int MAX_BONES = 100;          // size of finalBonesMatrices in the shader

    struct Vertex
    {
        glm::vec3 Position;
        glm::vec3 Normal;
        glm::vec2 TexCoords;
        int m_BoneIDs[MAX_BONE_INFLUENCE];       // bone indexes which will influence this vertex
        float m_Weights[MAX_BONE_INFLUENCE];     // weights from each bone
    };

    struct BoneInfo
    {
        int id;              // index in finalBoneMatrices
        glm::mat4 offset;    // from model space to the bone's space (the inverse bind pose)
    };

    // A node of the skeleton (learnopengl's AssimpNodeData).
    struct NodeData
    {
        glm::mat4 transformation;
        std::string name;
        std::vector<NodeData> children;
    };

    // learnopengl's AssimpGLMHelpers::ConvertMatrixToGLMFormat (Assimp is row-major).
    inline glm::mat4 toGlm(const aiMatrix4x4& from)
    {
        glm::mat4 to;
        to[0][0] = from.a1; to[1][0] = from.a2; to[2][0] = from.a3; to[3][0] = from.a4;
        to[0][1] = from.b1; to[1][1] = from.b2; to[2][1] = from.b3; to[3][1] = from.b4;
        to[0][2] = from.c1; to[1][2] = from.c2; to[2][2] = from.c3; to[3][2] = from.c4;
        to[0][3] = from.d1; to[1][3] = from.d2; to[2][3] = from.d3; to[3][3] = from.d4;
        return to;
    }

    class Mesh
    {
    public:
        std::vector<Vertex> vertices;
        std::vector<unsigned int> indices;
        unsigned int texture = 0;   // diffuse

        Mesh(std::vector<Vertex> v, std::vector<unsigned int> i, unsigned int tex)
            : vertices(std::move(v)), indices(std::move(i)), texture(tex) { setupMesh(); }

        void Draw(const Shader& shader) const
        {
            glActiveTexture(GL_TEXTURE0);
            shader.setInt("material.texture_diffuse1", 0);
            glBindTexture(GL_TEXTURE_2D, texture);
            glBindVertexArray(VAO);
            glDrawElements(GL_TRIANGLES, (GLsizei)indices.size(), GL_UNSIGNED_INT, 0);
            glBindVertexArray(0);
        }

    private:
        unsigned int VAO = 0, VBO = 0, EBO = 0;

        // As learnopengl's Mesh::setupMesh, with the bone IDs (ints: glVertexAttribIPointer)
        // and weights after position, normal and texture coordinates.
        void setupMesh()
        {
            glGenVertexArrays(1, &VAO);
            glGenBuffers(1, &VBO);
            glGenBuffers(1, &EBO);
            glBindVertexArray(VAO);
            glBindBuffer(GL_ARRAY_BUFFER, VBO);
            glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Normal));
            glEnableVertexAttribArray(2);
            glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, TexCoords));
            glEnableVertexAttribArray(3);
            glVertexAttribIPointer(3, 4, GL_INT, sizeof(Vertex), (void*)offsetof(Vertex, m_BoneIDs));
            glEnableVertexAttribArray(4);
            glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, m_Weights));
            glBindVertexArray(0);
        }
    };

    class SkinnedModel
    {
    public:
        std::vector<Mesh> meshes;
        std::map<std::string, BoneInfo> boneInfoMap;
        int boneCounter = 0;
        NodeData root;   // the skeleton

        // textureFor: material name -> image file next to the model, for files that do not
        // name their textures.
        explicit SkinnedModel(const std::string& path, std::map<std::string, std::string> textureFor = {})
            : textureFor(std::move(textureFor))
        {
            Assimp::Importer importer;
            const aiScene* scene = importer.ReadFile(path, aiProcess_Triangulate | aiProcess_GenSmoothNormals | aiProcess_FlipUVs | aiProcess_LimitBoneWeights);
            if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode)
            {
                std::cout << "ERROR::ASSIMP:: " << importer.GetErrorString() << std::endl;
                return;
            }
            directory = path.substr(0, path.find_last_of('/'));
            processNode(scene->mRootNode, scene, glm::mat4(1.0f));
            readHierarchyData(root, scene->mRootNode);
            std::cout << "  skinned model: " << meshes.size() << " meshes, " << boneCounter << " bones" << std::endl;
        }

        void Draw(const Shader& shader) const { for (const Mesh& m : meshes) m.Draw(shader); }

    private:
        std::string directory;
        std::map<std::string, std::string> textureFor;

        // `global`: the node's place in the model (parent's global * its own).
        void processNode(aiNode* node, const aiScene* scene, glm::mat4 parentGlobal)
        {
            glm::mat4 global = parentGlobal * toGlm(node->mTransformation);
            for (unsigned int i = 0; i < node->mNumMeshes; i++)
                meshes.push_back(processMesh(scene->mMeshes[node->mMeshes[i]], scene, node->mName.C_Str(), global));
            for (unsigned int i = 0; i < node->mNumChildren; i++)
                processNode(node->mChildren[i], scene, global);
        }

        static void setVertexBoneDataToDefault(Vertex& vertex)
        {
            for (int i = 0; i < MAX_BONE_INFLUENCE; i++) { vertex.m_BoneIDs[i] = -1; vertex.m_Weights[i] = 0.0f; }
        }

        static void setVertexBoneData(Vertex& vertex, int boneID, float weight)
        {
            for (int i = 0; i < MAX_BONE_INFLUENCE; ++i)
                if (vertex.m_BoneIDs[i] < 0) { vertex.m_Weights[i] = weight; vertex.m_BoneIDs[i] = boneID; break; }
        }

        Mesh processMesh(aiMesh* mesh, const aiScene* scene, const std::string& nodeName, const glm::mat4& meshGlobal)
        {
            std::vector<Vertex> vertices;
            std::vector<unsigned int> indices;
            for (unsigned int i = 0; i < mesh->mNumVertices; i++)
            {
                Vertex vertex;
                setVertexBoneDataToDefault(vertex);
                vertex.Position = glm::vec3(mesh->mVertices[i].x, mesh->mVertices[i].y, mesh->mVertices[i].z);
                vertex.Normal = mesh->HasNormals() ? glm::vec3(mesh->mNormals[i].x, mesh->mNormals[i].y, mesh->mNormals[i].z) : glm::vec3(0, 1, 0);
                vertex.TexCoords = mesh->mTextureCoords[0] ? glm::vec2(mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y) : glm::vec2(0.0f);
                vertices.push_back(vertex);
            }
            for (unsigned int i = 0; i < mesh->mNumFaces; i++)
                for (unsigned int j = 0; j < mesh->mFaces[i].mNumIndices; j++)
                    indices.push_back(mesh->mFaces[i].mIndices[j]);

            // The diffuse texture: its file, next to the model.
            unsigned int tex = 0;
            aiMaterial* material = scene->mMaterials[mesh->mMaterialIndex];
            aiString file;
            auto given = textureFor.find(material->GetName().C_Str());
            if (material->GetTexture(aiTextureType_DIFFUSE, 0, &file) == AI_SUCCESS)
                tex = loadTexture(directory + "/" + file.C_Str());
            else if (given != textureFor.end())
                tex = loadTexture(directory + "/" + given->second);
            else
            {
                aiColor3D colour(0.8f, 0.8f, 0.8f);
                material->Get(AI_MATKEY_COLOR_DIFFUSE, colour);
                tex = solidColorTexture(glm::vec3(colour.r, colour.g, colour.b));
            }

            if (mesh->mNumBones > 0) extractBoneWeightForVertices(vertices, mesh, meshGlobal);
            else nodeAsBone(vertices, nodeName);
            return Mesh(vertices, indices, tex);
        }

        // A mesh without bones: its vertices are in its node's space, so the node is its bone
        // (offset = identity) with all the weight.
        void nodeAsBone(std::vector<Vertex>& vertices, const std::string& nodeName)
        {
            if (boneInfoMap.find(nodeName) == boneInfoMap.end())
                boneInfoMap[nodeName] = BoneInfo{ boneCounter++, glm::mat4(1.0f) };
            int id = boneInfoMap[nodeName].id;
            for (Vertex& v : vertices) setVertexBoneData(v, id, 1.0f);
        }

        // learnopengl's ExtractBoneWeightForVertices: every bone of the mesh gets an ID (the
        // same bone in another mesh keeps its ID) and adds its weight to the vertices it moves.
        //
        // One addition: in some files (the doctor's) every mesh sits on its own node, so the
        // same bone's offset differs from mesh to mesh, and learnopengl keeps only the first.
        // So each mesh is first moved into the model's space (its node's global matrix), and
        // the offset kept is offset * inverse(meshGlobal): the same for every mesh.
        void extractBoneWeightForVertices(std::vector<Vertex>& vertices, aiMesh* mesh, const glm::mat4& meshGlobal)
        {
            glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(meshGlobal)));
            for (Vertex& v : vertices)
            {
                v.Position = glm::vec3(meshGlobal * glm::vec4(v.Position, 1.0f));
                v.Normal = glm::normalize(normalMatrix * v.Normal);
            }
            glm::mat4 fromModel = glm::inverse(meshGlobal);
            for (unsigned int boneIndex = 0; boneIndex < mesh->mNumBones; ++boneIndex)
            {
                int boneID = -1;
                std::string boneName = mesh->mBones[boneIndex]->mName.C_Str();
                if (boneInfoMap.find(boneName) == boneInfoMap.end())
                {
                    BoneInfo newBoneInfo;
                    newBoneInfo.id = boneCounter;
                    newBoneInfo.offset = toGlm(mesh->mBones[boneIndex]->mOffsetMatrix) * fromModel;
                    boneInfoMap[boneName] = newBoneInfo;
                    boneID = boneCounter;
                    boneCounter++;
                }
                else boneID = boneInfoMap[boneName].id;

                aiVertexWeight* weights = mesh->mBones[boneIndex]->mWeights;
                for (unsigned int weightIndex = 0; weightIndex < mesh->mBones[boneIndex]->mNumWeights; ++weightIndex)
                {
                    unsigned int vertexId = weights[weightIndex].mVertexId;
                    if (vertexId < vertices.size()) setVertexBoneData(vertices[vertexId], boneID, weights[weightIndex].mWeight);
                }
            }
        }

        // learnopengl's Animation::ReadHierarchyData.
        static void readHierarchyData(NodeData& dest, const aiNode* src)
        {
            dest.name = src->mName.data;
            dest.transformation = toGlm(src->mTransformation);
            for (unsigned int i = 0; i < src->mNumChildren; i++)
            {
                NodeData newData;
                readHierarchyData(newData, src->mChildren[i]);
                dest.children.push_back(newData);
            }
        }
    };
}
