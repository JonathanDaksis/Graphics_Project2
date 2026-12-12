// Lab 4 template file, used as a stand-in until Member C pushes the real Model/Mesh.
// Changes from Lab 4 (marked "Member B:"):
//  - includes our render/Shader.h instead of Lab 4 shader.h
//  - optional diffuseOverride texture for models whose file names no texture
//  - if a texture's saved path is broken (e.g. C:\Users\author\...), it looks for
//    the same file name next to the model, then in a textures/ subfolder
//  - warns about meshes that end up with no diffuse texture
//  - skips specular maps (our shader uses material.specularStrength instead)
#ifndef MODEL_H
#define MODEL_H

#include <glad/glad.h>            // OpenGL functions
#include <glm/glm.hpp>            // vec2, vec3

#include <assimp/Importer.hpp>    // Assimp: reads model files
#include <assimp/scene.h>
#include <assimp/postprocess.h>   // aiProcess_... import options

// stb_image.h is a single-header image loader. Its implementation is compiled once, in
// Member C's src/model/Texture.cpp, so any program using this file links model_loader.
#include "stb_image.h"

#include "mesh.h"
#include "render/Shader.h"   // our Shader class (was Lab 4 shader.h)

#include <string>
#include <vector>
#include <iostream>
#include <cstring>

namespace lab4 {

unsigned int TextureFromFile(const char* path, const std::string& directory);   // declared here, written at the bottom

// Model: runs Assimp on a file (.obj, .fbx, .gltf, .dae, ...), walks the scene's node tree, and turns every piece of geometry it finds into a Mesh.
class Model {
public:
    std::vector<Texture> textures_loaded; // cache: don't load the same file twice
    std::vector<Mesh>    meshes;      // the model's parts
    std::string directory;            // the model's folder (textures are looked for there)

    // Member B: diffuseOverride is a texture file name in the model's folder.
    // When given, every mesh uses it instead of whatever the model file says.
    // If it contains "{material}", each mesh instead gets the file named after its own
    // material, e.g. "Lamp_{material}_Diffuse.png" -> "Lamp_Cable_Diffuse.png".
    // recomputeNormals: ignore the file's normals and rebuild them from the triangles
    // (for models whose normals are broken, e.g. the door).
    Model(const std::string& path, const std::string& diffuseOverride = "", bool recomputeNormals = false)
        : fixNormals(recomputeNormals)
    {
        directory = path.substr(0, path.find_last_of('/'));               // the folder part of the path
        if (diffuseOverride.find("{material}") != std::string::npos)      // a texture per material
        {
            overridePattern = diffuseOverride;
        }
        else if (!diffuseOverride.empty())                                // one texture for the whole model
        {
            overrideTexture.id = TextureFromFile(diffuseOverride.c_str(), directory);
            overrideTexture.type = "texture_diffuse";
            overrideTexture.path = diffuseOverride;
            useOverride = true;
        }
        loadModel(path);                                                  // read the file

        int untextured = 0;                                               // count parts with no texture (warning)
        for (const Mesh& m : meshes)
            if (m.textures.empty()) untextured++;
        if (untextured > 0)
            std::cerr << "WARNING: " << untextured << " of " << meshes.size()
                      << " meshes have NO texture in " << path << std::endl;
    }

    // Draw every part of the model.
    void Draw(Shader& shader)
    {
        for (unsigned int i = 0; i < meshes.size(); i++)
            meshes[i].Draw(shader);
    }

private:
    bool useOverride = false;   // Member B
    bool fixNormals = false;    // Member B
    Texture overrideTexture;    // Member B
    std::string overridePattern;   // Member B: "...{material}..." per-material texture names

