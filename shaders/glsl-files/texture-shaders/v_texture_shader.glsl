#version 460 core

// vertex attributes
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTextCoord;
layout (location = 3) in uint aBlockType;

// out variables
out vec3 vertexPos;
out vec2 texCoord;
out vec3 fragPos;
flat out uint blockType; // value is flat because we want the block type to NOT be interpolated between vertices
flat out uint isShadowSide;

// uniform variables
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main()
{
    // sets the position of this vertex by converting it to clip space
    gl_Position = projection * view * model * vec4(aPos, 1.0);

    // passes the UV coords to the fragment shader
    texCoord = aTextCoord;

    // sends this vertex block type to the fragement shader
    blockType = aBlockType;

    // checks if this vertex is apart of any of the voxels side faces, this will be used to determine if a shadow should be used on the current side or not
//    if (aNormal == vec3(1, 0, 0) || aNormal == vec3(-1, 0, 0) || aNormal == vec3(0, 0, 1) || aNormal == vec3(0, 0, -1)) {
//        isShadowSide = 1u;
//    } else {
//        isShadowSide = 0u;
//    }

    isShadowSide = 0u;

    /* calculates the position for the current vertex in view space only,
     * this is then interpolated between all 3 vertices which make up a single triangle
     * and allows the fragment shader to calculate lighting using this interpolated value for each fragment
     * his is essentially giving each fragment a position in view space */
    fragPos = vec3(view * model * vec4(aPos, 1.0));
}