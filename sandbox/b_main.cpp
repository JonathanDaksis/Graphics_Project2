// Member B sandbox: walk through Scene 1 (the corridor) and test the lighting.
// Not part of the final game (Member A owns src/main.cpp, the player and cameras).
//
// Keys:  W/S forward/back, A/D sideways, arrows turn/look, T top view on/off, Esc quit.
//        E: interact (wheelchair, ceiling fan, heart monitor, entrance door) when close and facing it;
//           otherwise open / close the room door you are standing near.
//        Mouse: hold the left button and drag to look around (like the arrows).
//        I / O / P: cycle the moonlight / ceiling lamps / flashlight: 1 -> 0 -> 0.3 -> 0.7 -> 1.
//        L: lamp colour drifts on its own.  H: horror mode (lights flicker, lamps swing, doors slam...).
// Command line (for screenshots):  b_sandbox [x z yawDeg pitchDeg] [top] [--horror] [--start N]

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <string>
#include <cstdlib>

#include "render/Shader.h"
#include "render/Lights.h"
#include "scenes/scene1/Scene1Corridor.h"
#include "scenes/scene1/Scene1Sounds.h"

std::string path(const std::string& relative)
{
    return std::string(PROJECT_ROOT) + "/" + relative;
}

// ---- Simple walking camera (Member A builds the real player and cameras) ----
glm::vec3 eye(-9.0f, 1.7f, 1.5f);
float yaw = 0.0f;      // degrees; 0 looks along +X (down the corridor)
float pitch = 0.0f;
bool topView = false;

Lights lights;          // I / O / P / L
bool horror = false;    // H

Scene1Corridor* scenePtr = nullptr;

// ---- Interaction (like Member A's system): E, fly the camera in, animate, fly back, reset ----
Interactable* activeObj = nullptr;
float activeTime = 0.0f;
const float FLY = 0.8f;          // seconds for the camera to fly to the object and back
bool interactPressed = false;    // E, handled in the loop

// The nearest object whose range AND viewing angle both contain the player.
Interactable* pickObject()
{
    glm::vec3 facing = glm::normalize(glm::vec3(cos(glm::radians(yaw)), 0.0f, sin(glm::radians(yaw))));
    Interactable* best = nullptr;
    float bestDist = 1e9f;
    for (Interactable* o : scenePtr->interactables())
    {
        glm::vec3 to = o->position - eye;
        to.y = 0.0f;   // measured on the floor
        float dist = glm::length(to);
        if (dist > o->range || dist < 1e-4f) continue;
        if (glm::dot(facing, to / dist) < cos(glm::radians(o->maxAngleDeg))) continue;
        if (dist < bestDist) { bestDist = dist; best = o; }
    }
    return best;
}

