// main.cpp - St. Agatha's Hospital: the program's entry point and the game loop (Member A).
// Controls are listed in keyCallback below; the --shot / --test checking tools are in main().

#include <glad/glad.h>                   // OpenGL function loader (must come before GLFW)
#include <GLFW/glfw3.h>                  // window, keyboard and mouse
#include <glm/glm.hpp>                   // vectors and matrices (vec3, mat4)
#include <glm/gtc/matrix_transform.hpp>  // glm::lookAt, glm::perspective, glm::translate...
#include <cmath>                         // std::sin, std::cos, std::pow
#include <cstdio>                        // std::printf, std::fopen (test table, screenshots)
#include <cstdlib>                       // std::atof, std::atoi (reading command-line numbers)
#include <iostream>                      // std::cout / std::cerr messages
#include <string>                        // std::string
#include <vector>                        // std::vector
#include <cctype>                        // std::isdigit (test table names)
#include <typeinfo>                      // typeid (test table names)

#include "Contract.h"                        // FrameContext, Scene, Interactable, SceneLights (shared by all members)
#include "render/Shader.h"                   // Shader class: compile shaders, set uniforms
#include "render/Lights.h"                   // moonlight, lamps, flashlight, I / O / P / L keys
#include "core/Player.h"                     // the player (doctor): movement, collision, animation
#include "core/CameraRig.h"                  // first / third person and Top / Front / Side cameras
#include "core/Interaction.h"                // the E key: start an object's animation, camera fly
#include "render/Hud.h"                      // the view buttons drawn at the top of the window
#include "scenes/scene1/Scene1Corridor.h"    // Scene 1: corridor, patient room, MRI room
#include "scenes/scene1/Scene1Sounds.h"      // Scene 1's sounds
#include "scenes/scene2/Scene2Morgue.h"      // Scene 2: the morgue
#include "scenes/scene2/Scene2Sounds.h"      // Scene 2's sounds

// Project file path: turns "shaders/lit.vert" into the full path inside the project folder.
// PROJECT_ROOT is set by CMakeLists.txt, so this works wherever the .exe is started from.
static std::string path(const std::string& relative) { return std::string(PROJECT_ROOT) + "/" + relative; }

// ---- GAME STATE ----
// Everything the game remembers between frames. The key callback changes it; the game loop acts on it.
struct Game
{
    Scene* scenes[2] = { nullptr, nullptr };   // the two scenes: [0] = Scene 1 corridor, [1] = Scene 2 morgue
    // Spawn direction - which way the player faces when a scene starts
    // (degrees; 0 = looking along +X, -90 = along -Z). [0] = Scene 1, [1] = Scene 2.
    // The spawn POSITION is spawnPoint() in each scene's file.
    float spawnYaw[2] = { 0.0f, -90.0f };
    int current = 0;                        // current scene: the scene shown now: 0 = Scene 1, 1 = Scene 2 (Morgue)
    int requestedScene = -1;                // 1 / 2 pressed: switch at the start of the next frame (-1 = no request)
    bool horror = false;                    // horror mode on/off, toggled by H (scenes read it as frame.horror)
    Lights lights;                          // light levels and horror light effects (render/Lights.h)
    Player player;                          // the player character (core/Player.h)
    CameraRig camera;                       // the camera and its view modes (core/CameraRig.h)
    Interaction interaction;                // the E interaction system (core/Interaction.h)
    Hud hud;                                // the on-screen view buttons (render/Hud.h)
    bool interactPressed = false;           // E was pressed: handled once in the game loop, then cleared
};
static Game game;   // the one game state, used by the callbacks and the loop

