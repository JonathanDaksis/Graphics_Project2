#version 330 core
out vec4 FragColor;

uniform vec3 color;   // one solid colour for the whole object

void main()
{
    FragColor = vec4(color, 1.0);
}
