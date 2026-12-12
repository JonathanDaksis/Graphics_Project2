// St. Agatha's Hospital: the game. Member A's part (engine, player, cameras, interactions).
//
// Both scenes are loaded once at start; 1 / 2 switch between them at any time.
// Keys:  W/S forward/back, A/D sideways, arrows turn and look,
//        F1 / F2 / F3 Top / Front / Side view, F4 perspective (again: first / third person),
//        or click the buttons at the top of the window,
//        E interact (Scene 1: else open / close the nearest door; perspective view only),
//        1 / 2 scene, H horror (the camera shakes), I / O / P light levels, L automatic light effect, Esc quit.
//
// Screenshots without a window (for checking):
//   hospital --shot out.bmp [--scene 2] [--third] [--horror] [--pose x z yawDeg pitchDeg] [--time seconds]
//            [--view top|front|side] [--click x y] (a mouse click at window point x, y)
//            [--e seconds] (press E then)
//   hospital --test   checks all 8 interactions (in range and angle: starts and finishes;
//                     out of range, or facing away: does not start) and prints a table  [--walk] (as if W is held)  [--cam x y z] (camera there, looking at the player's chest)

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
#include <cctype>
#include <typeinfo>

#include "Contract.h"
#include "render/Shader.h"
#include "render/Lights.h"
#include "core/Player.h"
#include "core/CameraRig.h"
#include "core/Interaction.h"
#include "render/Hud.h"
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
    Hud hud;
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
    case GLFW_KEY_F1: game.camera.setView(CameraRig::Top); break;
    case GLFW_KEY_F2: game.camera.setView(CameraRig::Front); break;
    case GLFW_KEY_F3: game.camera.setView(CameraRig::Side); break;
    case GLFW_KEY_F4: game.camera.togglePerspective(); break;
    default: game.lights.onKey(key); break;   // I / O / P / L
    }
}

// A view button, by key or by mouse: 0 Top, 1 Front, 2 Side, 3 Perspective.
static void pressButton(int i)
{
    static const CameraRig::Mode views[3] = { CameraRig::Top, CameraRig::Front, CameraRig::Side };
    if (i >= 0 && i < 3) game.camera.setView(views[i]);
    else if (i == 3) game.camera.togglePerspective();
}

// The button lit up for the current view.
static int activeButton()
{
    switch (game.camera.mode)
    {
    case CameraRig::Top: return 0;
    case CameraRig::Front: return 1;
    case CameraRig::Side: return 2;
    default: return 3;
    }
}

static void clickAt(GLFWwindow* window, double x, double y)
{
    int winW, winH;
    glfwGetWindowSize(window, &winW, &winH);
    pressButton(game.hud.hit(x, y, winW));
}

static void mouseButtonCallback(GLFWwindow* window, int button, int action, int)
{
    if (button != GLFW_MOUSE_BUTTON_LEFT || action != GLFW_PRESS) return;
    double x, y;
    glfwGetCursorPos(window, &x, &y);   // window coordinates, the same as the buttons'
    clickAt(window, x, y);
}

// Horror camera shake: a constant tremble (a few sines at unrelated speeds, so it never
// visibly repeats) plus a hard jolt every several seconds, as if something heavy slammed.
// `weight` fades it in and out (0..1). The camera position and the point it looks at move
// differently, so the view wobbles instead of just sliding. It grows with the distance to
// what the camera looks at, so it is just as visible in the Top / Front / Side views.
static void shakeCamera(glm::vec3& pos, glm::vec3& target, float t, float weight)
{
    if (weight <= 0.0f) return;
    float size = 0.02f + 0.004f * glm::length(target - pos);
    auto wave = [&](float a, float b, float c) { return std::sin(t * a) * 0.5f + std::sin(t * b + 1.7f) * 0.3f + std::sin(t * c + 4.1f) * 0.2f; };
    float jolt = std::pow(std::max(0.0f, std::sin(t * 0.73f)), 60.0f) * 4.0f;   // a short spike every ~8.6 s
    float amount = size * weight * (1.0f + jolt);
    pos += glm::vec3(wave(13.1f, 23.7f, 31.3f), wave(17.3f, 29.1f, 7.9f), wave(11.9f, 19.3f, 37.1f)) * amount;
    target += glm::vec3(wave(9.7f, 21.1f, 33.7f), wave(15.1f, 27.7f, 5.3f), wave(12.7f, 17.9f, 39.1f)) * amount * 2.0f;
}

static void enterScene(int i);

