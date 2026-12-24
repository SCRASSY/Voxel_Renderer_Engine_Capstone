#include <iostream>
#include <print>
#include <ranges>
#include <thread>
#include <cmath>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "../shaders/headers/Shader.h"
#include "../dependencies/texture-loader/stb_image.h"
#include "../dependencies/header_only_files/PerlinNoise.hpp"
#include "objects/headers/voxel.h"
#include "objects/headers/camera.h"
#include "objects/headers/chunk.h"
#include <tracy/Tracy.hpp>

#include "objects/headers/world.h"

constexpr int WINDOW_WIDTH = 2000;
constexpr int WINDOW_HEIGHT = 1200;

static GLFWwindow* window = nullptr;
static Shader* engineShaderProgram = nullptr;

static int textureAtlasWidth = 0;
static int textureAtlasHeight = 0;

static float lastMouseX = WINDOW_WIDTH / 2;
static float lastMouseY = WINDOW_HEIGHT / 2;

static float deltaTime = 0.0f; // Time between current frame and last frame
static float lastFrame = 0.0f; // Time of last frame

static bool isFirstMouseCall = true;

static camera *playerCamObj = nullptr;

// key holds the index position of the chunk in the world, the value is the actual chunk
static std::vector<std::pair<glm::ivec2, Chunk>> worldChunks = {};

static std::vector<voxel> voxels = {};

static TextureAtlasData gameGlobalTextureAtlasData = {};

static bool bChunking = true;
static bool bIsCursorLocked = true;
static bool bPolygonMode = false;
static bool bGreedyMeshing = true;

// this is the entire world terrain data inside a single object
static world worldTerrain = {};

// the world size in chunks (e.g. 8 means 8 chunks in the x axis & 8 in the z axis or 8x8 = 64 chunks)
static int terrainRadius = 20;

// FUNC DECLARATIONS
static void setup_glfw();
static void update_inputs();
static void update_render();
static void framebuffer_size_callback(GLFWwindow *window, int width, int height);
static void process_input();
static void link_callback_functions();
static bool create_engine_window();
static Chunk generate_chunk_data(glm::vec3 chunkPos);
static void generate_terrain_data(std::vector<std::pair<glm::ivec2, Chunk>> &chunksList);
static void generate_terrain_data_DEPRECATED(std::vector<std::pair<glm::ivec2, Chunk>> &chunksList);

// this will be used later
static void generate_perlin_noise_world_map();

void mouse_callback(GLFWwindow *window, double xpos, double ypos);
void scroll_callback(GLFWwindow *window, double xoffset, double yoffset);

static GLuint load_texture(const TextureData2D &textureData);

static void toggle_mouse_lock_callback(GLFWwindow *win, int key, int /*scancode*/, int action, int /*mods*/);
static void toggle_polygon_mode_callback(GLFWwindow *win, int key, int /*scancode*/, int action, int /*mods*/);

