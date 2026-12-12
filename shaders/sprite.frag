#version 330 core
// shaders/sprite.frag - on-screen sprites (the view buttons): the image, multiplied by a colour.
in vec2 TexCoords;            // from sprite.vert
out vec4 color;               // the pixel's colour

uniform sampler2D image;      // the label image (or plain white for the border and fill)
uniform vec3 spriteColor;     // colour it is tinted with (set in render/Hud.h)

void main()
{
    color = vec4(spriteColor, 1.0) * texture(image, TexCoords);   // image colour x tint (alpha kept from the image)
}
