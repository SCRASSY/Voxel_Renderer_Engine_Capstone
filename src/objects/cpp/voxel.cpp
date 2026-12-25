//
// Created by cayde on 5/09/2026.
//

#include "../headers/voxel.h"

#include <cstddef>  // offsetof

struct Vertex {
    float   position[3];
    float   normal[3];
    float   uv[2];
    uint8_t face;
};

voxel::voxel(const uint8_t type, glm::vec3 spawnPos) {
    blockType = type;
    position = spawnPos;

    // the actual raw data used to draw an obj to the screen
    Vertex vertices[] = {
        // back (z = -0.5, normal 0,0,-1)
        {{-0.5f, -0.5f, -0.5f}, { 0.0f,  0.0f, -1.0f}, {1.0f, 0.0f}, blockType},
        {{ 0.5f, -0.5f, -0.5f}, { 0.0f,  0.0f, -1.0f}, {0.0f, 0.0f}, blockType},
        {{ 0.5f,  0.5f, -0.5f}, { 0.0f,  0.0f, -1.0f}, {0.0f, 1.0f}, blockType},
        {{-0.5f,  0.5f, -0.5f}, { 0.0f,  0.0f, -1.0f}, {1.0f, 1.0f}, blockType},

        // front (z = 0.5, normal 0,0,1)
        {{-0.5f, -0.5f,  0.5f}, { 0.0f,  0.0f,  1.0f}, {0.0f, 0.0f}, blockType},
        {{ 0.5f, -0.5f,  0.5f}, { 0.0f,  0.0f,  1.0f}, {1.0f, 0.0f}, blockType},
        {{ 0.5f,  0.5f,  0.5f}, { 0.0f,  0.0f,  1.0f}, {1.0f, 1.0f}, blockType},
        {{-0.5f,  0.5f,  0.5f}, { 0.0f,  0.0f,  1.0f}, {0.0f, 1.0f}, blockType},

        // left (x = -0.5, normal -1,0,0)
        {{-0.5f,  0.5f,  0.5f}, {-1.0f,  0.0f,  0.0f}, {1.0f, 1.0f}, blockType},
        {{-0.5f,  0.5f, -0.5f}, {-1.0f,  0.0f,  0.0f}, {0.0f, 1.0f}, blockType},
        {{-0.5f, -0.5f, -0.5f}, {-1.0f,  0.0f,  0.0f}, {0.0f, 0.0f}, blockType},
        {{-0.5f, -0.5f,  0.5f}, {-1.0f,  0.0f,  0.0f}, {1.0f, 0.0f}, blockType},

        // right (x = 0.5, normal 1,0,0)
        {{ 0.5f,  0.5f,  0.5f}, { 1.0f,  0.0f,  0.0f}, {0.0f, 1.0f}, blockType},
        {{ 0.5f,  0.5f, -0.5f}, { 1.0f,  0.0f,  0.0f}, {1.0f, 1.0f}, blockType},
        {{ 0.5f, -0.5f, -0.5f}, { 1.0f,  0.0f,  0.0f}, {1.0f, 0.0f}, blockType},
        {{ 0.5f, -0.5f,  0.5f}, { 1.0f,  0.0f,  0.0f}, {0.0f, 0.0f}, blockType},

        // bottom (y = -0.5, normal 0,-1,0)
        {{-0.5f, -0.5f, -0.5f}, { 0.0f, -1.0f,  0.0f}, {0.0f, 0.0f}, blockType},
        {{ 0.5f, -0.5f, -0.5f}, { 0.0f, -1.0f,  0.0f}, {1.0f, 0.0f}, blockType},
        {{ 0.5f, -0.5f,  0.5f}, { 0.0f, -1.0f,  0.0f}, {1.0f, 1.0f}, blockType},
        {{-0.5f, -0.5f,  0.5f}, { 0.0f, -1.0f,  0.0f}, {0.0f, 1.0f}, blockType},

        // top (y = 0.5, normal 0,1,0)
        {{-0.5f,  0.5f, -0.5f}, { 0.0f,  1.0f,  0.0f}, {0.0f, 1.0f}, blockType},
        {{ 0.5f,  0.5f, -0.5f}, { 0.0f,  1.0f,  0.0f}, {1.0f, 1.0f}, blockType},
        {{ 0.5f,  0.5f,  0.5f}, { 0.0f,  1.0f,  0.0f}, {1.0f, 0.0f}, blockType},
        {{-0.5f,  0.5f,  0.5f}, { 0.0f,  1.0f,  0.0f}, {0.0f, 0.0f}, blockType}
    };

    // counter-clockwise when viewed from outside
    static uint32_t indices[] = {
        // back
        0, 3, 2,    2, 1, 0,
        // front
        4, 5, 6,    6, 7, 4,
        // left
        8, 9, 10,   10, 11, 8,
        // right
        12, 15, 14, 14, 13, 12,
        // bottom
        16, 17, 18, 18, 19, 16,
        // top
        20, 23, 22, 22, 21, 20
    };

    objData = {
        .verticesArr = reinterpret_cast<float*>(vertices),
        .indicesArr = indices,
        .verticesArrSize = sizeof(vertices),
        .indicesArrSize = sizeof(indices),
    };

    create_obj_vao();
}

void voxel::create_obj_vao() {
    // -- VERTEX ARRAY OBJ --
    glGenVertexArrays(1, &objVAO);
    glBindVertexArray(objVAO);

    // -- VERTEX BUFFER OBJ --
    uint32_t VBO;
    glGenBuffers(1, &VBO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, objData.verticesArrSize, objData.verticesArr, GL_STATIC_DRAW);

    // -- ELEMENT ARRAY BUFFER OBJ --
    uint32_t EBO;
    glGenBuffers(1, &EBO);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, objData.indicesArrSize, objData.indicesArr, GL_STATIC_DRAW);

    /* tells OpenGL how each attribute of a vertex should be formatted
     * Vertex = [
     * {attr=0, vec3(pos)},
     * {attr=1, vec3(normal)},
     * {attr=2, vec2(UV coord)},
     * {attr=3, uint(face)}
     * ]
     */
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, position)));
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, normal)));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, uv)));
    glVertexAttribIPointer(3, 1, GL_UNSIGNED_BYTE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, face)));

    // enables the target attribute index
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    glEnableVertexAttribArray(3);

    // unbinds the vao so the previous vao obj does not get modified
    glBindVertexArray(0);
}