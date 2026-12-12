// =====================================================================================
// tools/record/record_main.cpp  -  RECORDING TOOL ONLY (target hospital_record).
// =====================================================================================
// Builds the real game (src/main.cpp, unchanged) with the hooks of DemoHooks.h, and plays a
// demo script through it while recording the picture and the sound:
//
//   hospital_record --demo tools/record/demo.txt --out <folder> --ffmpeg <ffmpeg.exe>
//
// Writes <folder>/gameplay.mp4 (30 fps), gameplay.wav and events.tsv; tools/record/make_video.py
// adds the title cards, captions and key overlay.

#include "DemoHooks.h"

#define main hospitalMain
#include "main.cpp"
#undef main

#include "DemoRecorder.h"

static DemoRecorder recorder;

int main(int argc, char** argv)
{
    std::string script, out = ".", ffmpeg = "ffmpeg";
    std::vector<char*> pass = { argv[0] };
    for (int i = 1; i < argc; i++)
    {
        std::string a = argv[i];
        if (a == "--demo" && i + 1 < argc) script = argv[++i];
        else if (a == "--out" && i + 1 < argc) out = argv[++i];
        else if (a == "--ffmpeg" && i + 1 < argc) ffmpeg = argv[++i];
        else pass.push_back(argv[i]);
    }
    if (script.empty() || !recorder.load(script)) { std::fprintf(stderr, "usage: hospital_record --demo script.txt --out dir --ffmpeg ffmpeg.exe\n"); return 2; }
    recorder.outDir = out;
    recorder.ffmpeg = ffmpeg;
    demo::onSwap = [](GLFWwindow* w) { recorder.frameDone(w); };
    int result = hospitalMain((int)pass.size(), pass.data());
    recorder.close();
    return result != 0 ? result : (recorder.failures ? 1 : 0);
}