int main() {
    setup_glfw();

    // creates the engine window used to render OpenGL results
    if (!create_engine_window()) return -1;

    /* this will use GLAD to get function ptrs to all of OpenGL's functions in the GPU's driver
     * this allows the program to use OpenGL functions as if they were statically-linked (normal C/C++ library) functions
     */
    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress))) {
        std::cout << "Failed to init GLAD.\n";
        return -1;
    }

    // prints a list of details of the graphics processor being used by OpenGL to render the scene
    std::cout << "Vendor:   " << glGetString(GL_VENDOR)   << "\n";
    std::cout << "Renderer: " << glGetString(GL_RENDERER) << "\n";
    std::cout << "Version:  " << glGetString(GL_VERSION)  << "\n";

    /* this will tell OpenGL how much of the current context window can be used to render
     * [set to be the whole window]
     */
    glViewport(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT);

    link_callback_functions();

    // creates a new shader program that will be used to manage the current shaders & program in use
    engineShaderProgram = new Shader();
    engineShaderProgram->change_shader_program("TextureProgram");

    // set fps to uncapped
    glfwSwapInterval(0);

    // this culls all faces of thw worlds voxels which are opposite to the front faces
    // (e.g. a single voxel will render as normal however, if you move inside the voxel all the faces inside will be invisible)
    glEnable(GL_CULL_FACE);

    // creates a player camera object
    CameraWindowData cwd {
        .WINDOW_WIDTH = WINDOW_WIDTH,
        .WINDOW_HEIGHT = WINDOW_HEIGHT
    };
    playerCamObj = new camera(cwd);
    playerCamObj->cameraPos = glm::vec3(0.0f, 2.0f, 0.0f);

    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);

    engineShaderProgram->use(); // use the current shader program
    engineShaderProgram->set_int("texture1", 0);

    // get both the dirt & stone textures file path locations
    constexpr TextureData2D dirtTextureData = {
        .filePath = PROJECT_ROOT "/textures/dirt.png",
        .textureSlot = GL_TEXTURE0,
    };
    constexpr TextureData2D stoneTextureData = {
        .filePath = PROJECT_ROOT "/textures/stone.png",
        .textureSlot = GL_TEXTURE1,
    };
    constexpr TextureData2D grassTextureData = {
        .filePath = PROJECT_ROOT "/textures/grass.png",
        .textureSlot = GL_TEXTURE2,
    };
    constexpr TextureData2D sandTextureData = {
        .filePath = PROJECT_ROOT "/textures/sand.png",
        .textureSlot = GL_TEXTURE3,
    };

    // loads the dirt & stone texture objects from the target texture file path
    GLuint dirtTextureID = load_texture(dirtTextureData);
    GLuint stoneTextureID = load_texture(stoneTextureData);
    GLuint grassTextureID = load_texture(grassTextureData);
    GLuint sandTextureID = load_texture(sandTextureData);

    // sets the uniform array of 2D sampler arrays in the fragment shader
    const GLint units[4] = {0, 1, 2, 3};
    const GLint samplerArrayLoc = glGetUniformLocation(engineShaderProgram->m_currentShaderProgramID, "uBlocks");
    glUniform1iv(samplerArrayLoc, 4, units);

    // binds the textures to specific slots
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, dirtTextureID);

    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, stoneTextureID);

    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, grassTextureID);

    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, sandTextureID);

    /* enables the ability for the GPU to test which pixels are meant to be in front of others
     * this allows every 3D model to be drawn correctly rather than triangles being drawn in any order
     * which will result in the 3D model looking very wrong or inverted
     */
    glEnable(GL_DEPTH_TEST);

    // sets the global texture atlas data to be the newly loaded game texture atlas
    gameGlobalTextureAtlasData = {
        .textureAtlasWidth = textureAtlasWidth,
        .textureAtlasHeight = textureAtlasHeight
    };

    // -- UNOPTIMIZED VOXEL RENDERING TEST
    const auto chunkSpawnPos = glm::vec3(-10.0f);
    const int chunkSize = 16;

    // creates a chunk of voxels the unoptimized way by just creating 4,096 separate voxels instead of 1 chunk which equates to 512 draw calls compared to 1
    for (int x = 0; x < chunkSize; ++x) {
        for (int y = 0; y < chunkSize; ++y) {
            for (int z = 0; z < chunkSize; ++z) {
                // this is the list of blocks currently in the scene
                voxel currentVoxel(BlockType::DIRT, gameGlobalTextureAtlasData, chunkSpawnPos + glm::vec3(x, y, z));

                currentVoxel.scale = glm::vec3(1.0f, 1.0f, 1.0f);
                currentVoxel.material = {
                    .ambient = 0.2f,
                    .diffuse = 1.0f,
                    .specular = 0.5f,
                    .shininess = 2.0f
                };

                voxels.push_back(currentVoxel);
            }
        }
    }

    // initializes the world data
    glGenVertexArrays(1, &worldTerrain.worldVAO);
    glGenBuffers(1, &worldTerrain.worldVBO);
    worldTerrain.worldFaces.resize(6);

    // -- GENERATE THE WORLD/TERRAIN DATA --
    for (int x = -terrainRadius / 2; x < terrainRadius / 2; ++x) {
        for (int z = -terrainRadius / 2; z < terrainRadius / 2; ++z) {

            const auto worldOrigin = glm::vec3(0.0f, -CHUNK_SIZE_Y / 2, 0.0f);
            const auto newChunkPos = worldOrigin + glm::vec3(CHUNK_SIZE_X * x, 0.0f, CHUNK_SIZE_Z * z);

            // generates a new game chunk & adds it to the game worlds chunk list
            const std::pair chunkPair = {glm::vec2(x + terrainRadius, z + terrainRadius), generate_chunk_data(newChunkPos)};
            worldChunks.emplace_back(chunkPair);
        }
    }

    // -- BUILD THE WORLD/TERRAIN VERTICES/FACES --

    if (bGreedyMeshing) {
        generate_terrain_data(worldChunks);
    }
    else {
        generate_terrain_data_DEPRECATED(worldChunks);
    }

    double fpsTimer = 0.0;
    int fpsFrames = 0;
    float averageFps = 0.0f;

    // main render loop
    while (!glfwWindowShouldClose(window)) {
        const float currentFrame = glfwGetTime();
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        update_inputs();
        update_render();

        // used to send the current fps to the tracy profiler
        FrameMark;

        fpsFrames++;
        fpsTimer += deltaTime;
        if (fpsTimer >= 0.5) {
            averageFps = static_cast<float>(fpsFrames / fpsTimer);
            TracyPlot("Avg FPS", averageFps);

            const std::string title = "Scrassy's Voxel Renderer | " + std::to_string(static_cast<int>(averageFps)) + " FPS";
            glfwSetWindowTitle(window, title.c_str());

            fpsTimer = 0.0;
            fpsFrames = 0;
        }
    }

    glfwTerminate();
    return 0;
}

