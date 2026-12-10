// Member C scene sandbox: walk through Scene 2 (the Morgue) and try its interactions.
// Not part of the final game (Member A owns src/main.cpp, the player, cameras and the real
// interaction system). This only mimics them closely enough to test the scene.
//
// Keys:  W/S/A/D move, arrows turn/look, E interact (inside range AND angle), H horror,
//        T / F / G top / front / side view (press again to return), P flashlight, Esc quit.
//        1-4: start interaction 1-4 directly (ignores range and angle).
// Command line (for screenshots):  c_scene [x z yawDeg pitchDeg] [--start N] [--horror] [--view top|front|side]

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

#include "render/Shader.h"
#include "scenes/scene2/Scene2Morgue.h"

std::string path(const std::string& relative)
{
    return std::string(PROJECT_ROOT) + "/" + relative;
}

// ---- Walking camera ----
glm::vec3 feet(0.0f, 0.0f, 4.0f);
float yaw = -90.0f, pitch = 0.0f;   // -90 looks along -Z
const float EYE = 1.7f;
char view = 0;                      // 0 = walking, 't' / 'f' / 'g' = top / front / side
bool horror = false, torch = true;
bool customPose = false;           // start pose given on the command line

// ---- Interaction (like Member A's system) ----
Scene2Morgue* scene = nullptr;
Interactable* activeObj = nullptr;
float activeTime = 0.0f;
const float FLY = 0.8f;             // seconds for the camera to fly to the object and back
int requested = -1;                 // interaction asked for by a key, handled in the loop

glm::vec3 front()
{
    return glm::normalize(glm::vec3(cos(glm::radians(yaw)) * cos(glm::radians(pitch)),
                                    sin(glm::radians(pitch)),
                                    sin(glm::radians(yaw)) * cos(glm::radians(pitch))));
}

// E: the nearest object whose range AND viewing angle both contain the player.
int pickObject()
{
    glm::vec3 facing = glm::normalize(glm::vec3(cos(glm::radians(yaw)), 0.0f, sin(glm::radians(yaw))));
    int best = -1;
    float bestDist = 1e9f;
    auto& objs = scene->interactables();
    for (int i = 0; i < (int)objs.size(); i++)
    {
        glm::vec3 to = objs[i]->position - feet;
        to.y = 0.0f;   // distance and angle measured on the floor
        float dist = glm::length(to);
        if (dist > objs[i]->range || dist < 1e-4f) continue;
        if (glm::dot(facing, to / dist) < cos(glm::radians(objs[i]->maxAngleDeg))) continue;
        if (dist < bestDist) { bestDist = dist; best = i; }
    }
    return best;
}

