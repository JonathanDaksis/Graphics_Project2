#version 330 core
// lit.vert with skinning, for the player (learnopengl's "Skeletal Animation" chapter,
// its skeletal_animation vertex shader). Used with lit.frag, so the lights work on her.
// 0 = position, 1 = normal, 2 = texture coordinates, 3 = bone IDs, 4 = bone weights
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoords;
layout (location = 3) in ivec4 boneIds;
layout (location = 4) in vec4 weights;

out vec3 FragPos;
out vec3 Normal;
out vec2 TexCoords;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

const int MAX_BONES = 100;
const int MAX_BONE_INFLUENCE = 4;
uniform mat4 finalBonesMatrices[MAX_BONES];

void main()
{
    // Each bone moves the vertex by its matrix, weighted.
    vec4 totalPosition = vec4(0.0);
    vec3 totalNormal = vec3(0.0);
    for (int i = 0; i < MAX_BONE_INFLUENCE; i++)
    {
        if (boneIds[i] == -1) continue;
        if (boneIds[i] >= MAX_BONES) { totalPosition = vec4(aPos, 1.0); totalNormal = aNormal; break; }
        totalPosition += finalBonesMatrices[boneIds[i]] * vec4(aPos, 1.0) * weights[i];
        totalNormal += mat3(finalBonesMatrices[boneIds[i]]) * aNormal * weights[i];
    }
    if (totalPosition.w == 0.0) { totalPosition = vec4(aPos, 1.0); totalNormal = aNormal; }   // no bones

    FragPos = vec3(model * totalPosition);
    Normal = mat3(transpose(inverse(model))) * totalNormal;
    TexCoords = aTexCoords;
    gl_Position = projection * view * vec4(FragPos, 1.0);
}