// ---- KEYS ----
// Key presses / controls. GLFW calls this once per key press. To add a key, add a line
// "case GLFW_KEY_X: ...; break;". Keys that are HELD (W A S D, arrows) are not here:
// they are read every frame in Player::update (core/Player.h).
// I / O / P / L (light levels) go on to Lights::onKey (render/Lights.h).
static void keyCallback(GLFWwindow* window, int key, int, int action, int)
{
    if (action != GLFW_PRESS) return;   // only react to the press itself (not release / key repeat): one press = one action
    switch (key)                        // which key was pressed
    {
    case GLFW_KEY_ESCAPE: glfwSetWindowShouldClose(window, true); break;              // Esc: quit the game
    case GLFW_KEY_1: case GLFW_KEY_KP_1: game.requestedScene = 0; break;               // 1 (top row or number pad): go to Scene 1
    case GLFW_KEY_2: case GLFW_KEY_KP_2: game.requestedScene = 1; break;               // 2 (top row or number pad): go to Scene 2
    case GLFW_KEY_H: game.horror = !game.horror; break;                                // H: horror mode on / off
    case GLFW_KEY_E: game.interactPressed = true; break;                               // E: interact (handled in the game loop)
    case GLFW_KEY_F1: game.camera.setView(CameraRig::Top); break;                      // F1: top view
    case GLFW_KEY_F2: game.camera.setView(CameraRig::Front); break;                    // F2: front view
    case GLFW_KEY_F3: game.camera.setView(CameraRig::Side); break;                     // F3: side view
    case GLFW_KEY_F4: game.camera.togglePerspective(); break;                          // F4: perspective view (first / third person)
    default: game.lights.onKey(key); break;                                            // any other key: I / O / P / L light keys
    }
}

// ---- MOUSE / VIEW BUTTONS ----
// Press a view button, by key or by mouse: 0 Top, 1 Front, 2 Side, 3 Perspective.
// (The buttons are drawn by render/Hud.h; the views themselves are in core/CameraRig.h.)
static void pressButton(int i)
{
    static const CameraRig::Mode views[3] = { CameraRig::Top, CameraRig::Front, CameraRig::Side };   // button index -> camera view
    if (i >= 0 && i < 3) game.camera.setView(views[i]);   // buttons 0..2: Top / Front / Side view
    else if (i == 3) game.camera.togglePerspective();     // button 3: perspective view
}

// Active button: which button is lit up for the current camera view.
static int activeButton()
{
    switch (game.camera.mode)                 // the camera's current view
    {
    case CameraRig::Top: return 0;            // top view -> button 0
    case CameraRig::Front: return 1;          // front view -> button 1
    case CameraRig::Side: return 2;           // side view -> button 2
    default: return 3;                        // first or third person -> Perspective button
    }
}

// Mouse click at window point (x, y): presses the button under it, if any.
static void clickAt(GLFWwindow* window, double x, double y)
{
    int winW, winH;                              // window size in screen points
    glfwGetWindowSize(window, &winW, &winH);     // read the window size (the buttons are centred in it)
    pressButton(game.hud.hit(x, y, winW));       // which button is under the mouse (-1 = none) -> press it
}

// Mouse button callback: GLFW calls this when a mouse button is pressed or released.
static void mouseButtonCallback(GLFWwindow* window, int button, int action, int)
{
    if (button != GLFW_MOUSE_BUTTON_LEFT || action != GLFW_PRESS) return;   // only a left-button press counts
    double x, y;                                 // mouse position
    glfwGetCursorPos(window, &x, &y);            // window coordinates, the same as the buttons'
    clickAt(window, x, y);                       // press the button under the mouse
}

