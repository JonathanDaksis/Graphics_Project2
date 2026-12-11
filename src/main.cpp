// St. Agatha's Hospital: the game. Member A's part (engine, player, cameras, interactions).
//
// Both scenes are loaded once at start; 1 / 2 switch between them at any time.
// Keys:  W/S forward/back, A/D sideways, arrows turn and look, F4 first / third person,
//        E interact (Scene 1: else open / close the nearest door),
//        1 / 2 scene, H horror, I / O / P light levels, L automatic light effect, Esc quit.
//
// Screenshots without a window (for checking):
//   hospital --shot out.bmp [--scene 2] [--third] [--horror] [--pose x z yawDeg pitchDeg] [--time seconds]
//            [--e seconds] (press E then)  [--walk] (as if W is held)  [--cam x y z] (camera there, looking at the player's chest)

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "Contract.h"
#include "render/Shader.h"
#include "render/Lights.h"
#include "core/Player.h"
#include "core/CameraRig.h"
#include "core/Interaction.h"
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
    Player player;
    CameraRig camera;
    Interaction interaction;
    bool interactPressed = false;   // E: handled in the loop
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
    case GLFW_KEY_E: game.interactPressed = true; break;
    case GLFW_KEY_F4: game.camera.togglePerspective(); break;
    default: game.lights.onKey(key); break;   // I / O / P / L
    }
}

static void framebufferSizeCallback(GLFWwindow*, int width, int height) { glViewport(0, 0, width, height); }

static void enterScene(int i)
{
    game.interaction.cancel();   // a running object is put back first
    game.current = i;
    game.player.place(game.scenes[i]->spawnPoint(), game.spawnYaw[i]);
    game.camera.snap();
    std::cout << "Scene " << (i + 1) << (i == 0 ? ": corridor, patient room, MRI room" : ": morgue") << std::endl;
}

// Saves the current frame as a 24-bit BMP (bottom-up rows, like OpenGL gives them).
static void saveBmp(const char* file, int w, int h)
{
    int rowSize = (w * 3 + 3) & ~3;
    std::vector<unsigned char> px(rowSize * h);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, w, h, GL_BGR, GL_UNSIGNED_BYTE, px.data());
    unsigned int fileSize = 54 + (unsigned)px.size();
    unsigned char hdr[54] = { 'B', 'M' };
    auto put = [&](int at, unsigned int v) { for (int k = 0; k < 4; k++) hdr[at + k] = (v >> (8 * k)) & 0xFF; };
    put(2, fileSize); put(10, 54); put(14, 40); put(18, w); put(22, h);
    hdr[26] = 1; hdr[28] = 24; put(34, (unsigned)px.size());
    FILE* f = std::fopen(file, "wb");
    if (!f) { std::cerr << "could not write " << file << std::endl; return; }
    std::fwrite(hdr, 1, 54, f); std::fwrite(px.data(), 1, px.size(), f); std::fclose(f);
    std::cout << "saved " << file << std::endl;
}