    // Member B: rebuilds each vertex normal as the average of the triangles around it.
    // A triangle's normal is the cross product of two of its edges; which way it points
    // depends on the order the file lists the corners in, and files differ. So afterwards,
    // check: on a closed part, normals should point away from its centre. If most point
    // towards it, they were built inside-out and are all flipped.
    static void recomputeNormals(std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices, bool /*mirrored*/)
    {
        for (Vertex& v : vertices) v.Normal = glm::vec3(0.0f);             // start every normal at zero
        for (size_t i = 0; i + 2 < indices.size(); i += 3)                 // each triangle
        {
            Vertex& a = vertices[indices[i]];
            Vertex& b = vertices[indices[i + 1]];
            Vertex& c = vertices[indices[i + 2]];
            glm::vec3 n = glm::cross(b.Position - a.Position, c.Position - a.Position);   // the triangle's normal
            a.Normal += n; b.Normal += n; c.Normal += n;                   // add it to its 3 corners
        }
        glm::vec3 centre(0.0f);                                            // the part's centre
        for (Vertex& v : vertices)
        {
            v.Normal = glm::length(v.Normal) > 0.0f ? glm::normalize(v.Normal) : glm::vec3(0, 1, 0);
            centre += v.Position;
        }
        centre /= (float)vertices.size();

        int outward = 0;                                                   // how many normals point outwards
        for (const Vertex& v : vertices)
            if (glm::dot(v.Normal, v.Position - centre) > 0.0f) outward++;
        if (outward * 2 < (int)vertices.size())                            // most point inwards: flip them all
            for (Vertex& v : vertices) v.Normal = -v.Normal;
    }

    // Member B: some downloaded models have no real texture coordinates (all 0), so every
    // point reads the same texel and the part looks like one flat colour. For those, project
    // the texture onto the part like a box: each vertex uses the two position axes that lie
    // across the face it belongs to (the ones its normal does not point along).
    static void generateUVsIfMissing(std::vector<Vertex>& vertices)
    {
        if (vertices.empty()) return;
        glm::vec2 first = vertices[0].TexCoords;
        for (const Vertex& v : vertices)
            if (v.TexCoords != first) return;   // has real UVs: leave them alone

        glm::vec3 lo(1e30f), hi(-1e30f);                                   // the part's box
        for (const Vertex& v : vertices) { lo = glm::min(lo, v.Position); hi = glm::max(hi, v.Position); }
        glm::vec3 size = hi - lo;
        float longest = glm::max(size.x, glm::max(size.y, size.z));        // its longest side
        if (longest <= 0.0f) return;                                       // flat / empty: nothing to do

        for (Vertex& v : vertices)
        {
            glm::vec3 p = (v.Position - lo) / longest;   // 0..1 across the part's longest side
            glm::vec3 n = glm::abs(v.Normal);            // which axis the normal points along most
            if (n.x >= n.y && n.x >= n.z)      v.TexCoords = glm::vec2(p.z, p.y);   // faces looking along X
            else if (n.y >= n.x && n.y >= n.z) v.TexCoords = glm::vec2(p.x, p.z);   // faces looking up/down
            else                               v.TexCoords = glm::vec2(p.x, p.y);   // faces looking along Z
        }
    }

    // Member B: the texture for one material, using overridePattern (loaded once, then cached).
    Texture materialTexture(const std::string& materialName)
    {
        std::string file = overridePattern;
        file.replace(file.find("{material}"), 10, materialName);   // put the material name into the pattern
        for (const Texture& t : textures_loaded)
            if (t.path == file) return t;                           // already loaded: reuse it
        Texture t;                                                  // load it now
        t.id = TextureFromFile(file.c_str(), directory);
        t.type = "texture_diffuse";
        t.path = file;
        if (t.id != 0) textures_loaded.push_back(t);                // remember it
        return t;
    }

    // Read the model file with Assimp and turn it into meshes.
    void loadModel(const std::string& path)
    {
        Assimp::Importer importer;
        // Triangulate: convert any quads/n-gons to triangles, since that's all
        // our pipeline draws. FlipUVs: most image formats have (0,0) at the
        // top-left, OpenGL expects (0,0) at the bottom-left. GenNormals: makes
        // up normals for models that don't ship any, so lighting doesn't crash.
        const aiScene* scene = importer.ReadFile(path,
            aiProcess_Triangulate | aiProcess_FlipUVs | aiProcess_GenNormals);

        if (!scene || scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE || !scene->mRootNode)   // the file could not be read
        {
            std::cerr << "ERROR::ASSIMP:: " << importer.GetErrorString() << std::endl;
            return;
        }
        directory = path.substr(0, path.find_last_of('/'));

        processNode(scene->mRootNode, scene, aiMatrix4x4());   // start with the identity
    }