void keyCallback(GLFWwindow* window, int key, int, int action, int)
{
    if (action != GLFW_PRESS) return;
    if (key == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(window, true);
    if (key == GLFW_KEY_H) { horror = !horror; std::cout << "horror " << (horror ? "on" : "off") << std::endl; }
    if (key == GLFW_KEY_P) torch = !torch;
    if (key == GLFW_KEY_T) view = (view == 't') ? 0 : 't';
    if (key == GLFW_KEY_F) view = (view == 'f') ? 0 : 'f';
    if (key == GLFW_KEY_G) view = (view == 'g') ? 0 : 'g';
    if (activeObj) return;   // E and 1-4 are ignored while an interaction runs
    if (key == GLFW_KEY_E)
    {
        int i = pickObject();
        std::cout << (i < 0 ? "E: nothing in range and angle" : "E: interaction " + std::to_string(i + 1)) << std::endl;
        requested = i;
    }
    if (key >= GLFW_KEY_1 && key <= GLFW_KEY_4) requested = key - GLFW_KEY_1;
}

void framebufferSizeCallback(GLFWwindow*, int width, int height) { glViewport(0, 0, width, height); }

float ease(float x) { x = glm::clamp(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }

int main(int argc, char** argv)
{
    for (int i = 1; i < argc; i++)
    {
        std::string a = argv[i];
        if (a == "--start" && i + 1 < argc) requested = atoi(argv[++i]) - 1;
        else if (a == "--horror") horror = true;
        else if (a == "--view" && i + 1 < argc) { std::string v = argv[++i]; view = v == "top" ? 't' : v == "front" ? 'f' : 'g'; }
        else if (i + 3 < argc && (isdigit((unsigned char)a[0]) || (a.size() > 1 && isdigit((unsigned char)a[1]))))
        {
            feet.x = (float)atof(argv[i]); feet.z = (float)atof(argv[i + 1]);
            yaw = (float)atof(argv[i + 2]); pitch = (float)atof(argv[i + 3]);
            customPose = true;
            i += 3;
        }
    }

    if (!glfwInit()) return -1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* window = glfwCreateWindow(1280, 720, "Member C sandbox - Scene 2 morgue", nullptr, nullptr);
    if (!window) { std::cerr << "Failed to create window\n"; glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    glfwSetKeyCallback(window, keyCallback);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) { std::cerr << "Failed to init GLAD\n"; return -1; }
    glEnable(GL_DEPTH_TEST);
    glfwSwapInterval(1);

    Shader lit(path("shaders/lit.vert").c_str(), path("shaders/lit.frag").c_str());
    Scene2Morgue morgue;
    morgue.load();
    scene = &morgue;
    if (!customPose) feet = morgue.spawnPoint();

    Bounds b = morgue.bounds();
    glm::vec3 camPos(0.0f), camTarget(0.0f), fromPos(0.0f), fromTarget(0.0f);
    float lastFrame = (float)glfwGetTime();

    while (!glfwWindowShouldClose(window))
    {
        float now = (float)glfwGetTime();
        float dt = now - lastFrame;
        lastFrame = now;

        // ---- Player: time-based movement, kept inside the scene's bounds ----
        if (!activeObj)
        {
            const float moveSpeed = 2.5f, turnSpeed = 90.0f;
            if (glfwGetKey(window, GLFW_KEY_LEFT)  == GLFW_PRESS) yaw -= turnSpeed * dt;
            if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) yaw += turnSpeed * dt;
            if (glfwGetKey(window, GLFW_KEY_UP)    == GLFW_PRESS) pitch += turnSpeed * dt;
            if (glfwGetKey(window, GLFW_KEY_DOWN)  == GLFW_PRESS) pitch -= turnSpeed * dt;
            pitch = glm::clamp(pitch, -80.0f, 80.0f);
            glm::vec3 fwd = glm::normalize(glm::vec3(cos(glm::radians(yaw)), 0.0f, sin(glm::radians(yaw))));
            glm::vec3 right = glm::normalize(glm::cross(fwd, glm::vec3(0, 1, 0)));
            glm::vec3 move(0.0f);
            if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) move += fwd;
            if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) move -= fwd;
            if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) move += right;
            if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) move -= right;
            if (glm::length(move) > 0.0f) feet += glm::normalize(move) * moveSpeed * dt;
            feet.x = glm::clamp(feet.x, b.minX, b.maxX);
            feet.z = glm::clamp(feet.z, b.minZ, b.maxZ);
        }

        // ---- Normal camera pose for the current view ----
        glm::vec3 roomMid((b.minX + b.maxX) * 0.5f, 0.0f, (b.minZ + b.maxZ) * 0.5f);
        glm::vec3 navPos, navTarget;
        float span = glm::max(b.maxX - b.minX, b.maxZ - b.minZ);   // frame the whole room
        if (view == 't')      { navPos = roomMid + glm::vec3(0.0f, span * 1.5f, 0.01f);        navTarget = roomMid; }
        else if (view == 'f') { navPos = roomMid + glm::vec3(0.0f, span * 0.45f, span * 1.35f); navTarget = roomMid + glm::vec3(0, 1.0f, 0); }
        else if (view == 'g') { navPos = roomMid + glm::vec3(span * 1.45f, span * 0.45f, 0.0f); navTarget = roomMid + glm::vec3(0, 1.0f, 0); }
        else                  { navPos = feet + glm::vec3(0.0f, EYE, 0.0f);       navTarget = navPos + front(); }

        // ---- Interaction: start, fly in, run, fly back, reset ----
        auto& objs = morgue.interactables();
        if (requested >= 0 && requested < (int)objs.size() && !activeObj)
        {
            activeObj = objs[requested];
            activeObj->start();
            activeTime = 0.0f;
            fromPos = navPos; fromTarget = navTarget;
        }
        requested = -1;
        if (activeObj)
        {
            activeTime += dt;
            activeObj->update(dt);
            float in = ease(activeTime / FLY);
            float back = ease((activeTime - activeObj->duration) / FLY);
            camPos = glm::mix(glm::mix(fromPos, activeObj->focusCamPos, in), navPos, back);
            camTarget = glm::mix(glm::mix(fromTarget, activeObj->focusCamTarget, in), navTarget, back);
            if (activeTime >= activeObj->duration && activeTime - dt < activeObj->duration)
                activeObj->reset();   // object back to its starting state as the camera returns
            if (activeTime >= activeObj->duration + FLY) activeObj = nullptr;
        }
        else { camPos = navPos; camTarget = navTarget; }

        FrameContext f;
        f.camPos = camPos;
        f.camFront = glm::normalize(camTarget - camPos);
        f.playerPos = feet;
        f.time = now;
        f.dt = dt;
        f.horror = horror;
        morgue.update(f);

        // ---- Draw ----
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        glViewport(0, 0, width, height);
        float aspect = height > 0 ? (float)width / (float)height : 1.0f;
        glm::vec3 up = (view == 't' && !activeObj) ? glm::vec3(0, 0, -1) : glm::vec3(0, 1, 0);
        glm::mat4 viewM = glm::lookAt(camPos, camTarget, up);
        glm::mat4 projection = glm::perspective(glm::radians(view && !activeObj ? 45.0f : 60.0f), aspect, 0.05f, 100.0f);

        glClearColor(0.01f, 0.015f, 0.02f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        lit.use();
        lit.setMat4("projection", projection);
        lit.setMat4("view", viewM);
        lit.setVec3("viewPos", camPos);
        lit.setFloat("material.specularStrength", 0.3f);
        lit.setFloat("material.shininess", 32.0f);

        // Lights from the scene (Member B's Lights module will do this in the game).
        SceneLights L = morgue.lights();
        lit.setVec3("dirLight.direction", L.dirDirection);
        lit.setVec3("dirLight.ambient", L.dirColor * 0.15f);
        lit.setVec3("dirLight.diffuse", L.dirColor * 0.5f);
        lit.setVec3("dirLight.specular", L.dirColor * 0.2f);
        lit.setFloat("dirLight.intensity", horror ? 0.3f : 1.0f);

        lit.setInt("numPointLights", 1);
        float flicker = horror ? (0.55f + 0.45f * std::sin(now * 23.0f) * std::sin(now * 7.3f)) : 1.0f;
        lit.setVec3("pointLights[0].position", L.pointPos);
        lit.setFloat("pointLights[0].constant", 1.0f);
        lit.setFloat("pointLights[0].linear", 0.22f);
        lit.setFloat("pointLights[0].quadratic", 0.20f);
        lit.setVec3("pointLights[0].ambient", L.pointColor * 0.06f);
        lit.setVec3("pointLights[0].diffuse", L.pointColor * 1.2f);
        lit.setVec3("pointLights[0].specular", L.pointColor * 0.6f);
        lit.setFloat("pointLights[0].intensity", flicker);

        lit.setVec3("spotLight.position", camPos);
        lit.setVec3("spotLight.direction", f.camFront);
        lit.setFloat("spotLight.cutOff", glm::cos(glm::radians(14.0f)));
        lit.setFloat("spotLight.outerCutOff", glm::cos(glm::radians(20.0f)));
        lit.setFloat("spotLight.constant", 1.0f);
        lit.setFloat("spotLight.linear", 0.09f);
        lit.setFloat("spotLight.quadratic", 0.032f);
        lit.setVec3("spotLight.ambient", 0.0f, 0.0f, 0.0f);
        lit.setVec3("spotLight.diffuse", 1.0f, 1.0f, 0.92f);
        lit.setVec3("spotLight.specular", 0.8f, 0.8f, 0.8f);
        lit.setFloat("spotLight.intensity", torch && !view ? 1.0f : 0.0f);

        morgue.draw(lit);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}
