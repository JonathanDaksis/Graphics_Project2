#pragma once
// =====================================================================================
// tools/record/DemoHooks.h  -  RECORDING TOOL ONLY (target hospital_record), not the game.
// =====================================================================================
// record_main.cpp compiles the game's own src/main.cpp unchanged. Before it does, this
// header swaps a few library calls for versions the recorder controls:
//   glfwGetKey        held keys come from the demo script (W A S D, arrows)
//   glfwGetTime       a fixed 30 fps clock: frame n is at n / 30 seconds
//   glfwSwapBuffers   after each frame: save the frame and its sound, run the script
//   glfwCreateWindow  the window stays hidden (frames are read back with glReadPixels)
//   glfwSwapInterval  no vsync wait
//   ma_engine_init    each sound engine runs without an audio device; the recorder pulls
//                     exactly one frame's worth of sound from it per video frame, so the
//                     sound is in step with the picture and nothing else on the PC is heard.

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include "miniaudio.h"
#include <vector>

namespace demo
{
    constexpr int FPS = 30;
    constexpr int RATE = 48000;   // audio samples per second (stereo)

    inline bool keys[GLFW_KEY_LAST + 1] = {};
    inline long long frame = 0;
    inline void (*onSwap)(GLFWwindow*) = nullptr;
    inline std::vector<ma_engine*> engines;

    inline int getKey(GLFWwindow*, int key) { return (key >= 0 && key <= GLFW_KEY_LAST && keys[key]) ? GLFW_PRESS : GLFW_RELEASE; }
    inline double getTime() { return (double)frame / FPS; }
    inline void swapBuffers(GLFWwindow* w)
    {
        if (onSwap) onSwap(w);
        glfwSwapBuffers(w);
    }
    inline GLFWwindow* createWindow(int w, int h, const char* title, GLFWmonitor* m, GLFWwindow* share)
    {
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        return glfwCreateWindow(w, h, title, m, share);
    }
    inline void swapInterval(int) { glfwSwapInterval(0); }
    inline ma_result engineInit(const ma_engine_config* cfg, ma_engine* e)
    {
        ma_engine_config c = cfg ? *cfg : ma_engine_config_init();
        c.noDevice = MA_TRUE;
        c.channels = 2;
        c.sampleRate = RATE;
        ma_result r = ma_engine_init(&c, e);
        if (r == MA_SUCCESS) engines.push_back(e);
        return r;
    }
}

#define glfwGetKey demo::getKey
#define glfwGetTime demo::getTime
#define glfwSwapBuffers demo::swapBuffers
#define glfwCreateWindow demo::createWindow
#define glfwSwapInterval demo::swapInterval
#define ma_engine_init demo::engineInit
