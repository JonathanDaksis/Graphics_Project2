#pragma once
// On-screen view buttons (Member A): Top, Front, Side, Perspective along the top of the window.
//
// Drawn like learnopengl's Breakout "Rendering Sprites": one quad (0..1) moved and sized by a
// model matrix, an orthographic projection in window pixels (y down), and a texture tinted
// by spriteColor (shaders/sprite.vert, sprite.frag). Each button is three sprites: a light
// border, a dark fill (blood red for the active view) and its label image (assets/hud/,
// white text). Drawn last, over the scene, with the depth test off; alpha blending on so the
// labels' transparent background lets the fill show through.
// hit() turns a mouse click into a button index, so a click works like the key.

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <string>

#include "render/Shader.h"
#include "model/Texture.h"

class Hud
{
public:
    static constexpr int BUTTONS = 4;   // 0 Top, 1 Front, 2 Side, 3 Perspective

    void init(const std::string& shaderDir, const std::string& imageDir)
    {
        shader = new Shader((shaderDir + "/sprite.vert").c_str(), (shaderDir + "/sprite.frag").c_str());
        const char* files[BUTTONS] = { "top.png", "front.png", "side.png", "perspective.png" };
        for (int i = 0; i < BUTTONS; i++) labels[i] = loadTexture(imageDir + "/" + files[i], false);
        white = loadTexture(imageDir + "/white.png", false);

        // The quad, as in learnopengl's SpriteRenderer::initRenderData: position and texture
        // coordinates, two triangles.
        float vertices[] = {
            0.0f, 1.0f, 0.0f, 1.0f,
            1.0f, 0.0f, 1.0f, 0.0f,
            0.0f, 0.0f, 0.0f, 0.0f,

            0.0f, 1.0f, 0.0f, 1.0f,
            1.0f, 1.0f, 1.0f, 1.0f,
            1.0f, 0.0f, 1.0f, 0.0f
        };
        unsigned int vbo;
        glGenVertexArrays(1, &quadVAO);
        glGenBuffers(1, &vbo);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
        glBindVertexArray(quadVAO);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
    }

    // The button under window point (x, y), or -1.
    int hit(double x, double y, int winW) const
    {
        for (int i = 0; i < BUTTONS; i++)
        {
            glm::vec2 p = buttonPos(i, winW);
            if (x >= p.x && x <= p.x + W && y >= p.y && y <= p.y + H) return i;
        }
        return -1;
    }

    // winW / winH: window size in screen coordinates (the same units as the mouse position).
    void draw(int winW, int winH, int active)
    {
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        shader->use();
        shader->setMat4("projection", glm::ortho(0.0f, (float)winW, (float)winH, 0.0f, -1.0f, 1.0f));
        shader->setInt("image", 0);
        for (int i = 0; i < BUTTONS; i++)
        {
            glm::vec2 p = buttonPos(i, winW);
            drawSprite(white, p - glm::vec2(1.0f), glm::vec2(W, H) + glm::vec2(2.0f), glm::vec3(0.75f));   // border
            drawSprite(white, p, glm::vec2(W, H), i == active ? glm::vec3(0.55f, 0.06f, 0.06f) : glm::vec3(0.06f, 0.07f, 0.08f));
            drawSprite(labels[i], p, glm::vec2(W, H), i == active ? glm::vec3(1.0f) : glm::vec3(0.8f));
        }
        glBindVertexArray(0);
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
    }

private:
    static constexpr float W = 200.0f, H = 40.0f;   // button size = label image size, in pixels
    static constexpr float GAP = 8.0f, TOP = 12.0f;
    Shader* shader = nullptr;
    unsigned int labels[BUTTONS] = {}, white = 0, quadVAO = 0;

    // The buttons in a row, centred at the top of the window.
    static glm::vec2 buttonPos(int i, int winW)
    {
        float total = BUTTONS * W + (BUTTONS - 1) * GAP;
        return glm::vec2((winW - total) * 0.5f + i * (W + GAP), TOP);
    }

    // learnopengl's SpriteRenderer::DrawSprite, without rotation.
    void drawSprite(unsigned int texture, glm::vec2 position, glm::vec2 size, glm::vec3 color)
    {
        glm::mat4 model = glm::translate(glm::mat4(1.0f), glm::vec3(position, 0.0f));
        model = glm::scale(model, glm::vec3(size, 1.0f));
        shader->setMat4("model", model);
        shader->setVec3("spriteColor", color);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        glBindVertexArray(quadVAO);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }
};
