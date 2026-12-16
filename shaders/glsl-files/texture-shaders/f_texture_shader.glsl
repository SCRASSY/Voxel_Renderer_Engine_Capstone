#version 460 core

in vec2 texCoord;
in vec3 fragPos;
flat in uint blockType;

out vec4 FragColor;

uniform sampler2D uDirt;
uniform sampler2D uStone;

void main()
{
    vec4 color = (blockType == 1) ? texture(uDirt, texCoord) : texture(uStone, texCoord);
    FragColor = color;
}