// St. Agatha's Hospital: the game. Member A's part (engine, player, cameras, interactions).
//
// Both scenes are loaded once at start; 1 / 2 switch between them at any time.
// Keys:  W/S forward/back, A/D sideways, arrows turn and look, 1 / 2 scene, H horror,
//        I / O / P light levels, L automatic light effect, Esc quit.

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <iostream>
#include <string>

#include "Contract.h"
#include "render/Shader.h"
#include "render/Lights.h"
#include "scenes/scene1/Scene1Corridor.h"
#include "scenes/scene1/Scene1Sounds.h"
#include "scenes/scene2/Scene2Morgue.h"
#include "scenes/scene2/Scene2Sounds.h"

static std::string path(const std::string& relative) { return std::string(PROJECT_ROOT) + "/" + relative; }

// ---- Game state (keys change it in the callback, the loop acts on it) ----
struct Game
{
    Scene* scenes[2] = { nullptr, nullptr };
    float spawnYaw[2] = { 0.0f, -90.0f };   // which way the player faces on arrival (degrees; 0 = +X, -90 = -Z)
    int current = 0;
    int requestedScene = -1;                // 1 / 2 pressed: switch at the start of the next frame
    bool horror = false;
    Lights lights;

    // Temporary walking camera (Step 2 replaces it with the player and its cameras).
    glm::vec3 feet{ 0.0f };
    float yaw = 0.0f, pitch = 0.0f;
};
static Game game;

static void keyCallback(GLFWwindow* window, int key, int, int action, int)
{
    if (action != GLFW_PRESS) return;   // one press = one action
    switch (key)
    {
    case GLFW_KEY_ESCAPE: glfwSetWindowShouldClose(window, true); break;
    case GLFW_KEY_1: case GLFW_KEY_KP_1: game.requestedScene = 0; break;   // top row or number pad
    case GLFW_KEY_2: case GLFW_KEY_KP_2: game.requestedScene = 1; break;
    case GLFW_KEY_H: game.horror = !game.horror; break;
    default: game.lights.onKey(key); break;   // I / O / P / L
    }
}

static void framebufferSizeCallback(GLFWwindow*, int width, int height) { glViewport(0, 0, width, height); }

static void enterScene(int i)
{
    game.current = i;
    game.feet = game.scenes[i]->spawnPoint();
    game.yaw = game.spawnYaw[i];
    game.pitch = 0.0f;
    std::cout << "Scene " << (i + 1) << (i == 0 ? ": corridor, patient room, MRI room" : ": morgue") << std::endl;
}

