#pragma once
// render/Hud.h - on-screen view buttons (Member A): Top, Front, Side, Perspective along the top of the window.
// Drawn like learnopengl's Breakout sprites (shaders/sprite.vert / sprite.frag).

#include <glad/glad.h>                   // OpenGL functions
#include <glm/glm.hpp>                   // vec2, vec3, mat4
#include <glm/gtc/matrix_transform.hpp>  // glm::ortho, glm::translate, glm::scale
#include <string>                        // std::string

#include "render/Shader.h"               // Shader (the sprite shader)
#include "model/Texture.h"               // loadTexture (the button label images)

class Hud
{
public:
    static constexpr int BUTTONS = 4;   // number of view buttons: 0 Top, 1 Front, 2 Side, 3 Perspective

    // ---- HUD SETUP: load the sprite shader, the label images and the quad ----
    void init(const std::string& shaderDir, const std::string& imageDir)
    {
        shader = new Shader((shaderDir + "/sprite.vert").c_str(), (shaderDir + "/sprite.frag").c_str());   // the sprite shader
        const char* files[BUTTONS] = { "top.png", "front.png", "side.png", "perspective.png" };            // button label image files
        for (int i = 0; i < BUTTONS; i++) labels[i] = loadTexture(imageDir + "/" + files[i], false);       // load each label
        white = loadTexture(imageDir + "/white.png", false);   // plain white image, tinted for the border and fill

        // The quad, as in learnopengl's SpriteRenderer::initRenderData: position and texture
        // coordinates, two triangles.
        float vertices[] = {
            // x     y     u     v
            0.0f, 1.0f, 0.0f, 1.0f,   // triangle 1
            1.0f, 0.0f, 1.0f, 0.0f,
            0.0f, 0.0f, 0.0f, 0.0f,

            0.0f, 1.0f, 0.0f, 1.0f,   // triangle 2
            1.0f, 1.0f, 1.0f, 1.0f,
            1.0f, 0.0f, 1.0f, 0.0f
        };
        unsigned int vbo;                                                // vertex buffer id
        glGenVertexArrays(1, &quadVAO);                                  // create the VAO (remembers the layout)
        glGenBuffers(1, &vbo);                                           // create the VBO (holds the vertices)
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);   // copy the vertices to the GPU
        glBindVertexArray(quadVAO);
        glEnableVertexAttribArray(0);                                    // attribute 0 = vec4 (position xy, texcoords uv)
        glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);                                // unbind
        glBindVertexArray(0);
    }

    // Button click test: the button under window point (x, y), or -1.
    int hit(double x, double y, int winW) const
    {
        for (int i = 0; i < BUTTONS; i++)                                // each button
        {
            glm::vec2 p = buttonPos(i, winW);                            // its top-left corner
            if (x >= p.x && x <= p.x + W && y >= p.y && y <= p.y + H) return i;   // the point is inside it
        }
        return -1;                                                       // no button there
    }

    // ---- DRAW HUD BUTTONS ----
    // winW / winH: window size in screen coordinates (the same units as the mouse position).
    void draw(int winW, int winH, int active)
    {
        glDisable(GL_DEPTH_TEST);                                        // draw over everything
        glEnable(GL_BLEND);                                              // transparency on
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);               // normal alpha blending
        shader->use();
        shader->setMat4("projection", glm::ortho(0.0f, (float)winW, (float)winH, 0.0f, -1.0f, 1.0f));   // 2D, in pixels, y down
        shader->setInt("image", 0);                                      // the image is on texture unit 0
        for (int i = 0; i < BUTTONS; i++)                                // each button
        {
            glm::vec2 p = buttonPos(i, winW);                            // where it goes
            drawSprite(white, p - glm::vec2(1.0f), glm::vec2(W, H) + glm::vec2(2.0f), glm::vec3(0.75f));   // border (light grey, 1 px)
            // button fill colour: blood red for the active view, else dark grey
            drawSprite(white, p, glm::vec2(W, H), i == active ? glm::vec3(0.55f, 0.06f, 0.06f) : glm::vec3(0.06f, 0.07f, 0.08f));
            drawSprite(labels[i], p, glm::vec2(W, H), i == active ? glm::vec3(1.0f) : glm::vec3(0.8f));   // label text: white, or light grey
        }
        glBindVertexArray(0);
        glDisable(GL_BLEND);                                             // back to normal 3D drawing
        glEnable(GL_DEPTH_TEST);
    }

private:
    static constexpr float W = 200.0f, H = 40.0f;   // button size = label image size, in pixels
    static constexpr float GAP = 8.0f, TOP = 12.0f;  // space between buttons; distance from the window's top edge
    Shader* shader = nullptr;                        // the sprite shader
    unsigned int labels[BUTTONS] = {}, white = 0, quadVAO = 0;   // label textures, white texture, quad VAO

    // Button position: the buttons in a row, centred at the top of the window.
    static glm::vec2 buttonPos(int i, int winW)
    {
        float total = BUTTONS * W + (BUTTONS - 1) * GAP;                 // width of the whole row
        return glm::vec2((winW - total) * 0.5f + i * (W + GAP), TOP);   // button i's top-left corner
    }

    // learnopengl's SpriteRenderer::DrawSprite, without rotation: one textured, tinted rectangle.
    void drawSprite(unsigned int texture, glm::vec2 position, glm::vec2 size, glm::vec3 color)
    {
        glm::mat4 model = glm::translate(glm::mat4(1.0f), glm::vec3(position, 0.0f));   // move to its position
        model = glm::scale(model, glm::vec3(size, 1.0f));                              // stretch the 1x1 quad to its size
        shader->setMat4("model", model);
        shader->setVec3("spriteColor", color);                                         // its tint colour
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);                                         // its image
        glBindVertexArray(quadVAO);
        glDrawArrays(GL_TRIANGLES, 0, 6);                                              // draw the two triangles
    }
};