    // Assimp stores geometry in a tree of nodes. Each node has its own transform
    // (position/rotation/scale relative to its parent). This flattens the tree:
    // collect every mesh from every node into one list.
    // Member B: Lab 4 ignored the node transforms, which broke many FBX files
    // (parts lying on their side, wrong size, pieces in the wrong place). Now each
    // node's full transform (parent * own) is baked into its vertices.
    void processNode(aiNode* node, const aiScene* scene, const aiMatrix4x4& parentTransform)
    {
        aiMatrix4x4 transform = parentTransform * node->mTransformation;   // this node's place in the model
        for (unsigned int i = 0; i < node->mNumMeshes; i++)                // its meshes
        {
            aiMesh* mesh = scene->mMeshes[node->mMeshes[i]];
            meshes.push_back(processMesh(mesh, scene, transform));
        }
        for (unsigned int i = 0; i < node->mNumChildren; i++)              // then its children
            processNode(node->mChildren[i], scene, transform);
    }

    // Converts one aiMesh (Assimp's format) into our own Vertex/index/Texture
    // vectors, which is what our Mesh class (and our VAO layout) expects.
    Mesh processMesh(aiMesh* mesh, const aiScene* scene, const aiMatrix4x4& transform)
    {
        std::vector<Vertex> vertices;          // the mesh's vertices
        std::vector<unsigned int> indices;     // its triangles
        std::vector<Texture> textures;         // its textures

        // Member B: normals use the inverse-transpose (the "normal matrix"),
        // so they stay perpendicular to the surface after a non-uniform scale.
        aiMatrix3x3 normalMatrix(transform);
        normalMatrix.Inverse().Transpose();

        for (unsigned int i = 0; i < mesh->mNumVertices; i++)   // each vertex
        {
            Vertex vertex;
            aiVector3D p = transform * mesh->mVertices[i];        // position, with the node's transform
            vertex.Position = glm::vec3(p.x, p.y, p.z);

            if (mesh->HasNormals())
            {
                aiVector3D n = normalMatrix * mesh->mNormals[i];   // normal, turned by the normal matrix
                n.Normalize();
                vertex.Normal = glm::vec3(n.x, n.y, n.z);
            }
            else
                vertex.Normal = glm::vec3(0.0f, 1.0f, 0.0f);       // no normal: pointing up

            // Assimp supports up to 8 sets of texture coordinates per vertex;
            // we only ever use the first set (mTextureCoords[0]).
            if (mesh->mTextureCoords[0])
                vertex.TexCoords = glm::vec2(mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y);
            else
                vertex.TexCoords = glm::vec2(0.0f, 0.0f);

            vertices.push_back(vertex);
        }

        // Assimp groups indices into "faces" (each a triangle, after
        // aiProcess_Triangulate); flatten them into one plain index list.
        for (unsigned int i = 0; i < mesh->mNumFaces; i++)
        {
            aiFace face = mesh->mFaces[i];
            for (unsigned int j = 0; j < face.mNumIndices; j++)
                indices.push_back(face.mIndices[j]);
        }

        if (fixNormals)   // Member B
            recomputeNormals(vertices, indices, transform.Determinant() < 0.0f);
        generateUVsIfMissing(vertices);   // Member B

        if (useOverride)   // Member B: one texture for the whole model
        {
            textures.push_back(overrideTexture);
        }
        else if (!overridePattern.empty() && mesh->mMaterialIndex < scene->mNumMaterials)
        {
            // Member B: texture named after this mesh's material
            Texture t = materialTexture(scene->mMaterials[mesh->mMaterialIndex]->GetName().C_Str());
            if (t.id != 0) textures.push_back(t);
        }
        else if (mesh->mMaterialIndex < scene->mNumMaterials)
        {
            aiMaterial* material = scene->mMaterials[mesh->mMaterialIndex];   // the mesh's material
            auto diffuseMaps = loadMaterialTextures(material, aiTextureType_DIFFUSE, "texture_diffuse");   // its colour textures
            // Member B: PBR files (Maya aiStandardSurface, glTF) often store the colour
            // texture as "base colour" instead of "diffuse" (Member C's loader does the same).
            if (diffuseMaps.empty())
                diffuseMaps = loadMaterialTextures(material, aiTextureType_BASE_COLOR, "texture_diffuse");
            textures.insert(textures.end(), diffuseMaps.begin(), diffuseMaps.end());
            // Member B: specular maps skipped, our shader uses material.specularStrength.
        }

        return Mesh(vertices, indices, textures);
    }