// ---- HORROR SHAKE ----
// Horror camera shake: a constant tremble (a few sines at unrelated speeds, so it never
// visibly repeats) plus a hard jolt every several seconds, as if something heavy slammed.
// `weight` fades it in and out (0..1). The camera position and the point it looks at move
// differently, so the view wobbles instead of just sliding. It grows with the distance to
// what the camera looks at, so it is just as visible in the Top / Front / Side views.
static void shakeCamera(glm::vec3& pos, glm::vec3& target, float t, float weight)
{
    if (weight <= 0.0f) return;                                       // horror off (and faded out): no shake
    float size = 0.02f + 0.004f * glm::length(target - pos);          // shake strength: 2 cm, plus more for far-away cameras
    // wave(): a mix of three sines at speeds a, b, c - a wobble that never visibly repeats
    auto wave = [&](float a, float b, float c) { return std::sin(t * a) * 0.5f + std::sin(t * b + 1.7f) * 0.3f + std::sin(t * c + 4.1f) * 0.2f; };
    float jolt = std::pow(std::max(0.0f, std::sin(t * 0.73f)), 60.0f) * 4.0f;   // shake jolt: a short spike every ~8.6 s (4 = up to 5x stronger)
    float amount = size * weight * (1.0f + jolt);                                // this frame's shake size (faded by weight)
    pos += glm::vec3(wave(13.1f, 23.7f, 31.3f), wave(17.3f, 29.1f, 7.9f), wave(11.9f, 19.3f, 37.1f)) * amount;            // move the camera
    target += glm::vec3(wave(9.7f, 21.1f, 33.7f), wave(15.1f, 27.7f, 5.3f), wave(12.7f, 17.9f, 39.1f)) * amount * 2.0f;   // move where it looks (twice as much)
}

static void enterScene(int i);   // declared here, written below (the self-test uses it)

// --test (a checking tool, not part of the game): every interactable in both scenes. For each,
// finds a floor spot inside its range (where the player may stand, in the same room) and checks that E there, facing it, starts exactly
// that object and that it finishes after duration + the fly back. Then checks that E does
// NOT start it from just outside its range, or from the same spot facing away.
static int testInteractions()
{
    int failures = 0;                                                       // how many objects failed a check
    for (int si = 0; si < 2; si++)                                          // both scenes
    {
        Scene& scene = *game.scenes[si];                                    // the scene being tested
        enterScene(si);                                                     // switch to it
        auto* corridor = dynamic_cast<Scene1Corridor*>(&scene);            // Scene 1 only (it has separate rooms)
        std::vector<Interactable*>& objs = scene.interactables();          // the scene's E objects
        for (size_t k = 0; k < objs.size(); k++)                            // each E object
        {
            Interactable* o = objs[k];                                      // the object being tested
            std::string name = typeid(*o).name();                           // its class name, for the printed table
            while (!name.empty() && std::isdigit((unsigned char)name[0])) name.erase(0, 1);   // GCC's type name: drop the length prefix
            // Floor spots `dist` from the object, in 32 directions, where the player may stand.
            auto spotsAt = [&](float dist) {
                std::vector<glm::vec3> out;                                 // the spots found
                for (int a = 0; a < 32; a++)                                // 32 directions around the object
                {
                    float ang = a * 6.2831853f / 32.0f;                     // direction angle in radians
                    glm::vec3 p(o->position.x + std::cos(ang) * dist, 0.0f, o->position.z + std::sin(ang) * dist);   // spot on the floor
                    if (!Player::canStand(scene, p.x, p.z)) continue;      // skip walls and furniture
                    if (corridor && corridor->roomAt(p) != corridor->roomAt(o->position)) continue;   // skip spots in another room
                    out.push_back(p);                                       // a usable spot
                }
                return out;
            };
            // faceYaw(): the yaw (degrees) that faces the object from a floor spot
            auto faceYaw = [&](glm::vec3 from) { glm::vec3 d = o->position - from; return glm::degrees(std::atan2(d.z, d.x)); };
            // tryE(): stand at a spot facing yaw, press E, return the object that started (or nullptr)
            auto tryE = [&](glm::vec3 at, float yaw) {
                game.interaction.cancel();                                  // stop anything still running
                game.player.place(at, yaw);                                 // put the player there
                game.interaction.press(game.player, scene);                 // press E
                return game.interaction.current();                          // what started
            };

            // In range: a spot where E, facing it, picks this object (where several objects
            // are in reach, E takes the nearest, so not every spot does).
            glm::vec3 spot;                                                 // the spot where it worked
            bool found = false, starts = false, finishes = false, outOfRange = true, facingAway = true;   // the check results
            for (float f : { 0.7f, 0.5f, 0.3f })                            // try 70%, 50%, 30% of the range
                for (glm::vec3 p : spotsAt(o->range * f))
                {
                    found = true;                                           // there is at least one spot to stand on
                    if (!starts && tryE(p, faceYaw(p)) == o) { starts = true; spot = p; }   // E started this object
                }
            if (starts)
            {
                tryE(spot, faceYaw(spot));                                  // start it again
                // Run it: duration, then the camera's flight back, in 60 fps steps.
                glm::vec3 cp(0.0f), ct(0.0f);                               // camera position / target (unused here)
                for (float t = 0.0f; starts && t < o->duration + Interaction::FLY + 0.1f; t += 1.0f / 60.0f)
                    game.interaction.update(1.0f / 60.0f, cp, ct);
                finishes = starts && !game.interaction.running();           // it must have finished by now
                facingAway = tryE(spot, faceYaw(spot) + 180.0f) != o;       // with his back to it, E must not start it
            }
            // Out of range: from every spot just outside it, facing it, E never picks it.
            for (glm::vec3 p : spotsAt(o->range + 0.3f))
                if (tryE(p, faceYaw(p)) == o) outOfRange = false;
            game.interaction.cancel();                                      // leave nothing running
            bool ok = found && starts && finishes && outOfRange && facingAway;   // all checks passed?
            if (!ok) failures++;
            // one line of the result table
            std::printf("scene %d  %-14s range %.1f m, angle %2.0f deg | in range: %s, finishes: %s | out of range: %s | facing away: %s  %s\n",
                        si + 1, name.c_str(), o->range, o->maxAngleDeg,
                        found ? (starts ? "starts" : "NO START") : "NO SPOT", finishes ? "yes" : "NO",
                        outOfRange ? "ignored" : "STARTED", facingAway ? "ignored" : "STARTED", ok ? "OK" : "<-- FAIL");
        }
    }
    std::printf("%s\n", failures ? "SOME INTERACTIONS FAILED" : "all interactions OK");   // the summary line
    return failures;
}