int main(int argc, char** argv)
{
    // ---- Command line (screenshots) ----
    const char* shotFile = nullptr;
    int startScene = 0;
    bool startThird = false, posed = false, camOverride = false;
    glm::vec3 camAt(0.0f);
    float pressE = -1.0f;
    float shotTime = 2.0f, px = 0, pz = 0, pyaw = 0, ppitch = 0;
    for (int i = 1; i < argc; i++)
    {
        std::string a = argv[i];
        if (a == "--shot" && i + 1 < argc) shotFile = argv[++i];
        else if (a == "--scene" && i + 1 < argc) startScene = std::atoi(argv[++i]) == 2 ? 1 : 0;
        else if (a == "--third") startThird = true;
        else if (a == "--walk") game.player.forceWalk = true;
        else if (a == "--cam" && i + 3 < argc)
        {
            camAt = glm::vec3((float)std::atof(argv[i + 1]), (float)std::atof(argv[i + 2]), (float)std::atof(argv[i + 3]));
            camOverride = true; i += 3;
        }
        else if (a == "--horror") game.horror = true;
        else if (a == "--e" && i + 1 < argc) pressE = (float)std::atof(argv[++i]);
        else if (a == "--time" && i + 1 < argc) shotTime = (float)std::atof(argv[++i]);
        else if (a == "--pose" && i + 4 < argc)
        {
            px = (float)std::atof(argv[i + 1]); pz = (float)std::atof(argv[i + 2]);
            pyaw = (float)std::atof(argv[i + 3]); ppitch = (float)std::atof(argv[i + 4]);
            posed = true; i += 4;
        }
    }

    if (!glfwInit()) return -1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    if (shotFile) glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);   // screenshot runs stay off screen
    GLFWwindow* window = glfwCreateWindow(1280, 720, "St. Agatha's Hospital", nullptr, nullptr);
    if (!window) { std::cerr << "Failed to create window\n"; glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    glfwSetKeyCallback(window, keyCallback);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) { std::cerr << "Failed to init GLAD\n"; return -1; }
    glEnable(GL_DEPTH_TEST);
    glfwSwapInterval(1);

    Shader lit(path("shaders/lit.vert").c_str(), path("shaders/lit.frag").c_str());

    // ---- Both scenes, their sounds, the player ----
    Scene1Corridor corridor;
    Scene2Morgue morgue;
    corridor.load();
    morgue.load();
    game.scenes[0] = &corridor;
    game.scenes[1] = &morgue;
    game.player.load(path("assets/player"));

    Scene1Sounds sounds1;
    Scene2Sounds sounds2;
    if (!shotFile)
    {
        sounds1.init(path("assets/scene1/sounds"), corridor);
        sounds2.init(path("assets/scene2/sounds"), morgue.fridgeSoundPos(), morgue.lights().pointPos);
    }

    enterScene(startScene);
    if (posed) { game.player.place(glm::vec3(px, 0.0f, pz), pyaw); game.player.pitch = ppitch; }
    if (startThird) game.camera.mode = CameraRig::ThirdPerson;

    float lastFrame = (float)glfwGetTime();
    int frameCount = 0;
    while (!glfwWindowShouldClose(window))
    {
        // Screenshot runs use a fixed 60 fps clock, so `--time` means the same on any machine.
        float now = shotFile ? frameCount / 60.0f : (float)glfwGetTime();
        float dt = shotFile ? 1.0f / 60.0f : now - lastFrame;
        lastFrame = now;
        frameCount++;

        if (game.requestedScene >= 0) { enterScene(game.requestedScene); game.requestedScene = -1; }
        Scene* scene = game.scenes[game.current];

        // ---- Player, camera, interaction (she stands still while an object runs) ----
        if (pressE >= 0.0f && now >= pressE) { game.interactPressed = true; pressE = -1.0f; }
        if (game.interactPressed) { game.interaction.press(game.player, *scene); game.interactPressed = false; }
        game.player.update(window, *scene, dt, !game.interaction.running());
        game.player.animate(dt);
        game.camera.update(game.player, *scene, dt);
        glm::vec3 camPos = game.camera.pos, camTarget = game.camera.target;
        game.interaction.update(dt, camPos, camTarget);
        if (camOverride) { camPos = camAt; camTarget = game.player.feet + glm::vec3(0.0f, 1.1f, 0.0f); }
        glm::vec3 front = glm::normalize(camTarget - camPos);

        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        float aspect = height > 0 ? (float)width / (float)height : 1.0f;

        FrameContext frame;
        frame.view = glm::lookAt(camPos, camTarget, glm::vec3(0, 1, 0));
        frame.projection = glm::perspective(glm::radians(60.0f), aspect, 0.05f, 100.0f);
        frame.camPos = camPos;
        frame.camFront = front;
        frame.playerPos = game.player.feet;
        frame.time = now;
        frame.dt = dt;
        frame.horror = game.horror;

        // ---- Update: the shown scene moves; only its sounds play ----
        scene->update(frame);
        if (!shotFile)
        {
            if (game.current == 0) { sounds1.update(corridor, frame.playerPos, dt, game.horror); sounds2.mute(dt); }
            else { sounds2.update(frame.playerPos, morgue.lights().pointPos, dt, game.horror); sounds1.mute(dt); }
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
        if (game.camera.showsPlayer()) game.player.draw(lit);

        if (shotFile && now >= shotTime) { saveBmp(shotFile, width, height); break; }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    if (!shotFile) { sounds1.shutdown(); sounds2.shutdown(); }
    glfwTerminate();
    return 0;
}
