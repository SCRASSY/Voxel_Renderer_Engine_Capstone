#version 460 core

// in variables
in vec2 texCoord;
in vec3 fragPos;
flat in uint blockType; // value is flat because we want the block type to NOT be interpolated between pixels
flat in uint isShadowSide;

// out variables
out vec4 FragColor;

// uniform variables
uniform sampler2D uBlocks[4];

void main()
{
    // determines the lowest brightness level for a texture 
    vec4 ambient = vec4(0.7);

    /* uses the block type to get the texture assigned to that index value
     * - 1u is used because the block type of 0 is air & the texture slots start at 0
     * this means that any actual block textures start from index 1 so - 1u corrects this alignment issue
     * allowing 0 to still be air but texture0 to be block type 1 & so on & so forth */
    vec4 color = texture(uBlocks[blockType - 1u], texCoord);

    /* if the pixels are on the shadow side of the voxel then the pixels will be multiplied by the ambient color
     * this will result in the shadow side being darker than the original texture
     */
    vec4 finalColor = isShadowSide == 1u ? color * ambient : color;
    FragColor = finalColor;
}