float ease(float x) { x = glm::clamp(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }

// ---- Mouse look: hold the left button and drag (Lab 4's isMousePressed idea) ----
const float MOUSE_SENSITIVITY = 0.1f;   // degrees per pixel moved
bool dragging = false;                  // left button held down
bool firstMouse = true;                 // skip the jump on the first event of a drag
double lastMouseX = 0.0, lastMouseY = 0.0;

void mouseButtonCallback(GLFWwindow* window, int button, int action, int)
{
    if (button != GLFW_MOUSE_BUTTON_LEFT) return;
    dragging = (action == GLFW_PRESS);
    // While dragging, hide the cursor and keep it in the window, so you can keep turning
    // past the screen edge; let go and it comes back where it was.
    glfwSetInputMode(window, GLFW_CURSOR, dragging ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    firstMouse = true;
}

void cursorPosCallback(GLFWwindow*, double x, double y)
{
    if (!dragging) return;   // just moving the mouse does nothing
    if (firstMouse) { lastMouseX = x; lastMouseY = y; firstMouse = false; return; }
    float dx = (float)(x - lastMouseX);
    float dy = (float)(lastMouseY - y);   // reversed: screen y grows downwards
    lastMouseX = x; lastMouseY = y;
    yaw += dx * MOUSE_SENSITIVITY;
    pitch = glm::clamp(pitch + dy * MOUSE_SENSITIVITY, -80.0f, 80.0f);
}

glm::vec3 frontFromAngles()
{
    glm::vec3 f;
    f.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
    f.y = sin(glm::radians(pitch));
    f.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
    return glm::normalize(f);
}

void keyCallback(GLFWwindow* window, int key, int, int action, int)
{
    if (action != GLFW_PRESS) return;   // one press = one action
    if (key == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(window, true);
    if (key == GLFW_KEY_T) topView = !topView;
    if (key == GLFW_KEY_H) horror = !horror;
    lights.onKey(key);
    if (key == GLFW_KEY_E) interactPressed = true;
}

void framebufferSizeCallback(GLFWwindow*, int width, int height)
{
    glViewport(0, 0, width, height);
}

int main(int argc, char** argv)
{
    int startObj = -1;   // --start N: run interaction N (1-4) at once, ignoring range and angle
    for (int i = 1; i < argc; i++)
    {
        std::string a = argv[i];
        if (a == "top") topView = true;
        else if (a == "--horror") horror = true;
        else if (a == "--start" && i + 1 < argc) startObj = atoi(argv[++i]) - 1;
        else if (i + 3 < argc)
        {
            eye.x = (float)atof(argv[i]); eye.z = (float)atof(argv[i + 1]);
            yaw = (float)atof(argv[i + 2]); pitch = (float)atof(argv[i + 3]);
            i += 3;
        }
    }

    if (!glfwInit()) return -1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(1280, 720, "Member B sandbox - Scene 1 corridor", nullptr, nullptr);
    if (!window) { std::cerr << "Failed to create window\n"; glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    glfwSetKeyCallback(window, keyCallback);
    glfwSetCursorPosCallback(window, cursorPosCallback);
    glfwSetMouseButtonCallback(window, mouseButtonCallback);
    // Raw motion: unaccelerated mouse movement, better for looking around (if supported).
    if (glfwRawMouseMotionSupported())
        glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) { std::cerr << "Failed to init GLAD\n"; return -1; }
    std::cout << "OpenGL " << glGetString(GL_VERSION) << std::endl;

    glEnable(GL_DEPTH_TEST);
    glfwSwapInterval(1);

    Shader litShader(path("shaders/lit.vert").c_str(), path("shaders/lit.frag").c_str());

    Scene1Corridor scene;
    scene.load(path("assets/scene1"));
    scenePtr = &scene;

    Scene1Sounds sounds;
    sounds.init(path("assets/scene1/sounds"), scene);

    float lastFrame = (float)glfwGetTime();
    while (!glfwWindowShouldClose(window))
    {
        float now = (float)glfwGetTime();
        float dt = now - lastFrame;
        lastFrame = now;

        // ---- Movement: time-based, and blocked by the scene's walk areas ----
        if (!activeObj)
        {
            const float moveSpeed = 2.5f, turnSpeed = 90.0f;
            if (glfwGetKey(window, GLFW_KEY_LEFT)  == GLFW_PRESS) yaw -= turnSpeed * dt;
            if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) yaw += turnSpeed * dt;
            if (glfwGetKey(window, GLFW_KEY_UP)    == GLFW_PRESS) pitch += turnSpeed * dt;
            if (glfwGetKey(window, GLFW_KEY_DOWN)  == GLFW_PRESS) pitch -= turnSpeed * dt;
            pitch = glm::clamp(pitch, -80.0f, 80.0f);

            glm::vec3 forward = glm::normalize(glm::vec3(cos(glm::radians(yaw)), 0.0f, sin(glm::radians(yaw))));
            glm::vec3 right = glm::normalize(glm::cross(forward, glm::vec3(0, 1, 0)));
            glm::vec3 move(0.0f);
            if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) move += forward;
            if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) move -= forward;
            if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) move += right;
            if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) move -= right;
            if (glm::length(move) > 0.0f)
            {
                glm::vec3 step = glm::normalize(move) * moveSpeed * dt;
                // Try X and Z separately, so you slide along a wall instead of sticking to it.
                // If a door closed on you while you stood in its doorway, you may still step out.
                bool stuck = !scene.canStand(eye.x, eye.z);
                if (stuck || scene.canStand(eye.x + step.x, eye.z)) eye.x += step.x;
                if (stuck || scene.canStand(eye.x, eye.z + step.z)) eye.z += step.z;
            }
        }

        // ---- Camera: normal pose, or flying to / from an interaction ----
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        glViewport(0, 0, width, height);
        float aspect = (height > 0) ? (float)width / (float)height : 1.0f;
        glm::vec3 navPos = eye, navTarget = eye + frontFromAngles();
        if (topView)
        {
            navPos = glm::vec3(-3.25f, 18.0f, -1.0f);   // above the middle of the building
            navTarget = glm::vec3(-3.25f, 0.0f, -1.01f);
        }

        if (startObj >= 0 && startObj < (int)scene.interactables().size())
        {
            activeObj = scene.interactables()[startObj];
            activeObj->start();
            activeTime = 0.0f;
            startObj = -1;
        }
        if (interactPressed && !activeObj && !topView)
        {
            activeObj = pickObject();
            if (activeObj) { activeObj->start(); activeTime = 0.0f; }
            else scene.toggleNearestDoor(eye);   // nothing to interact with: open / close a room door
        }
        interactPressed = false;

        glm::vec3 camPos = navPos, camTarget = navTarget;
        if (activeObj)
        {
            activeTime += dt;
            activeObj->update(dt);
            float in = ease(activeTime / FLY);
            float back = ease((activeTime - activeObj->duration) / FLY);
            camPos = glm::mix(glm::mix(navPos, activeObj->focusCamPos, in), navPos, back);
            camTarget = glm::mix(glm::mix(navTarget, activeObj->focusCamTarget, in), navTarget, back);
            if (activeTime >= activeObj->duration && activeTime - dt < activeObj->duration)
                activeObj->reset();   // back to its starting state as the camera returns
            if (activeTime >= activeObj->duration + FLY) activeObj = nullptr;
        }
        glm::vec3 front = glm::normalize(camTarget - camPos);
        glm::mat4 view = glm::lookAt(camPos, camTarget, (topView && !activeObj) ? glm::vec3(0, 0, -1) : glm::vec3(0, 1, 0));
        glm::mat4 projection = glm::perspective(glm::radians(topView ? 45.0f : 60.0f), aspect, 0.05f, 100.0f);

        FrameContext frame;
        frame.view = view; frame.projection = projection;
        frame.camPos = camPos; frame.camFront = front;
        frame.playerPos = glm::vec3(eye.x, 0.0f, eye.z);
        frame.time = now; frame.dt = dt; frame.horror = horror;

        // ---- Doors, horror motion, sounds ----
        scene.update(frame);
        sounds.update(scene, eye, dt, horror);

        glClearColor(0.02f, 0.02f, 0.04f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // ---- Lit shader: camera, material, lights ----
        litShader.use();
        litShader.setMat4("projection", projection);
        litShader.setMat4("view", view);
        litShader.setVec3("viewPos", camPos);
        litShader.setInt("material.texture_diffuse1", 0);
        litShader.setFloat("material.specularStrength", 0.3f);
        litShader.setFloat("material.shininess", 32.0f);
        litShader.setVec3("tint", 1.0f, 1.0f, 1.0f);
        litShader.setFloat("tintAmount", 0.0f);

        lights.apply(litShader, scene.lights(), frame, !topView);

        scene.draw(litShader, !topView);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    sounds.shutdown();
    glfwTerminate();
    return 0;
}