// FUNC DEFINITIONS
void setup_glfw() {
    glfwInit();

    // sets the open gl version & profile (core is the modern standard for open gl)
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
}
void update_inputs() {
    // input
    process_input();

    // check for input before the next frame
    glfwPollEvents();
}
void update_render() {
    glClearColor(0.4706f, 0.7f, 1.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glClear(GL_DEPTH_BUFFER_BIT);

    // -- CAMERA --
    playerCamObj->update_cam_view();
    playerCamObj->update_cam_projection();

    if (!bChunking) {
        // -- RENDER VOXELS --
        for (auto &i : voxels) {
            voxel *currentVoxel = &i;

            // sets the current cameras location uniform in the current fragment shader
            engineShaderProgram->set_vec3("viewPos", playerCamObj->cameraPos);

            glm::mat4 _model(1.0f);
            _model = glm::translate(_model, currentVoxel->position);//glm::vec3(newPosX, newPosY, newPosZ));
            _model = glm::scale(_model, currentVoxel->scale);

            // sets the current engines shader uniforms
            engineShaderProgram->set_mat4("model", _model);
            engineShaderProgram->set_mat4("view", playerCamObj->cameraView);
            engineShaderProgram->set_mat4("projection", playerCamObj->cameraProjection);
            engineShaderProgram->set_float("material.ambient", currentVoxel->material.ambient);
            engineShaderProgram->set_float("material.diffuse", currentVoxel->material.diffuse);
            engineShaderProgram->set_float("material.specular", currentVoxel->material.specular);
            engineShaderProgram->set_float("material.shininess", currentVoxel->material.shininess);

            // draws this object
            currentVoxel->draw_obj();
        }
    }

    if (bChunking) {
        // -- RENDER CHUNK --

        auto model = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f));

        // sets the current engines shader uniforms
        engineShaderProgram->set_vec3("viewPos", playerCamObj->cameraPos);
        engineShaderProgram->set_mat4("model", model);
        engineShaderProgram->set_mat4("view", playerCamObj->cameraView);
        engineShaderProgram->set_mat4("projection", playerCamObj->cameraProjection);

        glBindVertexArray(worldTerrain.worldVAO);
        glDrawArrays(GL_TRIANGLES, 0, worldTerrain.vertexCount);
    }

    // finally swap the buffers to show the new final render
    glfwSwapBuffers(window);

    // resets the current bound VAO to null
    glBindVertexArray(0);
}
void framebuffer_size_callback(GLFWwindow */*_window*/, int width, int height) {
    glViewport(0, 0, width, height);
}
void process_input() {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, true);
    }

    // -- CAMERA --
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) {
        playerCamObj->move_cam(MovementDirection::FORWARD, deltaTime);
    }
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) {
        playerCamObj->move_cam(MovementDirection::BACKWARD, deltaTime);
    }
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) {
        playerCamObj->move_cam(MovementDirection::LEFT, deltaTime);
    }
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) {
        playerCamObj->move_cam(MovementDirection::RIGHT, deltaTime);
    }
    if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS) {
        playerCamObj->move_cam(MovementDirection::UP, deltaTime);
    }
    if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) {
        playerCamObj->move_cam(MovementDirection::DOWN, deltaTime);
    }
}
void link_callback_functions() {
    // updates OpenGL's available render screen space when the window is resized
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);

    // set the key callback so the user can press TAB to lock or unlock there mouse cursor
    glfwSetKeyCallback(window, toggle_mouse_lock_callback);

    glfwSetKeyCallback(window, toggle_polygon_mode_callback);

}
bool create_engine_window() {
    // creates the program window & checks if it was created successfully, otherwise terminate the program
    window = glfwCreateWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "Scrassy's Voxel Renderer", nullptr, nullptr);
    if (!window) {
        std::cout << "Failed to create GLFW window.\n";
        glfwTerminate();
        return false;
    }

    // tells OpenGl which window to render its output in
    glfwMakeContextCurrent(window);

    return true;
}
// ---------------------------------------------------------------------------------
// Helpers (put these above generate_terrain_data, in the same file)
// ---------------------------------------------------------------------------------