// --test: every interactable in both scenes. For each, finds a floor spot inside its range
// (where she may stand, in the same room) and checks that E there, facing it, starts exactly
// that object and that it finishes after duration + the fly back. Then checks that E does
// NOT start it from just outside its range, or from the same spot facing away.
static int testInteractions()
{
    int failures = 0;
    for (int si = 0; si < 2; si++)
    {
        Scene& scene = *game.scenes[si];
        enterScene(si);
        auto* corridor = dynamic_cast<Scene1Corridor*>(&scene);
        std::vector<Interactable*>& objs = scene.interactables();
        for (size_t k = 0; k < objs.size(); k++)
        {
            Interactable* o = objs[k];
            std::string name = typeid(*o).name();
            while (!name.empty() && std::isdigit((unsigned char)name[0])) name.erase(0, 1);   // GCC's type name: drop the length prefix
            // Floor spots `dist` from the object, in 32 directions, where she may stand.
            auto spotsAt = [&](float dist) {
                std::vector<glm::vec3> out;
                for (int a = 0; a < 32; a++)
                {
                    float ang = a * 6.2831853f / 32.0f;
                    glm::vec3 p(o->position.x + std::cos(ang) * dist, 0.0f, o->position.z + std::sin(ang) * dist);
                    if (!Player::canStand(scene, p.x, p.z)) continue;
                    if (corridor && corridor->roomAt(p) != corridor->roomAt(o->position)) continue;
                    out.push_back(p);
                }
                return out;
            };
            auto faceYaw = [&](glm::vec3 from) { glm::vec3 d = o->position - from; return glm::degrees(std::atan2(d.z, d.x)); };
            auto tryE = [&](glm::vec3 at, float yaw) {
                game.interaction.cancel();
                game.player.place(at, yaw);
                game.interaction.press(game.player, scene);
                return game.interaction.current();
            };

            // In range: a spot where E, facing it, picks this object (where several objects
            // are in reach, E takes the nearest, so not every spot does).
            glm::vec3 spot;
            bool found = false, starts = false, finishes = false, outOfRange = true, facingAway = true;
            for (float f : { 0.7f, 0.5f, 0.3f })
                for (glm::vec3 p : spotsAt(o->range * f))
                {
                    found = true;
                    if (!starts && tryE(p, faceYaw(p)) == o) { starts = true; spot = p; }
                }
            if (starts)
            {
                tryE(spot, faceYaw(spot));
                // Run it: duration, then the camera's flight back, in 60 fps steps.
                glm::vec3 cp(0.0f), ct(0.0f);
                for (float t = 0.0f; starts && t < o->duration + Interaction::FLY + 0.1f; t += 1.0f / 60.0f)
                    game.interaction.update(1.0f / 60.0f, cp, ct);
                finishes = starts && !game.interaction.running();
                facingAway = tryE(spot, faceYaw(spot) + 180.0f) != o;
            }
            // Out of range: from every spot just outside it, facing it, E never picks it.
            for (glm::vec3 p : spotsAt(o->range + 0.3f))
                if (tryE(p, faceYaw(p)) == o) outOfRange = false;
            game.interaction.cancel();
            bool ok = found && starts && finishes && outOfRange && facingAway;
            if (!ok) failures++;
            std::printf("scene %d  %-14s range %.1f m, angle %2.0f deg | in range: %s, finishes: %s | out of range: %s | facing away: %s  %s\n",
                        si + 1, name.c_str(), o->range, o->maxAngleDeg,
                        found ? (starts ? "starts" : "NO START") : "NO SPOT", finishes ? "yes" : "NO",
                        outOfRange ? "ignored" : "STARTED", facingAway ? "ignored" : "STARTED", ok ? "OK" : "<-- FAIL");
        }
    }
    std::printf("%s\n", failures ? "SOME INTERACTIONS FAILED" : "all interactions OK");
    return failures;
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
    bool selfTest = false;
    int startScene = 0;
    bool startThird = false, posed = false, camOverride = false;
    glm::vec3 camAt(0.0f);
    float pressE = -1.0f;
    int startView = -1;                  // --view: 0 Top, 1 Front, 2 Side
    double clickX = -1.0, clickY = -1.0; // --click
    float shotTime = 2.0f, px = 0, pz = 0, pyaw = 0, ppitch = 0;
    for (int i = 1; i < argc; i++)
    {
        std::string a = argv[i];
        if (a == "--shot" && i + 1 < argc) shotFile = argv[++i];
        else if (a == "--test") selfTest = true;
        else if (a == "--scene" && i + 1 < argc) startScene = std::atoi(argv[++i]) == 2 ? 1 : 0;
        else if (a == "--third") startThird = true;
        else if (a == "--walk") game.player.forceWalk = true;
        else if (a == "--cam" && i + 3 < argc)
        {
            camAt = glm::vec3((float)std::atof(argv[i + 1]), (float)std::atof(argv[i + 2]), (float)std::atof(argv[i + 3]));
            camOverride = true; i += 3;
        }
        else if (a == "--horror") game.horror = true;
        else if (a == "--view" && i + 1 < argc)
        {
            std::string v = argv[++i];
            startView = v == "top" ? 0 : v == "front" ? 1 : v == "side" ? 2 : -1;
        }
        else if (a == "--click" && i + 2 < argc) { clickX = std::atof(argv[i + 1]); clickY = std::atof(argv[i + 2]); i += 2; }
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
    if (shotFile || selfTest) glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);   // screenshot runs stay off screen
    GLFWwindow* window = glfwCreateWindow(1280, 720, "St. Agatha's Hospital", nullptr, nullptr);
    if (!window) { std::cerr << "Failed to create window\n"; glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    glfwSetKeyCallback(window, keyCallback);
    glfwSetMouseButtonCallback(window, mouseButtonCallback);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) { std::cerr << "Failed to init GLAD\n"; return -1; }
    game.hud.init(path("shaders"), path("assets/hud"));
    glEnable(GL_DEPTH_TEST);
    glfwSwapInterval(1);

    Shader lit(path("shaders/lit.vert").c_str(), path("shaders/lit.frag").c_str());
    // The player has a skeleton: the same lighting, with skinning in the vertex shader.
    Shader skinned(path("shaders/skinned.vert").c_str(), path("shaders/lit.frag").c_str());

    // ---- Both scenes, their sounds, the player ----
    Scene1Corridor corridor;
    Scene2Morgue morgue;
    corridor.load();
    morgue.load();
    game.scenes[0] = &corridor;
    game.scenes[1] = &morgue;
    game.player.load(path("assets/player/doctor"));

    Scene1Sounds sounds1;
    Scene2Sounds sounds2;
    if (selfTest) { int failed = testInteractions(); glfwTerminate(); return failed ? 1 : 0; }
    if (!shotFile)
    {
        sounds1.init(path("assets/scene1/sounds"), corridor);
        sounds2.init(path("assets/scene2/sounds"), morgue.fridgeSoundPos(), morgue.lights().pointPos);
    }

    enterScene(startScene);
    if (posed) { game.player.place(glm::vec3(px, 0.0f, pz), pyaw); game.player.pitch = ppitch; }
    if (startThird) game.camera.setView(CameraRig::ThirdPerson);
    if (startView >= 0) pressButton(startView);
    if (clickX >= 0.0) clickAt(window, clickX, clickY);

    float shakeWeight = 0.0f;   // horror camera shake, 0..1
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
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        float aspect = height > 0 ? (float)width / (float)height : 1.0f;
        // E works in the perspective view only (Top / Front / Side are for looking).
        if (game.interactPressed && game.camera.isPerspective()) game.interaction.press(game.player, *scene);
        game.interactPressed = false;
        game.player.update(window, *scene, dt, !game.interaction.running());
        game.player.animate(dt);
        game.camera.update(game.player, *scene, dt, aspect);
        glm::vec3 camPos = game.camera.pos, camTarget = game.camera.target;
        game.interaction.update(dt, camPos, camTarget);
        shakeWeight = glm::clamp(shakeWeight + (game.horror ? dt : -dt) / 1.2f, 0.0f, 1.0f);   // fades over 1.2 s
        shakeCamera(camPos, camTarget, now, shakeWeight);
        if (camOverride) { camPos = camAt; camTarget = game.player.feet + glm::vec3(0.0f, 1.1f, 0.0f); }
        glm::vec3 front = glm::normalize(camTarget - camPos);

        FrameContext frame;
        frame.view = glm::lookAt(camPos, camTarget, glm::vec3(0, 1, 0));
        frame.projection = glm::perspective(glm::radians(CameraRig::FOV), aspect, 0.05f, 100.0f);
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

        // Both shaders get the same camera, material and lights.
        auto setUp = [&](Shader& shader)
        {
            shader.use();
            shader.setMat4("projection", frame.projection);
            shader.setMat4("view", frame.view);
            shader.setVec3("viewPos", camPos);
            shader.setInt("material.texture_diffuse1", 0);
            shader.setFloat("material.specularStrength", 0.3f);
            shader.setFloat("material.shininess", 32.0f);
            shader.setVec3("tint", 1.0f, 1.0f, 1.0f);
            shader.setFloat("tintAmount", 0.0f);
            // The flashlight is hers: off in Top / Front / Side, where the camera is far above.
            game.lights.apply(shader, scene->lights(), frame, game.camera.isPerspective());
        };
        setUp(lit);
        scene->draw(lit);
        if (game.camera.showsPlayer()) { setUp(skinned); game.player.draw(skinned); }

        // ---- HUD: the view buttons, over everything ----
        int winW, winH;
        glfwGetWindowSize(window, &winW, &winH);
        game.hud.draw(winW, winH, activeButton());

        if (shotFile && now >= shotTime) { saveBmp(shotFile, width, height); break; }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    if (!shotFile) { sounds1.shutdown(); sounds2.shutdown(); }
    glfwTerminate();
    return 0;
}
