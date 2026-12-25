//
// Created by cayde on 5/09/2026.
//

#ifndef OPENGL_TUTORIAL_BLOCK_H
#define OPENGL_TUTORIAL_BLOCK_H
#include "object.h"

class voxel : public object {
public:
    voxel(uint8_t type, glm::vec3 spawnPos);

    void create_obj_vao() override;

    uint8_t blockType = 1;
};


#endif //OPENGL_TUTORIAL_BLOCK_H
