// Member C sandbox: a minimal window for testing model loading.
// Not part of the final game (Member A owns src/main.cpp).
// Usage: c_sandbox [path/to/model] [height in metres]
//   Arrow keys orbit, W/S zoom, Esc quits.

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <string>

#include "model/Model.h"

// A throwaway test shader: texture x one simple light. Uses the same uniform names as
// Member B's lit.frag (model, view, projection, material.texture_diffuse1).
const char* vertexShaderSource = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoords;

out vec3 Normal;
out vec2 TexCoords;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main()
{
    Normal = mat3(transpose(inverse(model))) * aNormal;
    TexCoords = aTexCoords;
    gl_Position = projection * view * model * vec4(aPos, 1.0);
}
)";

const char* fragmentShaderSource = R"(
#version 330 core
in vec3 Normal;
in vec2 TexCoords;
out vec4 FragColor;

struct Material { sampler2D texture_diffuse1; };
uniform Material material;

void main()
{
    vec3 tex = texture(material.texture_diffuse1, TexCoords).rgb;
    float diff = max(dot(normalize(Normal), normalize(vec3(0.4, 1.0, 0.6))), 0.0);
    FragColor = vec4(tex * (0.3 + 0.7 * diff), 1.0);
}
)";

GLuint compileShader(GLenum type, const char* source)
{
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    int success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success)
    {
        char infoLog[512];
        glGetShaderInfoLog(shader, 512, nullptr, infoLog);
        std::cerr << "Shader compile error:\n" << infoLog << std::endl;
    }
    return shader;
}

GLuint buildProgram()
{
    GLuint vs = compileShader(GL_VERTEX_SHADER, vertexShaderSource);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fragmentShaderSource);
    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);

    int success;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (!success)
    {
        char infoLog[512];
        glGetProgramInfoLog(program, 512, nullptr, infoLog);
        std::cerr << "Shader link error:\n" << infoLog << std::endl;
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    return program;
}

void framebufferSizeCallback(GLFWwindow* window, int width, int height)
{
    glViewport(0, 0, width, height);
}

int main(int argc, char** argv)
{
    // c_sandbox --parts <model>: print each part's name and bounding box (in the file's units)
    // and exit. Used to find hinges, pivots and moving parts while building a scene.
    bool listParts = argc > 1 && std::string(argv[1]) == "--parts";
    if (listParts) { argv++; argc--; }

    std::string modelPath = argc > 1 ? argv[1] : PROJECT_ROOT "/assets/scene2/test/model.obj";
    float height = argc > 2 ? std::stof(argv[2]) : 1.8f;

    if (!glfwInit()) return -1;

    // OpenGL 3.3 core: the minimum the project asks for, so it runs on every laptop.
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(1280, 720, "Member C sandbox", nullptr, nullptr);
    if (!window)
    {
        std::cerr << "Failed to create window\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cerr << "Failed to init GLAD\n";
        return -1;
    }
    std::cout << "OpenGL " << glGetString(GL_VERSION) << std::endl;

    glEnable(GL_DEPTH_TEST);
    glfwSwapInterval(1);

    GLuint program = buildProgram();
    Model model(modelPath);

    if (listParts)
    {
        for (const Mesh& mesh : model.meshes)
            std::cout << mesh.name << "  min (" << mesh.boundsMin.x << ", " << mesh.boundsMin.y << ", " << mesh.boundsMin.z
                      << ")  max (" << mesh.boundsMax.x << ", " << mesh.boundsMax.y << ", " << mesh.boundsMax.z << ")\n";
        glfwTerminate();
        return 0;
    }
    glm::mat4 fit = model.fitToHeight(height);   // bottom centre at the origin, `height` m tall

    float yaw = 30.0f, pitch = 20.0f, distance = height * 2.5f;
    float lastFrame = (float)glfwGetTime();

    while (!glfwWindowShouldClose(window))
    {
        float now = (float)glfwGetTime();
        float dt = now - lastFrame;
        lastFrame = now;

        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, true);
        if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS)  yaw -= 90.0f * dt;
        if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) yaw += 90.0f * dt;
        if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS)    pitch = glm::min(pitch + 60.0f * dt, 85.0f);
        if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS)  pitch = glm::max(pitch - 60.0f * dt, -85.0f);
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)     distance = glm::max(distance - 3.0f * dt, 0.3f);
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)     distance += 3.0f * dt;

        glClearColor(0.05f, 0.08f, 0.06f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        float aspect = h > 0 ? (float)w / (float)h : 1.0f;

        // Orbit around the middle of the model.
        glm::vec3 target(0.0f, height * 0.5f, 0.0f);
        glm::vec3 eye = target + distance * glm::vec3(
            cos(glm::radians(pitch)) * sin(glm::radians(yaw)),
            sin(glm::radians(pitch)),
            cos(glm::radians(pitch)) * cos(glm::radians(yaw)));

        glm::mat4 projection = glm::perspective(glm::radians(45.0f), aspect, 0.05f, 100.0f);
        glm::mat4 view = glm::lookAt(eye, target, glm::vec3(0.0f, 1.0f, 0.0f));

        glUseProgram(program);
        glUniformMatrix4fv(glGetUniformLocation(program, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        glUniformMatrix4fv(glGetUniformLocation(program, "view"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(program, "model"), 1, GL_FALSE, glm::value_ptr(fit));
        model.draw(program);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}
