#version 330 core
// shaders/skinned.vert - the player's vertex shader: moves each vertex with its bones.
// lit.vert with skinning, for the player (learnopengl's "Skeletal Animation" chapter,
// its skeletal_animation vertex shader). Used with lit.frag, so the player is lit like everything else.
// finalBonesMatrices are sent every frame by core/Player.h (draw); they come from anim/Animator.h.

// Vertex inputs: 0 = position, 1 = normal, 2 = texture coordinates, 3 = bone IDs, 4 = bone weights
layout (location = 0) in vec3 aPos;          // vertex position (model file space)
layout (location = 1) in vec3 aNormal;       // vertex normal (for lighting)
layout (location = 2) in vec2 aTexCoords;    // texture coordinates
layout (location = 3) in ivec4 boneIds;      // up to 4 bones that move this vertex (-1 = none)
layout (location = 4) in vec4 weights;       // how much each of those bones moves it

out vec3 FragPos;     // world position, to lit.frag
out vec3 Normal;      // world normal, to lit.frag
out vec2 TexCoords;   // texture coordinates, to lit.frag

uniform mat4 model;        // model matrix: the player's position, facing and size
uniform mat4 view;         // camera
uniform mat4 projection;   // camera lens

const int MAX_BONES = 100;                     // most bones a model may have
const int MAX_BONE_INFLUENCE = 4;              // bones per vertex
uniform mat4 finalBonesMatrices[MAX_BONES];    // each bone's matrix this frame

void main()
{
    // Each bone moves the vertex by its matrix, weighted.
    vec4 totalPosition = vec4(0.0);          // the moved position
    vec3 totalNormal = vec3(0.0);            // the moved normal
    for (int i = 0; i < MAX_BONE_INFLUENCE; i++)   // each of the vertex's bones
    {
        if (boneIds[i] == -1) continue;      // empty slot
        if (boneIds[i] >= MAX_BONES) { totalPosition = vec4(aPos, 1.0); totalNormal = aNormal; break; }   // bad id: don't move it
        totalPosition += finalBonesMatrices[boneIds[i]] * vec4(aPos, 1.0) * weights[i];   // bone matrix x weight
        totalNormal += mat3(finalBonesMatrices[boneIds[i]]) * aNormal * weights[i];       // turn the normal the same way
    }
    if (totalPosition.w == 0.0) { totalPosition = vec4(aPos, 1.0); totalNormal = aNormal; }   // no bones

    FragPos = vec3(model * totalPosition);                    // into the world
    Normal = mat3(transpose(inverse(model))) * totalNormal;   // normal into the world (normal matrix)
    TexCoords = aTexCoords;                                   // pass on unchanged
    gl_Position = projection * view * vec4(FragPos, 1.0);     // onto the screen
}