// the mask is a square big enough for the biggest chunk dimension, so the same mask
// type works for every face direction (a side face slice is X*Y or Z*Y, not X*Z)
constexpr int MAX_CHUNK_DIM = std::max({CHUNK_SIZE_X, CHUNK_SIZE_Y, CHUNK_SIZE_Z});
using LayerMask = uint8_t[MAX_CHUNK_DIM][MAX_CHUNK_DIM];

// one merged rectangle inside a mask. Only a start + size is stored because
// point2 / point3 were never needed, they can always be worked out from these.
struct GreedyRect {
    int row = 0; // start row
    int col = 0; // start column
    int height = 0; // number of rows it covers
    int width = 0; // number of columns it covers
    uint8_t blockType = 0;
};

// merges a mask into rectangles. The merging code only sees rows & columns,
// so it works the same for every face direction.
static std::vector<GreedyRect> greedy_merge_mask(LayerMask &mask, const int rowCount, const int colCount) {
    std::vector<GreedyRect> rects;

    // every cell is either 0 (nothing / already merged) or the start of a new rectangle
    for (int row = 0; row < rowCount; ++row) {
        for (int col = 0; col < colCount; ++col) {

            const uint8_t blockType = mask[row][col];
            if (blockType == 0) continue;

            // width: walk along the columns while the block type matches
            int width = 1;
            while (col + width < colCount && mask[row][col + width] == blockType) ++width;

            // height: walk down the rows, each new row must match the WHOLE width segment
            int height = 1;
            bool bSameNextRow = true;
            while (row + height < rowCount && bSameNextRow) {
                for (int c = col; c < col + width; ++c) {
                    if (mask[row + height][c] != blockType) {
                        bSameNextRow = false;
                        break;
                    }
                }
                if (bSameNextRow) ++height;
            }

            // zero the rectangle so it can't be merged again
            for (int r = row; r < row + height; ++r)
                for (int c = col; c < col + width; ++c)
                    mask[r][c] = 0;

            rects.push_back({row, col, height, width, blockType});
        }
    }

    return rects;
}

