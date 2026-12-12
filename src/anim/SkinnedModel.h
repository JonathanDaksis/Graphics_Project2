#pragma once
// anim/SkinnedModel.h - a model with a skeleton (Member A, for the player).
// Follows learnopengl's "Skeletal Animation" chapter; played by Animator.h.

#include <glad/glad.h>               // OpenGL functions
#include <glm/glm.hpp>               // vec2, vec3, mat4
#include <assimp/Importer.hpp>       // Assimp: reads the model file
#include <assimp/scene.h>
#include <assimp/postprocess.h>      // aiProcess_... import options
#include <iostream>
#include <map>
#include <string>
#include <vector>

#include "render/Shader.h"           // Shader (to draw)
#include "model/Texture.h"           // loadTexture, solidColorTexture

namespace anim
{
    const int MAX_BONE_INFLUENCE = 4;   // bones per vertex
    const int MAX_BONES = 100;          // size of finalBonesMatrices in the shader

    // One vertex of a skinned mesh. Its field order is the vertex layout (see setupMesh).
    struct Vertex
    {
        glm::vec3 Position;                      // attribute 0: position
        glm::vec3 Normal;                        // attribute 1: normal (for lighting)
        glm::vec2 TexCoords;                     // attribute 2: texture coordinates
        int m_BoneIDs[MAX_BONE_INFLUENCE];       // attribute 3: bone indexes which will influence this vertex
        float m_Weights[MAX_BONE_INFLUENCE];     // attribute 4: weights from each bone
    };

    // A bone's id and offset matrix.
    struct BoneInfo
    {
        int id;              // index in finalBoneMatrices
        glm::mat4 offset;    // from model space to the bone's space (the inverse bind pose)
    };

    // A node of the skeleton (learnopengl's AssimpNodeData).
    struct NodeData
    {
        glm::mat4 transformation;          // its matrix relative to its parent
        std::string name;                  // node / bone name
        std::vector<NodeData> children;    // child nodes
    };

    // learnopengl's AssimpGLMHelpers::ConvertMatrixToGLMFormat (Assimp is row-major, glm column-major).
    inline glm::mat4 toGlm(const aiMatrix4x4& from)
    {
        glm::mat4 to;
        to[0][0] = from.a1; to[1][0] = from.a2; to[2][0] = from.a3; to[3][0] = from.a4;   // row a
        to[0][1] = from.b1; to[1][1] = from.b2; to[2][1] = from.b3; to[3][1] = from.b4;   // row b
        to[0][2] = from.c1; to[1][2] = from.c2; to[2][2] = from.c3; to[3][2] = from.c4;   // row c
        to[0][3] = from.d1; to[1][3] = from.d2; to[2][3] = from.d3; to[3][3] = from.d4;   // row d
        return to;
    }

    // ---- SKINNED MESH ----
    // One drawable part of the model, with its vertices, indices and texture.
    class Mesh
    {
    public:
        std::vector<Vertex> vertices;          // the vertices
        std::vector<unsigned int> indices;     // which vertices make each triangle
        unsigned int texture = 0;   // diffuse (colour) texture id

        Mesh(std::vector<Vertex> v, std::vector<unsigned int> i, unsigned int tex)
            : vertices(std::move(v)), indices(std::move(i)), texture(tex) { setupMesh(); }

        // Draw this part with its texture.
        void Draw(const Shader& shader) const
        {
            glActiveTexture(GL_TEXTURE0);                                               // texture unit 0
            shader.setInt("material.texture_diffuse1", 0);                              // the shader reads unit 0
            glBindTexture(GL_TEXTURE_2D, texture);                                      // this part's texture
            glBindVertexArray(VAO);                                                     // this part's vertices
            glDrawElements(GL_TRIANGLES, (GLsizei)indices.size(), GL_UNSIGNED_INT, 0);  // draw its triangles
            glBindVertexArray(0);
        }

    private:
        unsigned int VAO = 0, VBO = 0, EBO = 0;   // vertex array, vertex buffer, index buffer

