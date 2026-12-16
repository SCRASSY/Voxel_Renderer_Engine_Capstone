//
// Created by cayde on 5/11/2026.
//

#ifndef OPENGL_TUTORIAL_TERRAIN_H
#define OPENGL_TUTORIAL_TERRAIN_H
#include <vector>

#include "glad/glad.h"
#include "../headers/chunk.h"

class world {
public:
    GLuint worldVAO = 0;
    GLuint worldVBO = 0;

    int vertexCount = 0;

    /* each index represents a side of a voxel which will be rendered.
     * e.g. 0 = top face, this means all vertices inside the vertex vector at index 0
     * will be all the vertices used to render the top of every voxel in the world.
     */
    std::vector<std::vector<Vertex>> worldFaces = {};

    world();
};


#endif //OPENGL_TUTORIAL_TERRAIN_H