int main()
{
    if (!glfwInit()) return -1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* window = glfwCreateWindow(1280, 720, "St. Agatha's Hospital", nullptr, nullptr);
    if (!window) { std::cerr << "Failed to create window\n"; glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    glfwSetKeyCallback(window, keyCallback);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) { std::cerr << "Failed to init GLAD\n"; return -1; }
    glEnable(GL_DEPTH_TEST);
    glfwSwapInterval(1);

    Shader lit(path("shaders/lit.vert").c_str(), path("shaders/lit.frag").c_str());

    // ---- Both scenes and their sounds ----
    Scene1Corridor corridor;
    Scene2Morgue morgue;
    corridor.load();
    morgue.load();
    game.scenes[0] = &corridor;
    game.scenes[1] = &morgue;

    Scene1Sounds sounds1;
    Scene2Sounds sounds2;
    sounds1.init(path("assets/scene1/sounds"), corridor);
    sounds2.init(path("assets/scene2/sounds"), morgue.fridgeSoundPos(), morgue.lights().pointPos);

    enterScene(0);

    float lastFrame = (float)glfwGetTime();
    while (!glfwWindowShouldClose(window))
    {
        float now = (float)glfwGetTime();
        float dt = now - lastFrame;
        lastFrame = now;

        if (game.requestedScene >= 0) { enterScene(game.requestedScene); game.requestedScene = -1; }
        Scene* scene = game.scenes[game.current];

        // ---- Temporary walk: time-based, kept inside the scene (bounds + inner walls) ----
        const float moveSpeed = 2.5f, turnSpeed = 90.0f;
        if (glfwGetKey(window, GLFW_KEY_LEFT)  == GLFW_PRESS) game.yaw -= turnSpeed * dt;
        if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) game.yaw += turnSpeed * dt;
        if (glfwGetKey(window, GLFW_KEY_UP)    == GLFW_PRESS) game.pitch += turnSpeed * dt;
        if (glfwGetKey(window, GLFW_KEY_DOWN)  == GLFW_PRESS) game.pitch -= turnSpeed * dt;
        game.pitch = glm::clamp(game.pitch, -80.0f, 80.0f);
        glm::vec3 fwd(std::cos(glm::radians(game.yaw)), 0.0f, std::sin(glm::radians(game.yaw)));
        glm::vec3 right = glm::normalize(glm::cross(fwd, glm::vec3(0, 1, 0)));
        glm::vec3 move(0.0f);
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) move += fwd;
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) move -= fwd;
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) move += right;
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) move -= right;
        if (glm::length(move) > 0.0f)
        {
            glm::vec3 step = glm::normalize(move) * moveSpeed * dt;
            Bounds b = scene->bounds();
            auto ok = [&](float x, float z) { return x >= b.minX && x <= b.maxX && z >= b.minZ && z <= b.maxZ && scene->canStand(x, z); };
            bool stuck = !ok(game.feet.x, game.feet.z);   // e.g. a door closed on you: you may still step out
            if (stuck || ok(game.feet.x + step.x, game.feet.z)) game.feet.x += step.x;   // X and Z apart: slide along walls
            if (stuck || ok(game.feet.x, game.feet.z + step.z)) game.feet.z += step.z;
        }

        // ---- Camera (first person for now) ----
        glm::vec3 camPos = game.feet + glm::vec3(0.0f, 1.7f, 0.0f);
        glm::vec3 front = glm::normalize(glm::vec3(std::cos(glm::radians(game.yaw)) * std::cos(glm::radians(game.pitch)),
                                                   std::sin(glm::radians(game.pitch)),
                                                   std::sin(glm::radians(game.yaw)) * std::cos(glm::radians(game.pitch))));
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        float aspect = height > 0 ? (float)width / (float)height : 1.0f;

        FrameContext frame;
        frame.view = glm::lookAt(camPos, camPos + front, glm::vec3(0, 1, 0));
        frame.projection = glm::perspective(glm::radians(60.0f), aspect, 0.05f, 100.0f);
        frame.camPos = camPos;
        frame.camFront = front;
        frame.playerPos = game.feet;
        frame.time = now;
        frame.dt = dt;
        frame.horror = game.horror;

        // ---- Update: the shown scene moves; only its sounds play ----
        scene->update(frame);
        if (game.current == 0)
        {
            sounds1.update(corridor, frame.playerPos, dt, game.horror);
            sounds2.mute(dt);
        }
        else
        {
            sounds2.update(frame.playerPos, morgue.lights().pointPos, dt, game.horror);
            sounds1.mute(dt);
        }

        // ---- Draw ----
        glViewport(0, 0, width, height);
        glClearColor(0.01f, 0.01f, 0.02f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        lit.use();
        lit.setMat4("projection", frame.projection);
        lit.setMat4("view", frame.view);
        lit.setVec3("viewPos", camPos);
        lit.setInt("material.texture_diffuse1", 0);
        lit.setFloat("material.specularStrength", 0.3f);
        lit.setFloat("material.shininess", 32.0f);
        lit.setVec3("tint", 1.0f, 1.0f, 1.0f);
        lit.setFloat("tintAmount", 0.0f);
        game.lights.apply(lit, scene->lights(), frame);
        scene->draw(lit);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    sounds1.shutdown();
    sounds2.shutdown();
    glfwTerminate();
    return 0;
}
