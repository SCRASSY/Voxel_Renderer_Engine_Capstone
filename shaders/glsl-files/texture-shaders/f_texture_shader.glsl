#version 460 core

in vec2 texCoord;
in vec3 fragPos;
flat in uint blockType;

out vec4 FragColor;

uniform sampler2D uBlocks[3];

void main()
{
    FragColor = texture(uBlocks[blockType - 1u], texCoord);
}