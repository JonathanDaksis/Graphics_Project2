#pragma once
// On-screen view buttons (Member A): Top, Front, Side, Perspective along the top of the window.
//
// Drawn last, over the scene, with the depth test off and alpha blending on. Everything is
// flat rectangles in window pixels (x right, y down): the buttons, their borders, and the
// labels, which use a small built-in 5 x 7 pixel font (each lit font pixel is a little square),
// so no font file or library is needed. The active view's button is highlighted.
// hit() turns a mouse click into a button index, so a click works like the key.

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <iostream>
#include <string>
#include <vector>

class Hud
{
public:
    static constexpr int BUTTONS = 4;   // 0 Top, 1 Front, 2 Side, 3 Perspective

    void init()
    {
        const char* vs = R"(#version 330 core
layout (location = 0) in vec2 aPos;   // window pixels, y down
uniform vec2 screen;
void main() { gl_Position = vec4(aPos.x / screen.x * 2.0 - 1.0, 1.0 - aPos.y / screen.y * 2.0, 0.0, 1.0); })";
        const char* fs = R"(#version 330 core
out vec4 FragColor;
uniform vec4 color;
void main() { FragColor = color; })";
        program = glCreateProgram();
        GLuint v = compile(GL_VERTEX_SHADER, vs), f = compile(GL_FRAGMENT_SHADER, fs);
        glAttachShader(program, v);
        glAttachShader(program, f);
        glLinkProgram(program);
        glDeleteShader(v);
        glDeleteShader(f);
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glBindVertexArray(0);
    }

    // The button under window point (x, y), or -1.
    int hit(double x, double y, int winW) const
    {
        for (int i = 0; i < BUTTONS; i++)
        {
            Rect r = button(i, winW);
            if (x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h) return i;
        }
        return -1;
    }

    // winW / winH: window size in screen coordinates (the same units as the mouse position).
    void draw(int winW, int winH, int active)
    {
        std::vector<float> fill, lit, border, text, activeText;
        for (int i = 0; i < BUTTONS; i++)
        {
            Rect r = button(i, winW);
            rect(i == active ? lit : fill, r.x, r.y, r.w, r.h);
            // A 1-pixel frame.
            rect(border, r.x, r.y, r.w, 1); rect(border, r.x, r.y + r.h - 1, r.w, 1);
            rect(border, r.x, r.y, 1, r.h); rect(border, r.x + r.w - 1, r.y, 1, r.h);
            label(i == active ? activeText : text, LABELS[i], r.x + PAD, r.y + PAD);
        }

        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(program);
        glUniform2f(glGetUniformLocation(program, "screen"), (float)winW, (float)winH);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        drawBatch(fill, glm::vec4(0.04f, 0.05f, 0.06f, 0.70f));
        drawBatch(lit, glm::vec4(0.55f, 0.06f, 0.06f, 0.90f));     // the active view: blood red
        drawBatch(border, glm::vec4(0.85f, 0.85f, 0.85f, 0.55f));
        drawBatch(text, glm::vec4(0.80f, 0.82f, 0.82f, 1.0f));
        drawBatch(activeText, glm::vec4(1.0f, 1.0f, 1.0f, 1.0f));
        glBindVertexArray(0);
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
    }

private:
    struct Rect { float x, y, w, h; };
    static constexpr float SCALE = 2.0f;   // window pixels per font pixel
    static constexpr float PAD = 10.0f, GAP = 8.0f, TOP = 12.0f;
    static constexpr const char* LABELS[BUTTONS] = { "F1 TOP", "F2 FRONT", "F3 SIDE", "F4 PERSPECTIVE" };
    GLuint program = 0, vao = 0, vbo = 0;

    static float textWidth(const std::string& s) { return s.size() * 6.0f * SCALE - SCALE; }   // 5 wide + 1 gap

    // Buttons sized to their labels, in a row centred at the top of the window.
    static Rect button(int i, int winW)
    {
        float total = GAP * (BUTTONS - 1);
        for (int k = 0; k < BUTTONS; k++) total += textWidth(LABELS[k]) + 2 * PAD;
        float x = (winW - total) * 0.5f;
        for (int k = 0; k < i; k++) x += textWidth(LABELS[k]) + 2 * PAD + GAP;
        return { x, TOP, textWidth(LABELS[i]) + 2 * PAD, 7 * SCALE + 2 * PAD };
    }

    static void rect(std::vector<float>& v, float x, float y, float w, float h)
    {
        v.insert(v.end(), { x, y, x + w, y, x + w, y + h, x + w, y + h, x, y + h, x, y });
    }

    // 5 x 7 glyphs, one byte per row, top row first; bit 4 = the left column.
    static const unsigned char* glyph(char c)
    {
        static const unsigned char T[7] = { 31, 4, 4, 4, 4, 4, 4 }, O[7] = { 14, 17, 17, 17, 17, 17, 14 },
            P[7] = { 30, 17, 17, 30, 16, 16, 16 }, F[7] = { 31, 16, 16, 30, 16, 16, 16 },
            R[7] = { 30, 17, 17, 30, 20, 18, 17 }, N[7] = { 17, 25, 21, 19, 17, 17, 17 },
            S[7] = { 15, 16, 16, 14, 1, 1, 30 }, I[7] = { 14, 4, 4, 4, 4, 4, 14 },
            D[7] = { 30, 17, 17, 17, 17, 17, 30 }, E[7] = { 31, 16, 16, 30, 16, 16, 31 },
            C[7] = { 14, 17, 16, 16, 16, 17, 14 }, V[7] = { 17, 17, 17, 17, 17, 10, 4 },
            One[7] = { 4, 12, 4, 4, 4, 4, 14 }, Two[7] = { 14, 17, 1, 2, 4, 8, 31 },
            Three[7] = { 30, 1, 1, 14, 1, 1, 30 }, Four[7] = { 2, 6, 10, 18, 31, 2, 2 };
        switch (c)
        {
        case 'T': return T; case 'O': return O; case 'P': return P; case 'F': return F;
        case 'R': return R; case 'N': return N; case 'S': return S; case 'I': return I;
        case 'D': return D; case 'E': return E; case 'C': return C; case 'V': return V;
        case '1': return One; case '2': return Two; case '3': return Three; case '4': return Four;
        default: return nullptr;   // space
        }
    }

    static void label(std::vector<float>& v, const std::string& s, float x, float y)
    {
        for (char c : s)
        {
            if (const unsigned char* g = glyph(c))
                for (int row = 0; row < 7; row++)
                    for (int col = 0; col < 5; col++)
                        if (g[row] & (16 >> col)) rect(v, x + col * SCALE, y + row * SCALE, SCALE, SCALE);
            x += 6.0f * SCALE;
        }
    }

    void drawBatch(const std::vector<float>& v, glm::vec4 c)
    {
        if (v.empty()) return;
        glUniform4f(glGetUniformLocation(program, "color"), c.r, c.g, c.b, c.a);
        glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(v.size() / 2));
    }

    static GLuint compile(GLenum type, const char* src)
    {
        GLuint s = glCreateShader(type);
        glShaderSource(s, 1, &src, nullptr);
        glCompileShader(s);
        int ok = 0;
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) { char log[512]; glGetShaderInfoLog(s, 512, nullptr, log); std::cerr << "HUD shader: " << log << std::endl; }
        return s;
    }
};