        // As learnopengl's Mesh::setupMesh, with the bone IDs (ints: glVertexAttribIPointer)
        // and weights after position, normal and texture coordinates.
        void setupMesh()
        {
            glGenVertexArrays(1, &VAO);                                  // create the buffers
            glGenBuffers(1, &VBO);
            glGenBuffers(1, &EBO);
            glBindVertexArray(VAO);
            glBindBuffer(GL_ARRAY_BUFFER, VBO);
            glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);                // vertices to the GPU
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);   // indices to the GPU
            glEnableVertexAttribArray(0);                                // 0: position (3 floats)
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
            glEnableVertexAttribArray(1);                                // 1: normal (3 floats)
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Normal));
            glEnableVertexAttribArray(2);                                // 2: texture coordinates (2 floats)
            glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, TexCoords));
            glEnableVertexAttribArray(3);                                // 3: bone ids (4 ints)
            glVertexAttribIPointer(3, 4, GL_INT, sizeof(Vertex), (void*)offsetof(Vertex, m_BoneIDs));
            glEnableVertexAttribArray(4);                                // 4: bone weights (4 floats)
            glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, m_Weights));
            glBindVertexArray(0);
        }
    };

    // ---- SKINNED MODEL ----
    class SkinnedModel
    {
    public:
        std::vector<Mesh> meshes;                       // the model's parts
        std::map<std::string, BoneInfo> boneInfoMap;    // bone name -> id and offset
        int boneCounter = 0;                            // number of bones so far
        NodeData root;   // the skeleton

        // textureFor: material name -> image file next to the model, for files that do not
        // name their textures.
        explicit SkinnedModel(const std::string& path, std::map<std::string, std::string> textureFor = {})
            : textureFor(std::move(textureFor))
        {
            Assimp::Importer importer;
            // Read the file: triangles only, smooth normals, flip textures for OpenGL, at most 4 bones per vertex.
            const aiScene* scene = importer.ReadFile(path, aiProcess_Triangulate | aiProcess_GenSmoothNormals | aiProcess_FlipUVs | aiProcess_LimitBoneWeights);
            if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode)   // the file could not be read
            {
                std::cout << "ERROR::ASSIMP:: " << importer.GetErrorString() << std::endl;
                return;
            }
            directory = path.substr(0, path.find_last_of('/'));         // the model's folder (textures are there)
            processNode(scene->mRootNode, scene, glm::mat4(1.0f));       // load every mesh, starting at the root
            readHierarchyData(root, scene->mRootNode);                    // copy the skeleton
            std::cout << "  skinned model: " << meshes.size() << " meshes, " << boneCounter << " bones" << std::endl;
        }

        // Draw every part of the model.
        void Draw(const Shader& shader) const { for (const Mesh& m : meshes) m.Draw(shader); }

    private:
        std::string directory;                           // the model's folder
        std::map<std::string, std::string> textureFor;   // material name -> texture file

        // Load a node's meshes, then its children's. `global`: the node's place in the model (parent's global * its own).
        void processNode(aiNode* node, const aiScene* scene, glm::mat4 parentGlobal)
        {
            glm::mat4 global = parentGlobal * toGlm(node->mTransformation);   // this node in model space
            for (unsigned int i = 0; i < node->mNumMeshes; i++)                // its meshes
                meshes.push_back(processMesh(scene->mMeshes[node->mMeshes[i]], scene, node->mName.C_Str(), global));
            for (unsigned int i = 0; i < node->mNumChildren; i++)              // its children
                processNode(node->mChildren[i], scene, global);
        }

        // A new vertex: no bones yet (id -1, weight 0).
        static void setVertexBoneDataToDefault(Vertex& vertex)
        {
            for (int i = 0; i < MAX_BONE_INFLUENCE; i++) { vertex.m_BoneIDs[i] = -1; vertex.m_Weights[i] = 0.0f; }
        }

        // Add a bone and its weight to the vertex's first free slot.
        static void setVertexBoneData(Vertex& vertex, int boneID, float weight)
        {
            for (int i = 0; i < MAX_BONE_INFLUENCE; ++i)
                if (vertex.m_BoneIDs[i] < 0) { vertex.m_Weights[i] = weight; vertex.m_BoneIDs[i] = boneID; break; }
        }

        // Turn one Assimp mesh into our Mesh: vertices, triangles, texture, bones.
        Mesh processMesh(aiMesh* mesh, const aiScene* scene, const std::string& nodeName, const glm::mat4& meshGlobal)
        {
            std::vector<Vertex> vertices;
            std::vector<unsigned int> indices;
            for (unsigned int i = 0; i < mesh->mNumVertices; i++)                // each vertex
            {
                Vertex vertex;
                setVertexBoneDataToDefault(vertex);
                vertex.Position = glm::vec3(mesh->mVertices[i].x, mesh->mVertices[i].y, mesh->mVertices[i].z);   // position
                vertex.Normal = mesh->HasNormals() ? glm::vec3(mesh->mNormals[i].x, mesh->mNormals[i].y, mesh->mNormals[i].z) : glm::vec3(0, 1, 0);   // normal (up if none)
                vertex.TexCoords = mesh->mTextureCoords[0] ? glm::vec2(mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y) : glm::vec2(0.0f);   // texture coordinates
                vertices.push_back(vertex);
            }
            for (unsigned int i = 0; i < mesh->mNumFaces; i++)                   // each triangle
                for (unsigned int j = 0; j < mesh->mFaces[i].mNumIndices; j++)
                    indices.push_back(mesh->mFaces[i].mIndices[j]);              // its 3 vertex indices

            // The diffuse texture: its file, next to the model.
            unsigned int tex = 0;
            aiMaterial* material = scene->mMaterials[mesh->mMaterialIndex];      // the mesh's material
            aiString file;
            auto given = textureFor.find(material->GetName().C_Str());           // a texture given by material name?
            if (material->GetTexture(aiTextureType_DIFFUSE, 0, &file) == AI_SUCCESS)   // 1. the file names a texture
                tex = loadTexture(directory + "/" + file.C_Str());
            else if (given != textureFor.end())                                  // 2. one given in Player::load
                tex = loadTexture(directory + "/" + given->second);
            else                                                                 // 3. neither: the material's plain colour
            {
                aiColor3D colour(0.8f, 0.8f, 0.8f);                              // light grey if it has no colour
                material->Get(AI_MATKEY_COLOR_DIFFUSE, colour);
                tex = solidColorTexture(glm::vec3(colour.r, colour.g, colour.b));
            }

            if (mesh->mNumBones > 0) extractBoneWeightForVertices(vertices, mesh, meshGlobal);   // bones from the file
            else nodeAsBone(vertices, nodeName);                                                  // no bones: its node is its bone
            return Mesh(vertices, indices, tex);
        }

        // A mesh without bones: its vertices are in its node's space, so the node is its bone
        // (offset = identity) with all the weight.
        void nodeAsBone(std::vector<Vertex>& vertices, const std::string& nodeName)
        {
            if (boneInfoMap.find(nodeName) == boneInfoMap.end())                 // not a bone yet: make it one
                boneInfoMap[nodeName] = BoneInfo{ boneCounter++, glm::mat4(1.0f) };
            int id = boneInfoMap[nodeName].id;
            for (Vertex& v : vertices) setVertexBoneData(v, id, 1.0f);           // every vertex follows it fully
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
            glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(meshGlobal)));   // for turning normals correctly
            for (Vertex& v : vertices)                                                   // move the mesh into model space
            {
                v.Position = glm::vec3(meshGlobal * glm::vec4(v.Position, 1.0f));
                v.Normal = glm::normalize(normalMatrix * v.Normal);
            }
            glm::mat4 fromModel = glm::inverse(meshGlobal);                              // model space -> the mesh's own space
            for (unsigned int boneIndex = 0; boneIndex < mesh->mNumBones; ++boneIndex)   // each bone of this mesh
            {
                int boneID = -1;
                std::string boneName = mesh->mBones[boneIndex]->mName.C_Str();
                if (boneInfoMap.find(boneName) == boneInfoMap.end())                     // a new bone
                {
                    BoneInfo newBoneInfo;
                    newBoneInfo.id = boneCounter;                                        // the next id
                    newBoneInfo.offset = toGlm(mesh->mBones[boneIndex]->mOffsetMatrix) * fromModel;   // its offset, from model space
                    boneInfoMap[boneName] = newBoneInfo;
                    boneID = boneCounter;
                    boneCounter++;
                }
                else boneID = boneInfoMap[boneName].id;                                  // a bone seen before: same id

                aiVertexWeight* weights = mesh->mBones[boneIndex]->mWeights;             // the vertices this bone moves
                for (unsigned int weightIndex = 0; weightIndex < mesh->mBones[boneIndex]->mNumWeights; ++weightIndex)
                {
                    unsigned int vertexId = weights[weightIndex].mVertexId;
                    if (vertexId < vertices.size()) setVertexBoneData(vertices[vertexId], boneID, weights[weightIndex].mWeight);   // add bone + weight
                }
            }
        }

        // learnopengl's Animation::ReadHierarchyData: copy the node tree.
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
