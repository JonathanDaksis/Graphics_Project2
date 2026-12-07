#version 330 core
// Vertex layout (same as the Lab 5 cube and Lab 4 mesh.h):
// 0 = position, 1 = normal, 2 = texture coordinates
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoords;

uniform mat4 model;       // object space -> world
uniform mat4 view;        // world -> camera
uniform mat4 projection;  // camera -> screen (perspective)

void main()
{
    gl_Position = projection * view * model * vec4(aPos, 1.0);
}