void generate_terrain_data(std::vector<std::pair<glm::ivec2, Chunk>> &chunksList) {
    // holds a list of data for each instanced face
    struct faceInstancedData {
        glm::vec3 translation;
        glm::vec3 rotation;
    };
    std::vector<faceInstancedData> instancedFaceTranslations;

    const int dims[3] = {CHUNK_SIZE_X, CHUNK_SIZE_Y, CHUNK_SIZE_Z};

    // loops through every chunk in the worlds chunk list
    for (auto &chunkData: chunksList) {
        auto chunkIndex = chunkData.first;
        auto &chunkObj = chunkData.second;

        // checks if the voxel at (nx, ny, nz) is solid, even if that position is in a neighbouring chunk.
        // this replaces the separate x and z neighbour chunk blocks, one lookup covers both.
        auto neighbour_is_solid = [&](const int nx, const int ny, const int nz) -> bool {
            // above or below the world counts as air
            if (ny < 0 || ny >= CHUNK_SIZE_Y) return false;

            // inside this chunk
            if (nx >= 0 && nx < CHUNK_SIZE_X && nz >= 0 && nz < CHUNK_SIZE_Z)
                return chunkObj.is_solid(nx, ny, nz);

            // outside this chunk, find which neighbouring chunk it falls in
            const glm::ivec2 offset(nx < 0 ? -1 : (nx >= CHUNK_SIZE_X ? 1 : 0),
                                    nz < 0 ? -1 : (nz >= CHUNK_SIZE_Z ? 1 : 0));
            const auto target = chunkIndex + offset;

            auto it = std::ranges::find_if(chunksList, [&](const auto &p) {
                return p.first == target;
            });

            // no chunk loaded there, so treat it as air (the face is kept, same as before)
            if (it == chunksList.end()) return false;

            // wraps -1 -> CHUNK_SIZE - 1 and CHUNK_SIZE -> 0
            return it->second.is_solid((nx + CHUNK_SIZE_X) % CHUNK_SIZE_X, ny, (nz + CHUNK_SIZE_Z) % CHUNK_SIZE_Z);
        };

        /* INDEX 0 = TOP FACE
         * INDEX 1 = BOTTOM FACE
         * INDEX 2 = RIGHT FACE
         * INDEX 3 = LEFT FACE
         * INDEX 4 = FRONT FACE
         * INDEX 5 = BACK FACE
         */
        for (int f = 0; f < std::size(chunkObj.FACES); ++f) {
            const FaceData &face = chunkObj.FACES[f];

            // -- WORK OUT THE AXES FOR THIS FACE --
            // axis = the axis the face points along (0 = x, 1 = y, 2 = z). A slice is a layer along this axis.
            // rowAxis / colAxis = the other two axes, which become the rows & columns of the mask.
            // for the top face this gives axis = y, rows = x, columns = z, exactly what you had.
            const int axis = face.neighbour[0] != 0 ? 0 : (face.neighbour[1] != 0 ? 1 : 2);
            const int rowAxis = (axis == 0) ? 1 : 0;
            const int colAxis = (axis == 2) ? 1 : 2;

            // which of the two mask axes does the texture's U (and V) run along?
            // found by seeing which axis' corner values line up with the uv values (flipped or not),
            // so no per-face lookup table is needed.
            auto find_uv_axis = [&](const int uvComponent) {
                for (const int a: {rowAxis, colAxis}) {
                    int same = 0;

                    for (int i = 0; i < 4; ++i) {
                        same += static_cast<float>(face.corners[i][a]) == static_cast<float>(face.uvs[i][uvComponent]);
                    }

                    if (same == 0 || same == 4) return a;
                }

                return rowAxis; // fallback
            };

            const int uAxis = find_uv_axis(0);
            const int vAxis = find_uv_axis(1);

            // loops through every layer along this faces axis
            for (int slice = 0; slice < dims[axis]; ++slice) {

                // -- BUILD THE MASK --
                // a cell holds the block type only if this face of that voxel is actually visible
                LayerMask layerMask = {};

                for (int row = 0; row < dims[rowAxis]; ++row) {
                    for (int col = 0; col < dims[colAxis]; ++col) {

                        // turns (slice, row, col) back into a voxel x, y, z
                        int pos[3];
                        pos[axis] = slice;
                        pos[rowAxis] = row;
                        pos[colAxis] = col;

                        // air is never rendered
                        if (!chunkObj.is_solid(pos[0], pos[1], pos[2])) continue;

                        // skip if the voxel this face points at is solid, since the face can't be seen
                        if (neighbour_is_solid(pos[0] + face.neighbour[0],
                                               pos[1] + face.neighbour[1],
                                               pos[2] + face.neighbour[2]))
                            continue;

                        layerMask[row][col] = chunkObj.voxels[pos[0]][pos[1]][pos[2]];
                    }
                }

                // -- MERGE THE MASK --
                const std::vector<GreedyRect> rects = greedy_merge_mask(layerMask, dims[rowAxis], dims[colAxis]);

                // -- TURN EACH RECTANGLE INTO ONE QUAD --
                for (const auto &rect: rects) {

                    // size of the rectangle along each axis, used to repeat the texture
                    auto size_along = [&](const int a) {
                        return static_cast<float>(a == rowAxis ? rect.height : rect.width);
                    };

                    // the order to draw the face
                    const int order[6] = {0, 1, 2, 0, 2, 3};
                    for (int i: order) {

                        float p[3];
                        p[axis] = static_cast<float>(slice) + face.corners[i][axis];
                        p[rowAxis] = static_cast<float>(rect.row) + face.corners[i][rowAxis] * rect.height;
                        p[colAxis] = static_cast<float>(rect.col) + face.corners[i][colAxis] * rect.width;

                        // each block now has its own texture, so there is no atlas tile to look up or normalise.
                        // uvs just go from 0 to the rectangle size, so a 4x3 rectangle repeats the texture 4x3 times.
                        // this needs GL_REPEAT wrapping on the texture (you already set that), and it removes the atlas bleeding.
                        const float U = face.uvs[i][0] * size_along(uAxis);
                        const float V = face.uvs[i][1] * size_along(vAxis);

                        Vertex vertexToAdd = {
                            .x = chunkObj.worldPos.x + p[0],
                            .y = chunkObj.worldPos.y + p[1],
                            .z = chunkObj.worldPos.z + p[2],

                            .nx = static_cast<float>(face.neighbour[0]),
                            .ny = static_cast<float>(face.neighbour[1]),
                            .nz = static_cast<float>(face.neighbour[2]),

                            .u = U,
                            .v = V,

                            .blockType = rect.blockType
                        };

                        worldTerrain.worldFaces[f].push_back(vertexToAdd);
                        worldTerrain.vertexCount++;
                    }
                }
            }
        }
    }

    // -- CALCULATE HOW TO PUT ALL VERTICES INTO THE WORLD --
    glBindVertexArray(worldTerrain.worldVAO);
    glBindBuffer(GL_ARRAY_BUFFER, worldTerrain.worldVBO);

    // stores all the worlds vertices into a local vector
    std::vector<Vertex> vertices;

    // gets the list of vertices for each list of voxel sides & adds it to the local world vertices list
    for (auto &currentFaces: worldTerrain.worldFaces) {
        for (const auto &current_vertex: currentFaces) {
            vertices.push_back(current_vertex);
        }
    }

    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex)), vertices.data(), GL_STATIC_DRAW);

    glVertexAttribPointer (0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr); // aPos
    glVertexAttribPointer (1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(3 * sizeof(float))); // aNormal
    glVertexAttribPointer (2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(6 * sizeof(float))); // aTextCoord
    glVertexAttribIPointer(3, 1, GL_UNSIGNED_BYTE,            sizeof(Vertex), reinterpret_cast<void *>(8 * sizeof(float))); // aBlockType

    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    glEnableVertexAttribArray(3);

    glBindVertexArray(0);
}
void generate_terrain_data_DEPRECATED(std::vector<std::pair<glm::ivec2, Chunk> > &chunksList) {
    for (auto &chunkData: chunksList) {
        auto chunkIndex = chunkData.first;
        auto &chunkObj = chunkData.second;

        std::vector<Vertex> vertices = {};

        // loops through every voxel in this chunk
        for (int x = 0; x < CHUNK_SIZE_X; ++x) {
            for (int y = 0; y < CHUNK_SIZE_Y; ++y) {
                for (int z = 0; z < CHUNK_SIZE_Z; ++z) {
                    // continues if the current voxel is an air block
                    if (!chunkObj.is_solid(x, y, z)) continue;

                    // gets the current block type
                    const uint8_t blockType = chunkObj.voxels[x][y][z];

                    // loops through every face side of the current voxel
                    for (int f = 0; f < std::size(chunkObj.FACES); ++f) {
                        const FaceData currentFace = chunkObj.FACES[f];

                        // INDEX 0 = TOP FACE
                        // INDEX 1 = BOTTOM FACE
                        // INDEX 2 = RIGHT FACE
                        // INDEX 3 = LEFT FACE
                        // INDEX 4 = FRONT FACE
                        // INDEX 5 = BACK FACE

                        // the position of the voxel being checked adjacent to the current voxel
                        const int pos_x = x + currentFace.neighbour[0];
                        const int pos_y = y + currentFace.neighbour[1];
                        const int pos_z = z + currentFace.neighbour[2];

                        // if the voxel adjacent to this current voxel being checked is solid then we can skip this face since it will not be seen
                        if (chunkObj.is_solid(pos_x, pos_y, pos_z)) continue;

                        // -- NEED TO CHECK IF THIS FACE IS ON THE EDGE OF A CHUNK AND IF THERE IS ANOTHER CHUNK HIDING IT

                        // checks if the current voxel is at the start or end of the chunk on the x axis
                        if (pos_x == -1 || pos_x == CHUNK_SIZE_X) {
                            const int signValue = (pos_x > 0) - (pos_x < 0);
                            auto target = chunkIndex + glm::ivec2(signValue, 0.0f);

                            auto it = std::ranges::find_if(chunksList, [&](const auto &p) {
                                return p.first == target;
                            });

                            // checks if the iterator found a valid chunk
                            if (it != chunksList.end()) {
                                constexpr int size = CHUNK_SIZE_X - 1;
                                const int newPosX = (pos_x % size + size) % size;

                                // skips this face if the voxel next to it in the adjacent chunk is solid
                                if (it->second.is_solid(newPosX, y, z)) continue;
                            }
                        }

                        // checks if the current voxel is at the start or end of the chunk on the z axis
                        if (pos_z == -1 || pos_z == CHUNK_SIZE_Z) {
                            const int signValue = (pos_z > 0) - (pos_z < 0);
                            auto target = chunkIndex + glm::ivec2(0.0f, signValue);

                            auto it = std::ranges::find_if(chunksList, [&](const auto &p) {
                                return p.first == target;
                            });

                            // checks if the iterator found a valid chunk
                            if (it != chunksList.end()) {
                                constexpr int size = CHUNK_SIZE_Z - 1;
                                const int newPosZ = (pos_z % size + size) % size;

                                // skips this face if the voxel next to it in the adjacent chunk is solid
                                if (it->second.is_solid(x, y, newPosZ)) continue;
                            }
                        }

                        // the order to draw the current face of the voxel
                        const int order[6] = {0, 1, 2, 0, 2, 3};
                        for (int i: order) {
                            const float valueU = currentFace.uvs[i][0];
                            const float valueV = currentFace.uvs[i][1];

                            const float tilePosU = chunkObj.voxelTextureTable.at(blockType)[f].x;
                            const float tilePosV = chunkObj.voxelTextureTable.at(blockType)[f].y;

                            const float finalValueU = tilePosU + valueU * chunkObj.textureTileSize.x;
                            const float finalValueV = tilePosV + valueV * chunkObj.textureTileSize.y;

                            // calculates the UV coords for this vertex
                            const float U = object::normalize_to_range(finalValueU, 0.0f, static_cast<float>(gameGlobalTextureAtlasData.textureAtlasWidth));
                            const float V = object::normalize_to_range(finalValueV, 0.0f, static_cast<float>(gameGlobalTextureAtlasData.textureAtlasHeight));

                            Vertex vertexToAdd = {
                                .x = chunkObj.worldPos.x + x + currentFace.corners[i][0],
                                .y = chunkObj.worldPos.y + y + currentFace.corners[i][1],
                                .z = chunkObj.worldPos.z + z + currentFace.corners[i][2],

                                .nx = static_cast<float>(currentFace.neighbour[0]),
                                .ny = static_cast<float>(currentFace.neighbour[1]),
                                .nz = static_cast<float>(currentFace.neighbour[2]),

                                .u = U,
                                .v = V
                            };

                            worldTerrain.worldFaces[f].push_back(vertexToAdd);
                            worldTerrain.vertexCount++;
                        }
                    }
                }
            }
        }

        // uses the size of the vertices vector to set the vertex count of this chunk
        chunkObj.vertexCount = static_cast<int>(vertices.size());

        // if there is no VAO & VBO set for the chunk it will be generated
        if (chunkObj.chunkVAO == 0) {
            glGenVertexArrays(1, &chunkObj.chunkVAO);
            glGenBuffers(1, &chunkObj.chunkVBO);
        }

        glBindVertexArray(chunkObj.chunkVAO);
        glBindBuffer(GL_ARRAY_BUFFER, chunkObj.chunkVBO);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);

        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(3 * sizeof(float)));
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(6 * sizeof(float)));

        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        glEnableVertexAttribArray(2);
    }
}

