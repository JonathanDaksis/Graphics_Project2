#version 330 core
// shaders/sprite.vert - on-screen sprites (the view buttons), as in learnopengl's Breakout "Rendering Sprites".
layout (location = 0) in vec4 vertex;   // <vec2 position, vec2 texCoords>

out vec2 TexCoords;        // texture coordinates, to sprite.frag

uniform mat4 model;        // moves and sizes the 1x1 quad into a button (render/Hud.h)
uniform mat4 projection;   // orthographic, in window pixels

void main()
{
    TexCoords = vertex.zw;                                           // the texture coordinates part
    gl_Position = projection * model * vec4(vertex.xy, 0.0, 1.0);    // the position part, onto the screen
}
