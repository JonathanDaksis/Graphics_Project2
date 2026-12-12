#version 330 core
// shaders/lit.vert - the vertex shader for scene objects: model / view / projection.
// model = where the object is (set by each scene's draw), view + projection = the camera
// (set in main.cpp). The lighting is done in lit.frag.
// Vertex layout (same as the Lab 5 cube and Lab 4 mesh.h):
// 0 = position, 1 = normal, 2 = texture coordinates
layout (location = 0) in vec3 aPos;          // vertex position (in the model file)
layout (location = 1) in vec3 aNormal;       // vertex normal (which way the surface faces)
layout (location = 2) in vec2 aTexCoords;     // texture coordinates

out vec3 FragPos;    // where this point is in the world
out vec3 Normal;     // which way the surface faces, in the world
out vec2 TexCoords;  // where to read the texture

uniform mat4 model;        // model matrix: object position, rotation, scale
uniform mat4 view;         // view matrix: the camera
uniform mat4 projection;   // projection matrix: the camera lens (perspective)

void main()
{
    FragPos = vec3(model * vec4(aPos, 1.0));                // vertex into the world
    // Normal matrix: keeps normals perpendicular even when the model is scaled unevenly.
    Normal = mat3(transpose(inverse(model))) * aNormal;
    TexCoords = aTexCoords;                                 // passed on unchanged

    gl_Position = projection * view * vec4(FragPos, 1.0);  // world -> camera -> screen
}