GLuint load_texture(const TextureData2D &textureData) {
    // stores the width, height & channels of the target texture 2D
    int _width;
    int _height;
    int _nrChannels;

    // flips any loaded textures on the y axis as most textures without this will be drawn upside down
    stbi_set_flip_vertically_on_load(true);

    // loads the target texture into memory
    unsigned char *_data = stbi_load(textureData.filePath, &_width, &_height, &_nrChannels, 0);
    if (!_data) {
        std::cout << "Failed to load texture\n";
    }

    // stores the pixel width and height globally to be accessed later
    textureAtlasWidth = _width;
    textureAtlasHeight = _height;

    // gets the format type of the image file from the _nrChannel variable
    GLenum _format;
    switch (_nrChannels) {
        case 1: _format = GL_RED;
            break;
        case 3: _format = GL_RGB;
            break;
        case 4: _format = GL_RGBA;
            break;
        default:
            std::cout << "Unexpected channel count: " << _nrChannels << "\n";
            stbi_image_free(_data);
            return 0;
    }

    // creates a texture 2D object & sets it as the currently bound texture
    GLuint _texture;
    glGenTextures(1, &_texture);
    glActiveTexture(textureData.textureSlot);
    glBindTexture(GL_TEXTURE_2D, _texture);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); // sets texture wrapping param for x(u) axis
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT); // sets texture wrapping param for y(v) axis
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_LINEAR); // sets texture filtering param when downscaling texture 2D
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST); // sets texture filtering param when upscaling texture 2D

    // this fixes any inconsistencies for all textures
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    // generates the actual texture 2D that will be used by OpenGL from the loaded image data into the currently bound texture object
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, _width, _height, 0, _format, GL_UNSIGNED_BYTE, _data);

    // generates all the required mipmap levels for the currently bound texture object
    glGenerateMipmap(GL_TEXTURE_2D);

    // now that the currently bound texture 2D is generated we can free the loaded texture in memory
    stbi_image_free(_data);

    return _texture;
}

