// Member B sandbox: walk through Scene 1 (the corridor) and test the lighting.
// Not part of the final game (Member A owns src/main.cpp, the player and cameras).
//
// Keys:  W/S forward/back, A/D sideways, arrows turn/look,
//        T top view on/off, F flashlight on/off, Esc quit.
// Optional start pose for screenshots:  b_sandbox.exe x z yawDeg pitchDeg   or   b_sandbox.exe top

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <string>
#include <cstdlib>

#include "render/Shader.h"
#include "scenes/scene1/Scene1Corridor.h"

std::string path(const std::string& relative)
{
    return std::string(PROJECT_ROOT) + "/" + relative;
}

// ---- Simple walking camera (Member A builds the real player and cameras) ----
glm::vec3 eye(-9.0f, 1.7f, 1.5f);
float yaw = 0.0f;      // degrees; 0 looks along +X (down the corridor)
float pitch = 0.0f;
bool topView = false;
bool flashlightOn = true;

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
    if (key == GLFW_KEY_F) flashlightOn = !flashlightOn;
}

void framebufferSizeCallback(GLFWwindow*, int width, int height)
{
    glViewport(0, 0, width, height);
}

int main(int argc, char** argv)
{
    if (argc == 2 && std::string(argv[1]) == "top") topView = true;
    if (argc == 5)
    {
        eye.x = (float)atof(argv[1]); eye.z = (float)atof(argv[2]);
        yaw = (float)atof(argv[3]); pitch = (float)atof(argv[4]);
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
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) { std::cerr << "Failed to init GLAD\n"; return -1; }
    std::cout << "OpenGL " << glGetString(GL_VERSION) << std::endl;

    glEnable(GL_DEPTH_TEST);
    glfwSwapInterval(1);

    Shader litShader(path("shaders/lit.vert").c_str(), path("shaders/lit.frag").c_str());
    Shader unlitShader(path("shaders/basic.vert").c_str(), path("shaders/basic.frag").c_str());

    Scene1Corridor scene;
    scene.load(path("assets/scene1"));

    float lastFrame = (float)glfwGetTime();
    while (!glfwWindowShouldClose(window))
    {
        float now = (float)glfwGetTime();
        float dt = now - lastFrame;
        lastFrame = now;

        // ---- Movement: time-based, and blocked by the scene's walk areas ----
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
            if (scene.canStand(eye.x + step.x, eye.z)) eye.x += step.x;
            if (scene.canStand(eye.x, eye.z + step.z)) eye.z += step.z;
        }

        // ---- Camera ----
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        glViewport(0, 0, width, height);
        float aspect = (height > 0) ? (float)width / (float)height : 1.0f;
        glm::vec3 front = frontFromAngles();
        glm::vec3 camPos = eye;
        glm::mat4 view;
        if (topView)
        {
            camPos = glm::vec3(0.0f, 24.0f, -1.0f);   // above the middle of the building
            view = glm::lookAt(camPos, glm::vec3(0.0f, 0.0f, -1.0f), glm::vec3(0, 0, -1));
        }
        else
            view = glm::lookAt(camPos, camPos + front, glm::vec3(0, 1, 0));
        glm::mat4 projection = glm::perspective(glm::radians(topView ? 45.0f : 60.0f), aspect, 0.05f, 100.0f);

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

        // Moonlight: very dim and blue indoors (it only comes in through windows).
        litShader.setVec3("dirLight.direction", 0.3f, -1.0f, 0.5f);
        litShader.setVec3("dirLight.ambient",   0.03f, 0.03f, 0.05f);
        litShader.setVec3("dirLight.diffuse",   0.10f, 0.12f, 0.20f);
        litShader.setVec3("dirLight.specular",  0.05f, 0.05f, 0.08f);
        litShader.setFloat("dirLight.intensity", 1.0f);

        // Ceiling lamps: warm white, fading over ~10 m.
        const auto& lamps = scene.lampPositions();
        litShader.setInt("numPointLights", (int)lamps.size());
        for (int i = 0; i < (int)lamps.size(); i++)
        {
            std::string L = "pointLights[" + std::to_string(i) + "].";
            litShader.setVec3(L + "position", lamps[i] - glm::vec3(0.0f, 0.2f, 0.0f));
            litShader.setFloat(L + "constant", 1.0f);
            litShader.setFloat(L + "linear", 0.22f);
            litShader.setFloat(L + "quadratic", 0.20f);
            litShader.setVec3(L + "ambient", 0.04f, 0.04f, 0.035f);
            litShader.setVec3(L + "diffuse", 1.0f, 0.95f, 0.8f);
            litShader.setVec3(L + "specular", 0.6f, 0.6f, 0.5f);
            litShader.setFloat(L + "intensity", 1.0f);
        }

        // Flashlight: follows the camera.
        litShader.setVec3("spotLight.position", camPos);
        litShader.setVec3("spotLight.direction", topView ? glm::vec3(0, -1, 0) : front);
        litShader.setFloat("spotLight.cutOff", glm::cos(glm::radians(12.5f)));
        litShader.setFloat("spotLight.outerCutOff", glm::cos(glm::radians(17.5f)));
        litShader.setFloat("spotLight.constant", 1.0f);
        litShader.setFloat("spotLight.linear", 0.09f);
        litShader.setFloat("spotLight.quadratic", 0.032f);
        litShader.setVec3("spotLight.ambient", 0.0f, 0.0f, 0.0f);
        litShader.setVec3("spotLight.diffuse", 1.0f, 1.0f, 0.95f);
        litShader.setVec3("spotLight.specular", 1.0f, 1.0f, 1.0f);
        litShader.setFloat("spotLight.intensity", (flashlightOn && !topView) ? 1.0f : 0.0f);

        scene.draw(litShader, !topView);

        // ---- Lamp panels (unlit, glowing) ----
        unlitShader.use();
        unlitShader.setMat4("projection", projection);
        unlitShader.setMat4("view", view);
        if (!topView) scene.drawLamps(unlitShader);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}