// Window resized: make OpenGL draw to the whole new window size.
static void framebufferSizeCallback(GLFWwindow*, int width, int height) { glViewport(0, 0, width, height); }

// ---- SCENE SWITCH ----
// Scene switch. Runs when 1 / 2 is pressed (and at the start): puts the player on the
// scene's spawn point facing spawnYaw, and makes the camera jump there (no glide).
static void enterScene(int i)
{
    game.interaction.cancel();                                           // a running object is put back first
    game.current = i;                                                    // this scene is now the current one
    game.player.place(game.scenes[i]->spawnPoint(), game.spawnYaw[i]);   // player to the scene's spawn point and direction
    game.camera.snap();                                                  // camera jumps there instead of gliding
    std::cout << "Scene " << (i + 1) << (i == 0 ? ": corridor, patient room, MRI room" : ": morgue") << std::endl;   // print which scene
}

// (Checking tool, for --shot.) Saves the current frame as a 24-bit BMP (bottom-up rows, like OpenGL gives them).
static void saveBmp(const char* file, int w, int h)
{
    int rowSize = (w * 3 + 3) & ~3;                                      // bytes per row, rounded up to a multiple of 4 (BMP rule)
    std::vector<unsigned char> px(rowSize * h);                          // the pixels
    glPixelStorei(GL_PACK_ALIGNMENT, 4);                                 // OpenGL rows padded to 4 bytes too
    glReadPixels(0, 0, w, h, GL_BGR, GL_UNSIGNED_BYTE, px.data());       // read the frame's pixels (BMP stores blue, green, red)
    unsigned int fileSize = 54 + (unsigned)px.size();                    // 54-byte header + pixels
    unsigned char hdr[54] = { 'B', 'M' };                                // BMP header, starts with "BM"
    auto put = [&](int at, unsigned int v) { for (int k = 0; k < 4; k++) hdr[at + k] = (v >> (8 * k)) & 0xFF; };   // write a 4-byte number
    put(2, fileSize); put(10, 54); put(14, 40); put(18, w); put(22, h);  // file size, pixel offset, info size, width, height
    hdr[26] = 1; hdr[28] = 24; put(34, (unsigned)px.size());            // 1 plane, 24 bits per pixel, pixel data size
    FILE* f = std::fopen(file, "wb");                                    // open the file for writing
    if (!f) { std::cerr << "could not write " << file << std::endl; return; }
    std::fwrite(hdr, 1, 54, f); std::fwrite(px.data(), 1, px.size(), f); std::fclose(f);   // header, pixels, close
    std::cout << "saved " << file << std::endl;
}