void mouse_callback(GLFWwindow *window, double xpos, double ypos) {
    if (!bIsCursorLocked) return;

    if (isFirstMouseCall) {
        lastMouseX = xpos;
        lastMouseY = ypos;
        isFirstMouseCall = false;
    }

    const float xOffset = (xpos - lastMouseX) * playerCamObj->cameraSensitivity;
    const float yOffset = (lastMouseY - ypos) * playerCamObj->cameraSensitivity;

    lastMouseX = xpos;
    lastMouseY = ypos;

    const float _yaw = playerCamObj->cameraYaw + xOffset;
    const float _pitch = glm::clamp(playerCamObj->cameraPitch + yOffset, -89.0f, 89.0f);

    // rotate the player camera
    playerCamObj->rotate_cam(_yaw, _pitch);
}
void scroll_callback(GLFWwindow */*window*/, double xoffset, double yoffset) {
    if (!bIsCursorLocked) return;

    // updates the cameras movement speed
    playerCamObj->update_cam_move_speed(playerCamObj->currentCameraSpeed + yoffset);
}
void toggle_mouse_lock_callback(GLFWwindow *win, int key, int /*scancode*/, int action, int /*mods*/) {
    if (key == GLFW_KEY_TAB && action == GLFW_PRESS) {
        bIsCursorLocked = !bIsCursorLocked;

        glfwSetInputMode(win, GLFW_CURSOR, bIsCursorLocked ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);

        // when re-locking, make the next mouse event reset the reference position
        // otherwise the camera jumps by however far the cursor moved while unlocked
        if (bIsCursorLocked) isFirstMouseCall = true;
    }
}
void toggle_polygon_mode_callback(GLFWwindow *win, int key, int, int action, int) {
    if (key == GLFW_KEY_1 && action == GLFW_PRESS) {
        bPolygonMode = !bPolygonMode;
        glPolygonMode(GL_FRONT_AND_BACK, bPolygonMode ? GL_LINE : GL_FILL);
    }
}