    // Load a material's textures of one type (loading each file only once).
    std::vector<Texture> loadMaterialTextures(aiMaterial* mat, aiTextureType type, const std::string& typeName)
    {
        std::vector<Texture> textures;
        for (unsigned int i = 0; i < mat->GetTextureCount(type); i++)   // each texture of this type
        {
            aiString str;
            mat->GetTexture(type, i, &str);                             // its file name

            bool alreadyLoaded = false;                                 // loaded before?
            for (unsigned int j = 0; j < textures_loaded.size(); j++)
            {
                if (std::strcmp(textures_loaded[j].path.c_str(), str.C_Str()) == 0)
                {
                    textures.push_back(textures_loaded[j]);
                    alreadyLoaded = true;
                    break;
                }
            }
            if (!alreadyLoaded)
            {
                Texture texture;
                texture.id = TextureFromFile(str.C_Str(), directory);
                if (texture.id == 0) continue;   // Member B: not found, leave the mesh untextured (it gets a warning)
                texture.type = typeName;
                texture.path = str.C_Str();
                textures.push_back(texture);
                textures_loaded.push_back(texture); // remember it for next time
            }
        }
        return textures;
    }
};

// Loads an image file from disk into a new OpenGL texture and returns its ID.
// Member B: returns 0 if the image can't be found.
inline unsigned int TextureFromFile(const char* path, const std::string& directory)
{
    // Member B: model files often keep the author's own path (C:\Users\them\...),
    // so if the saved path fails, try just the file name next to the model,
    // then in a textures/ subfolder.
    std::string saved(path);                                          // the path saved in the model file
    std::string name = saved.substr(saved.find_last_of("/\\") + 1);   // just the file name
    std::string candidates[] = {                                      // places to try, in order
        directory + '/' + saved,
        directory + '/' + name,
        directory + "/textures/" + name,
    };

    int width, height, nrComponents;                                  // image size and colour channels
    unsigned char* data = nullptr;                                    // the pixels
    std::string filename;
    for (const std::string& c : candidates)
    {
        data = stbi_load(c.c_str(), &width, &height, &nrComponents, 0);   // try to load the image
        if (data) { filename = c; break; }                            // found it
    }

    unsigned int textureID = 0;                                       // 0 = no texture
    if (data)
    {
        glGenTextures(1, &textureID);                                 // create the texture
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);   // rows of 3-byte pixels aren't always 4-byte aligned
        GLenum format = GL_RGB;                                       // colour format from the channel count
        if (nrComponents == 1)      format = GL_RED;
        else if (nrComponents == 3) format = GL_RGB;
        else if (nrComponents == 4) format = GL_RGBA;

        glBindTexture(GL_TEXTURE_2D, textureID);
        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);   // pixels to the GPU
        glGenerateMipmap(GL_TEXTURE_2D);                              // smaller copies for far away

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);    // texture repeats sideways
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);    // and up / down
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);   // smooth when far
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);                 // smooth when close

        stbi_image_free(data);                                        // the CPU copy is no longer needed
    }
    else
    {
        std::cerr << "Texture not found: " << name << " (looked in " << directory
                  << " and its textures/ folder)" << std::endl;
    }

    return textureID;
}
} // namespace lab4
#endif