int main(int argc, char** argv)
{
    // ---- Command line (checking tools only: screenshots, --test; the game ignores them) ----
    const char* shotFile = nullptr;      // --shot: save a screenshot here and quit
    bool selfTest = false;               // --test: run the interaction self-test and quit
    int startScene = 0;                  // --scene: which scene to start in
    bool startThird = false, posed = false, camOverride = false;   // --third, --pose, --cam given?
    glm::vec3 camAt(0.0f);               // --cam: camera position
    float pressE = -1.0f;                // --e: press E at this time (seconds)
    int startView = -1;                  // --view: 0 Top, 1 Front, 2 Side
    double clickX = -1.0, clickY = -1.0; // --click
    float shotTime = 2.0f, px = 0, pz = 0, pyaw = 0, ppitch = 0;   // --time; --pose x z yaw pitch
    for (int i = 1; i < argc; i++)       // read each command-line word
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

    // ---- WINDOW ----
    if (!glfwInit()) return -1;                                          // start GLFW (windows and input)
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);                       // ask for OpenGL 3.3...
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);       // ...core profile (modern OpenGL only)
    if (shotFile || selfTest) glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);   // screenshot runs stay off screen
    // Window size (1280 x 720) and window title.
    GLFWwindow* window = glfwCreateWindow(1280, 720, "St. Agatha's Hospital", nullptr, nullptr);
    if (!window) { std::cerr << "Failed to create window\n"; glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);                                      // draw into this window
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);     // react to window resizing
    glfwSetKeyCallback(window, keyCallback);                             // key presses -> keyCallback (KEYS above)
    glfwSetMouseButtonCallback(window, mouseButtonCallback);             // mouse clicks -> view buttons
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) { std::cerr << "Failed to init GLAD\n"; return -1; }   // load OpenGL functions
    game.hud.init(path("shaders"), path("assets/hud"));                  // load the view buttons' shader and label images
    glEnable(GL_DEPTH_TEST);                                             // depth test: near things hide far things
    glfwSwapInterval(1);                                                 // vsync: one frame per screen refresh

    // ---- SHADERS ----
    // The shader every scene object is drawn with: Phong lighting (moon + lamps + flashlight).
    Shader lit(path("shaders/lit.vert").c_str(), path("shaders/lit.frag").c_str());
    // The player has a skeleton: the same lighting, with skinning in the vertex shader.
    Shader skinned(path("shaders/skinned.vert").c_str(), path("shaders/lit.frag").c_str());

    // ---- LOAD both scenes, their sounds, the player ----
    Scene1Corridor corridor;                       // Scene 1 object
    Scene2Morgue morgue;                           // Scene 2 object
    corridor.load();                               // load Scene 1's models, textures, walls
    morgue.load();                                 // load Scene 2's models, textures, walls
    game.scenes[0] = &corridor;                    // scene 1 = index 0
    game.scenes[1] = &morgue;                      // scene 2 = index 1
    game.player.load(path("assets/player/doctor"));   // Player model folder (see Player::load)

    Scene1Sounds sounds1;                          // Scene 1's sounds
    Scene2Sounds sounds2;                          // Scene 2's sounds
    if (selfTest) { int failed = testInteractions(); glfwTerminate(); return failed ? 1 : 0; }   // --test: run it and quit
    if (!shotFile)                                 // no sounds for screenshot runs
    {
        sounds1.init(path("assets/scene1/sounds"), corridor);                                      // load and start Scene 1's sounds
        sounds2.init(path("assets/scene2/sounds"), morgue.fridgeSoundPos(), morgue.lights().pointPos);   // Scene 2's, at the fridge and the lamp
    }

    enterScene(startScene);                                              // start in Scene 1 (or --scene)
    if (posed) { game.player.place(glm::vec3(px, 0.0f, pz), pyaw); game.player.pitch = ppitch; }   // --pose
    if (startThird) game.camera.setView(CameraRig::ThirdPerson);         // --third
    if (startView >= 0) pressButton(startView);                          // --view
    if (clickX >= 0.0) clickAt(window, clickX, clickY);                  // --click

    // ---- GAME LOOP: runs once per frame until the window closes ----
    //   1. input / player / camera   2. update the scene and its sounds   3. draw
    float shakeWeight = 0.0f;                      // horror camera shake, 0..1 (fades in and out)
    float lastFrame = (float)glfwGetTime();        // time of the previous frame (seconds)
    int frameCount = 0;                            // frames drawn so far
    while (!glfwWindowShouldClose(window))         // until Esc or the window's close button
    {
        // Frame time. Screenshot runs use a fixed 60 fps clock, so `--time` means the same on any machine.
        float now = shotFile ? frameCount / 60.0f : (float)glfwGetTime();   // seconds since the start
        float dt = shotFile ? 1.0f / 60.0f : now - lastFrame;               // dt = seconds since the last frame
        lastFrame = now;
        frameCount++;

        if (game.requestedScene >= 0) { enterScene(game.requestedScene); game.requestedScene = -1; }   // 1 / 2 was pressed: switch scene
        Scene* scene = game.scenes[game.current];  // the scene shown this frame

        // ---- 1. Player, camera, interaction (the player stands still while an object runs) ----
        if (pressE >= 0.0f && now >= pressE) { game.interactPressed = true; pressE = -1.0f; }   // --e
        int width, height;                                                   // window size in pixels
        glfwGetFramebufferSize(window, &width, &height);
        float aspect = height > 0 ? (float)width / (float)height : 1.0f;    // aspect ratio, width / height
        // E works in the perspective view only (Top / Front / Side are for looking).
        if (game.interactPressed && game.camera.isPerspective()) game.interaction.press(game.player, *scene);
        game.interactPressed = false;                                        // E handled
        game.player.update(window, *scene, dt, !game.interaction.running()); // move the player (keys ignored while an object runs)
        game.player.animate(dt);                                             // update the walk animation
        game.camera.update(game.player, *scene, dt, aspect);                 // move the camera after the player
        glm::vec3 camPos = game.camera.pos, camTarget = game.camera.target;  // camera position and the point it looks at
        game.interaction.update(dt, camPos, camTarget);                      // during E: the camera flies to the object
        // Horror shake fade: how fast the shake fades in / out (1.2 seconds).
        shakeWeight = glm::clamp(shakeWeight + (game.horror ? dt : -dt) / 1.2f, 0.0f, 1.0f);
        shakeCamera(camPos, camTarget, now, shakeWeight);                    // add the horror shake (HORROR SHAKE above)
        if (camOverride) { camPos = camAt; camTarget = game.player.feet + glm::vec3(0.0f, 1.1f, 0.0f); }   // --cam
        glm::vec3 front = glm::normalize(camTarget - camPos);                // direction the camera looks

        // Everything a scene needs this frame (Contract.h: FrameContext).
        FrameContext frame;
        frame.view = glm::lookAt(camPos, camTarget, glm::vec3(0, 1, 0));     // view matrix: from the camera, looking at the target, y up
        // Projection - field of view is CameraRig::FOV (core/CameraRig.h); near 0.05 m, far 100 m.
        frame.projection = glm::perspective(glm::radians(CameraRig::FOV), aspect, 0.05f, 100.0f);
        frame.camPos = camPos;                       // camera position (the flashlight starts here)
        frame.camFront = front;                      // camera direction (the flashlight points this way)
        frame.playerPos = game.player.feet;          // player position (for sounds and objects that react to him)
        frame.time = now;                            // seconds since the start
        frame.dt = dt;                               // seconds since the last frame
        frame.horror = game.horror;                  // horror mode on/off

        // ---- 2. UPDATE: the shown scene moves; only its sounds play ----
        scene->update(frame);                        // animate the scene's objects, doors, lamps
        if (!shotFile)
        {
            if (game.current == 0) { sounds1.update(corridor, frame.playerPos, dt, game.horror); sounds2.mute(dt); }   // in Scene 1: its sounds play, Scene 2's fade out
            else { sounds2.update(frame.playerPos, morgue.lights().pointPos, dt, game.horror); sounds1.mute(dt); }      // in Scene 2: the other way round
        }

        // ---- 3. DRAW ----
        glViewport(0, 0, width, height);                                     // draw to the whole window
        glClearColor(0.01f, 0.01f, 0.02f, 1.0f);   // Background colour (R, G, B, alpha), seen outside the rooms
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);                   // clear the colour and depth from the last frame

        // Shader setup: both shaders get the same camera, material and lights.
        auto setUp = [&](Shader& shader)
        {
            shader.use();                                                    // use this shader
            shader.setMat4("projection", frame.projection);                  // camera lens
            shader.setMat4("view", frame.view);                              // camera position and direction
            shader.setVec3("viewPos", camPos);                               // camera position (for specular highlights)
            shader.setInt("material.texture_diffuse1", 0);                   // the colour texture is on texture unit 0
            // Shininess / specular highlight of every object (higher shininess = smaller, sharper highlight).
            shader.setFloat("material.specularStrength", 0.3f);              // specular strength: how bright the shine is
            shader.setFloat("material.shininess", 32.0f);                    // shininess: how small and sharp the shine is
            shader.setVec3("tint", 1.0f, 1.0f, 1.0f);                        // no colour tint by default (white)
            shader.setFloat("tintAmount", 0.0f);                             // tint amount 0 = normal colours
            // The flashlight is the player's: off in Top / Front / Side, where the camera is far above.
            game.lights.apply(shader, scene->lights(), frame, game.camera.isPerspective());
        };
        setUp(lit);                                                          // set up the scene shader
        scene->draw(lit);                                                    // draw the scene (walls, furniture, objects)
        if (game.camera.showsPlayer()) { setUp(skinned); game.player.draw(skinned); }   // draw the player (not in first person)

        // ---- HUD: the view buttons, over everything ----
        int winW, winH;                                                      // window size in screen points
        glfwGetWindowSize(window, &winW, &winH);
        game.hud.draw(winW, winH, activeButton());                           // draw the buttons, current view lit

        if (shotFile && now >= shotTime) { saveBmp(shotFile, width, height); break; }   // --shot: save and quit

        glfwSwapBuffers(window);                                             // show the finished frame
        glfwPollEvents();                                                    // read keys / mouse (calls the callbacks)
    }

    if (!shotFile) { sounds1.shutdown(); sounds2.shutdown(); }               // stop and free the sounds
    glfwTerminate();                                                         // close the window and GLFW
    return 0;
}