Chunk generate_chunk_data(glm::vec3 chunkPos) {
    // generate a perlin noise 2D seed
    const siv::PerlinNoise perlinNoiseChunkSeed{123456u};

    // perlin noise settings
    const double frequency = 0.005;
    const int octaves = 5;

    auto localChunk = Chunk(gameGlobalTextureAtlasData, chunkPos);
    localChunk.worldPos = chunkPos;
    localChunk.chunkID = worldChunks.size();

    // creates the voxel data in this chunk
    for (int x = 0; x < CHUNK_SIZE_X; ++x) {
        for (int z = 0; z < CHUNK_SIZE_Z; ++z) {

            const int worldX = chunkPos.x + x;
            const int worldZ = chunkPos.z + z;

            // this is the Y(height) value for the current voxels in this x & z coords
            double value = perlinNoiseChunkSeed.normalizedOctave2D_01(worldX * frequency, worldZ * frequency, octaves);

            // converts the double point value into an int value between 0 & the max height level
            const int currentHeightLevel = std::lerp(0, CHUNK_SIZE_Y, value);

            // this will loop through every Y level in the current pillar(x/z coords) & set its block type
            for (int y = 0; y < CHUNK_SIZE_Y; ++y) {

                // checks if the current y level is lower than the calculated height
                if (y < currentHeightLevel) {

                    // any voxels below the max height half way point will be sand
                    if (y > CHUNK_SIZE_Y / 2) {
                        localChunk.voxels[x][y][z] = 3;
                    }
                    // otherwise they will be grass
                    else {
                        localChunk.voxels[x][y][z] = 4;
                    }
                    continue;
                }

                localChunk.voxels[x][y][z] = 0;
            }
        }
    }

    return localChunk;
}
