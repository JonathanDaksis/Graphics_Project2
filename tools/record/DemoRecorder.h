#pragma once
// =====================================================================================
// tools/record/DemoRecorder.h  -  RECORDING TOOL ONLY: plays a demo script through the real
// game (record_main.cpp includes src/main.cpp unchanged) and records it.
// =====================================================================================
// Every frame (after it is drawn) the recorder
//   1. reads the frame back and pipes it to ffmpeg (30 fps, H.264),
//   2. pulls 1/30 s of sound from the game's miniaudio engines into a WAV file,
//   3. runs the script for the next frame: it holds keys (W A S D, arrows) the way a player
//      would, presses keys through the game's own keyCallback, and clicks the view buttons
//      through the game's own clickAt. Nothing in the game is moved by the recorder directly.
// It also writes events.tsv (captions, keys, clicks, checks) for the video overlay.
//
// Script commands (one per line, # = comment):
//   section TEXT                 chapter label (top left of the video)
//   caption SECONDS TEXT         caption at the bottom of the video
//   wait SECONDS
//   press KEY                    one press (E, H, I, O, P, L, 1, 2, F1..F4)
//   hold KEY[+KEY] SECONDS       hold keys (W, A, S, D, LEFT, RIGHT, UP, DOWN)
//   click BUTTON                 mouse: 0 Top, 1 Front, 2 Side, 3 Perspective
//   walkto X Z                   walk there (W + arrows), around walls and furniture
//   face YAW | facepoint X Z     turn with the arrow keys (turn DEGREES: relative)
//   pitch DEGREES                look up / down with the arrow keys
//   approach OBJECT [FRACTION]   walk into OBJECT's E range (FRACTION of it) and face it
//   faceobj OBJECT               face OBJECT
//   waitint                      wait until the running interaction has finished
//   expect running|idle|scene N|xmin V|xmax V|zmin V|zmax V   a check, printed and logged
//   end

#include <glm/glm.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <queue>
#include <sstream>
#include <string>
#include <thread>
#include <typeinfo>
#include <vector>

class DemoRecorder
{
public:
    std::string outDir, ffmpeg;
    int failures = 0;

    bool load(const std::string& file)
    {
        std::ifstream in(file);
        if (!in) { std::fprintf(stderr, "[record] cannot read %s\n", file.c_str()); return false; }
        std::string line;
        int n = 0;
        while (std::getline(in, line))
        {
            n++;
            if (!line.empty() && line.back() == '\r') line.pop_back();
            size_t hash = line.find('#');
            if (hash != std::string::npos) line = line.substr(0, hash);
            std::istringstream ss(line);
            Step s;
            if (!(ss >> s.cmd)) continue;
            s.line = n;
            std::string w;
            while (ss >> w) s.args.push_back(w);
            steps.push_back(s);
        }
        std::printf("[record] %zu script steps\n", steps.size());
        return true;
    }

    // Called on every buffer swap, i.e. once per frame, after the HUD is drawn.
    void frameDone(GLFWwindow* w)
    {
        window = w;
        if (!started) start(w);
        captureVideo(w);
        captureAudio();
        pace();
        demo::frame++;
        t = (float)demo::frame / demo::FPS;
        runScript();
        logKeys();
        if (finished) glfwSetWindowShouldClose(w, true);
    }

    void close()
    {
        if (video) { _pclose(video); video = nullptr; }
        if (wav)
        {
            unsigned int data = (unsigned int)(samples * 4);
            std::fseek(wav, 0, SEEK_SET);
            writeWavHeader(data);
            std::fclose(wav);
            wav = nullptr;
        }
        if (events) { std::fclose(events); events = nullptr; }
        std::printf("[record] %lld frames (%.1f s), %d failed checks\n", demo::frame, (double)demo::frame / demo::FPS, failures);
    }

private:
    struct Step { std::string cmd; std::vector<std::string> args; int line = 0; };
    std::vector<Step> steps;
    size_t pc = 0;            // the step running now
    bool stepInit = true;     // the step has not done its first frame yet
    float stepStart = 0.0f;
    bool finished = false, started = false;
    float t = 0.0f;           // video time of the next frame
    GLFWwindow* window = nullptr;

    FILE* video = nullptr;
    FILE* wav = nullptr;
    FILE* events = nullptr;
    long long samples = 0;
    int width = 0, height = 0;
    std::vector<unsigned char> pixels;
    std::chrono::steady_clock::time_point wallStart;

    // ---------------------------------------------------------------- output files
    void start(GLFWwindow* w)
    {
        started = true;
        glfwGetFramebufferSize(w, &width, &height);
        std::string cmd = "\"\"" + ffmpeg + "\" -y -loglevel error -f rawvideo -pix_fmt rgb24 -s " + std::to_string(width) + "x" + std::to_string(height) +
                          " -r 30 -i - -vf vflip -c:v libx264 -preset veryfast -crf 14 -pix_fmt yuv420p \"" + outDir + "/gameplay.mp4\"\"";
        video = _popen(cmd.c_str(), "wb");
        if (!video) std::fprintf(stderr, "[record] could not start ffmpeg\n");
        wav = std::fopen((outDir + "/gameplay.wav").c_str(), "wb");
        if (wav) writeWavHeader(0);
        events = std::fopen((outDir + "/events.tsv").c_str(), "w");
        pixels.resize((size_t)width * height * 3);
        wallStart = std::chrono::steady_clock::now();
        std::printf("[record] %dx%d, %zu sound engines\n", width, height, demo::engines.size());
    }

    void writeWavHeader(unsigned int dataBytes)
    {
        auto u32 = [&](unsigned int v) { std::fwrite(&v, 4, 1, wav); };
        auto u16 = [&](unsigned short v) { std::fwrite(&v, 2, 1, wav); };
        std::fwrite("RIFF", 1, 4, wav); u32(36 + dataBytes); std::fwrite("WAVEfmt ", 1, 8, wav);
        u32(16); u16(1); u16(2); u32(demo::RATE); u32(demo::RATE * 4); u16(4); u16(16);
        std::fwrite("data", 1, 4, wav); u32(dataBytes);
    }

    void captureVideo(GLFWwindow* w)
    {
        int fw, fh;
        glfwGetFramebufferSize(w, &fw, &fh);
        if (fw != width || fh != height || !video) return;
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
        std::fwrite(pixels.data(), 1, pixels.size(), video);
    }

    void captureAudio()
    {
        const int n = demo::RATE / demo::FPS;
        std::vector<float> mix(n * 2, 0.0f), buf(n * 2);
        for (ma_engine* e : demo::engines)
        {
            ma_uint64 got = 0;
            std::fill(buf.begin(), buf.end(), 0.0f);
            ma_engine_read_pcm_frames(e, buf.data(), n, &got);
            for (int i = 0; i < n * 2; i++) mix[i] += buf[i];
        }
        std::vector<short> out(n * 2);
        for (int i = 0; i < n * 2; i++) out[i] = (short)std::lround(glm::clamp(mix[i], -1.0f, 1.0f) * 32767.0f);
        if (wav) std::fwrite(out.data(), 2, out.size(), wav);
        samples += n;
    }

    // Never run faster than real time: the sound files stream from disk at that speed.
    void pace()
    {
        auto due = wallStart + std::chrono::microseconds((demo::frame + 1) * 1000000LL / demo::FPS);
        std::this_thread::sleep_until(due);
    }

    // ---------------------------------------------------------------- events
    void log(const std::string& kind, const std::string& data)
    {
        if (events) { std::fprintf(events, "%.3f\t%s\t%s\n", t, kind.c_str(), data.c_str()); std::fflush(events); }
    }

    bool prevKeys[GLFW_KEY_LAST + 1] = {};
    void logKeys()
    {
        for (int k : { GLFW_KEY_W, GLFW_KEY_A, GLFW_KEY_S, GLFW_KEY_D, GLFW_KEY_LEFT, GLFW_KEY_RIGHT, GLFW_KEY_UP, GLFW_KEY_DOWN })
        {
            if (demo::keys[k] != prevKeys[k]) log(demo::keys[k] ? "down" : "up", keyName(k));
            prevKeys[k] = demo::keys[k];
        }
    }

    static int keyCode(const std::string& s)
    {
        static const std::map<std::string, int> named = {
            { "LEFT", GLFW_KEY_LEFT }, { "RIGHT", GLFW_KEY_RIGHT }, { "UP", GLFW_KEY_UP }, { "DOWN", GLFW_KEY_DOWN },
            { "F1", GLFW_KEY_F1 }, { "F2", GLFW_KEY_F2 }, { "F3", GLFW_KEY_F3 }, { "F4", GLFW_KEY_F4 }, { "ESC", GLFW_KEY_ESCAPE } };
        auto it = named.find(s);
        if (it != named.end()) return it->second;
        if (s.size() == 1 && std::isalnum((unsigned char)s[0])) return std::toupper((unsigned char)s[0]);   // GLFW: 'A'..'Z', '0'..'9'
        return -1;
    }
    static std::string keyName(int k)
    {
        switch (k)
        {
        case GLFW_KEY_LEFT: return "LEFT"; case GLFW_KEY_RIGHT: return "RIGHT";
        case GLFW_KEY_UP: return "UP"; case GLFW_KEY_DOWN: return "DOWN";
        case GLFW_KEY_F1: return "F1"; case GLFW_KEY_F2: return "F2"; case GLFW_KEY_F3: return "F3"; case GLFW_KEY_F4: return "F4";
        default: return std::string(1, (char)k);
        }
    }

    std::string rest(const Step& s, size_t from)
    {
        std::string r;
        for (size_t i = from; i < s.args.size(); i++) r += (i > from ? " " : "") + s.args[i];
        return r;
    }

    void check(bool ok, const std::string& what)
    {
        if (!ok) failures++;
        std::printf("[check] %s: %s\n", ok ? "OK  " : "FAIL", what.c_str());
        log("check", std::string(ok ? "OK" : "FAIL") + "\t" + what);
    }

    // ---------------------------------------------------------------- script
    void next() { pc++; stepInit = true; }

    void runScript()
    {
        for (int k : { GLFW_KEY_W, GLFW_KEY_A, GLFW_KEY_S, GLFW_KEY_D, GLFW_KEY_LEFT, GLFW_KEY_RIGHT, GLFW_KEY_UP, GLFW_KEY_DOWN })
            demo::keys[k] = false;
        // Instant steps run in the same frame; a step that takes time returns.
        for (int guard = 0; guard < 1000; guard++)
        {
            if (pc >= steps.size()) { finished = true; return; }
            Step& s = steps[pc];
            bool first = stepInit;
            if (first) { stepInit = false; stepStart = t; }
            float elapsed = t - stepStart;
            if (!runStep(s, first, elapsed)) return;   // still running
            next();
        }
    }

    float num(const Step& s, size_t i, float def = 0.0f) { return i < s.args.size() ? (float)std::atof(s.args[i].c_str()) : def; }

    // Returns true when the step is done.
    bool runStep(Step& s, bool first, float elapsed)
    {
        const std::string& c = s.cmd;
        if (c == "end") { finished = true; return false; }
        if (c == "section") { log("section", rest(s, 0)); std::printf("[record] %.1fs  == %s\n", t, rest(s, 0).c_str()); return true; }
        if (c == "caption") { log("caption", s.args.empty() ? "3" : s.args[0] + "\t" + rest(s, 1)); return true; }
        if (c == "wait") return elapsed >= num(s, 0);
        if (c == "press")
        {
            int k = keyCode(s.args.at(0));
            keyCallback(window, k, 0, GLFW_PRESS, 0);
            log("tap", s.args[0]);
            return true;
        }
        if (c == "hold")
        {
            if (elapsed + 1e-4f >= num(s, 1)) return true;
            std::stringstream ks(s.args.at(0));
            std::string k;
            while (std::getline(ks, k, '+')) demo::keys[keyCode(k)] = true;
            return false;
        }
        if (c == "click")
        {
            int i = (int)num(s, 0);
            int winW, winH;
            glfwGetWindowSize(window, &winW, &winH);
            // Button centre (render/Hud.h: 4 buttons, 200 x 40, gap 8, 12 from the top, centred).
            float x = (winW - (4 * 200.0f + 3 * 8.0f)) * 0.5f + i * 208.0f + 100.0f, y = 32.0f;
            const float travel = 0.7f;
            if (first) log("cursor", std::to_string(x) + "\t" + std::to_string(y) + "\t" + std::to_string(travel));
            if (elapsed + 1e-4f < travel) return false;
            if (elapsed - travel < 1e-4f) { clickAt(window, x, y); log("click", std::to_string(x) + "\t" + std::to_string(y)); }
            return elapsed >= travel + 0.3f;
        }
        if (c == "walkto")
        {
            if (first) { plan(glm::vec2(num(s, 0), num(s, 1))); }
            return follow(elapsed, num(s, 2, 25.0f));
        }
        if (c == "face") return turnTo(num(s, 0), elapsed);
        if (c == "turn")
        {
            if (first) turnGoal = game.player.yaw + num(s, 0);
            return turnTo(turnGoal, elapsed);
        }
        if (c == "facepoint")
        {
            glm::vec2 d = glm::vec2(num(s, 0), num(s, 1)) - glm::vec2(game.player.feet.x, game.player.feet.z);
            return turnTo(glm::degrees(std::atan2(d.y, d.x)), elapsed);
        }
        if (c == "pitch") return pitchTo(num(s, 0), elapsed);
        if (c == "faceobj")
        {
            Interactable* o = object(s.args.at(0));
            if (!o) return true;
            glm::vec3 d = o->position - game.player.feet;
            return turnTo(glm::degrees(std::atan2(d.z, d.x)), elapsed);
        }
        if (c == "approach")
        {
            Interactable* o = object(s.args.at(0));
            if (!o) return true;
            if (first)
            {
                approachPhase = 0;
                glm::vec2 spot;
                if (!spotFor(o, num(s, 1, 0.55f), spot)) { check(false, "no spot in range of " + s.args[0]); return true; }
                plan(spot);
            }
            if (approachPhase == 0) { if (follow(elapsed, 25.0f)) { approachPhase = 1; turnStart = elapsed; } return false; }
            glm::vec3 d = o->position - game.player.feet;
            return turnTo(glm::degrees(std::atan2(d.z, d.x)), elapsed - turnStart);
        }
        if (c == "waitint")
        {
            if (game.interaction.running()) { idleSince = -1.0f; return false; }
            if (idleSince < 0.0f) idleSince = elapsed;
            return elapsed - idleSince >= 0.3f;
        }
        if (c == "dump")
        {
            Scene& sc = *game.scenes[game.current];
            Bounds b = sc.bounds();
            std::printf("[dump] scene %d bounds x %.2f..%.2f z %.2f..%.2f, player (%.2f, %.2f) yaw %.0f\n", game.current + 1,
                        b.minX, b.maxX, b.minZ, b.maxZ, game.player.feet.x, game.player.feet.z, game.player.yaw);
            for (Interactable* o : sc.interactables())
                std::printf("[dump]   %-14s at (%.2f, %.2f, %.2f) range %.1f angle %.0f\n", typeName(o).c_str(),
                            o->position.x, o->position.y, o->position.z, o->range, o->maxAngleDeg);
            return true;
        }
        if (c == "expect")
        {
            // E and 1 / 2 take effect in the game's next frame: check one frame later.
            if (first) return false;
            const std::string& what = s.args.at(0);
            bool hasArg = what == "scene" || what == "started" || what == "room" || what[0] == 'x' || what[0] == 'z';
            std::string label = rest(s, hasArg ? 2 : 1);
            glm::vec3 f = game.player.feet;
            if (what == "running") check(game.interaction.running(), label);
            else if (what == "started")   // that very object runs (not just any)
            {
                const Interactable* o = game.interaction.current();
                std::string got = o ? typeName(o) : "nothing";
                check(got == s.args.at(1), label + (got == s.args.at(1) ? "" : " (started " + got + ")"));
            }
            else if (what == "room") check(room(f) == (int)num(s, 1), label);
            else if (what == "idle") check(!game.interaction.running(), label);
            else if (what == "scene") check(game.current + 1 == (int)num(s, 1), label);
            else if (what == "xmin") check(f.x >= num(s, 1), label + " (x = " + std::to_string(f.x) + ")");
            else if (what == "xmax") check(f.x <= num(s, 1), label + " (x = " + std::to_string(f.x) + ")");
            else if (what == "zmin") check(f.z >= num(s, 1), label + " (z = " + std::to_string(f.z) + ")");
            else if (what == "zmax") check(f.z <= num(s, 1), label + " (z = " + std::to_string(f.z) + ")");
            return true;
        }
        std::fprintf(stderr, "[record] line %d: unknown command %s\n", s.line, c.c_str());
        return true;
    }
    int approachPhase = 0;
    float turnGoal = 0.0f;
    float turnStart = 0.0f, idleSince = -1.0f;

    // ---------------------------------------------------------------- objects
    static std::string typeName(const Interactable* o)
    {
        std::string name = typeid(*o).name();
        while (!name.empty() && std::isdigit((unsigned char)name[0])) name.erase(0, 1);
        return name;
    }
    Interactable* object(const std::string& name)
    {
        for (Interactable* o : game.scenes[game.current]->interactables())
            if (typeName(o) == name) return o;
        std::fprintf(stderr, "[record] no object %s in scene %d\n", name.c_str(), game.current + 1);
        return nullptr;
    }
    int room(glm::vec3 p)
    {
        auto* corridor = dynamic_cast<Scene1Corridor*>(game.scenes[game.current]);
        return corridor ? corridor->roomAt(p) : 0;
    }

    // A floor spot `fraction` of o's range away, from which E (facing it) picks o, and that is
    // the shortest walk from here.
    bool spotFor(Interactable* o, float fraction, glm::vec2& best)
    {
        buildGrid();
        std::vector<float> dist = distancesFrom(glm::vec2(game.player.feet.x, game.player.feet.z));
        float bestCost = 1e9f;
        for (float margin : { 0.6f, 0.3f, 0.0f })
        {
        for (float f : { fraction, fraction - 0.15f, fraction + 0.15f, 0.35f })
            for (int a = 0; a < 48; a++)
            {
                float ang = a * 6.2831853f / 48.0f;
                glm::vec3 p(o->position.x + std::cos(ang) * o->range * f, 0.0f, o->position.z + std::sin(ang) * o->range * f);
                int cell = cellOf(glm::vec2(p.x, p.z));
                if (cell < 0 || !comfy[cell] || dist[cell] >= 1e8f) continue;
                if (room(p) != room(o->position)) continue;
                if (!picks(o, p, margin)) continue;
                if (dist[cell] < bestCost) { bestCost = dist[cell]; best = glm::vec2(p.x, p.z); }
            }
        if (bestCost < 1e9f) return true;
        }
        return false;
    }
    // Interaction::pick from there, facing o, would choose o.
    // margin: o must win clearly (another object qualifying from up to `margin` metres
    // further, or `margin` x 20 degrees wider, also rules the spot out), because she stops
    // within ~0.3 m of the spot, not on it.
    bool picks(Interactable* o, glm::vec3 at, float margin = 0.0f)
    {
        glm::vec3 facing = o->position - at; facing.y = 0.0f; facing = glm::normalize(facing);
        float mine = glm::length(glm::vec2(o->position.x - at.x, o->position.z - at.z));
        for (Interactable* q : game.scenes[game.current]->interactables())
        {
            if (q == o) continue;
            glm::vec3 to = q->position - at; to.y = 0.0f;
            float d = glm::length(to);
            if (d > q->range + margin || d < 1e-4f || room(q->position) != room(at)) continue;
            if (glm::dot(facing, to / d) < std::cos(glm::radians(q->maxAngleDeg + margin * 20.0f))) continue;
            if (d <= mine + margin) return false;
        }
        return true;
    }

    // ---------------------------------------------------------------- walking
    static constexpr float CELL = 0.1f;
    Bounds gb{};
    int gw = 0, gh = 0;
    std::vector<char> ok, comfy;
    std::vector<glm::vec2> path;
    size_t progress = 0;
    float stuckTime = 0.0f, lastRemaining = 1e9f;
    int replans = 0;
    glm::vec2 goal{ 0.0f };
    bool reachable = true;

    int cellOf(glm::vec2 p) const
    {
        int i = (int)std::floor((p.x - gb.minX) / CELL), j = (int)std::floor((p.y - gb.minZ) / CELL);
        return (i < 0 || j < 0 || i >= gw || j >= gh) ? -1 : j * gw + i;
    }
    glm::vec2 centre(int c) const { return glm::vec2(gb.minX + (c % gw + 0.5f) * CELL, gb.minZ + (c / gw + 0.5f) * CELL); }

    void buildGrid()
    {
        const Scene& scene = *game.scenes[game.current];
        gb = scene.bounds();
        gw = (int)std::ceil((gb.maxX - gb.minX) / CELL);
        gh = (int)std::ceil((gb.maxZ - gb.minZ) / CELL);
        ok.assign(gw * gh, 0);
        comfy.assign(gw * gh, 0);
        for (int c = 0; c < gw * gh; c++) { glm::vec2 p = centre(c); ok[c] = Player::canStand(scene, p.x, p.y); }
        for (int c = 0; c < gw * gh; c++)
        {
            if (!ok[c]) continue;
            glm::vec2 p = centre(c);
            bool all = true;
            for (glm::vec2 d : { glm::vec2(0.2f, 0), glm::vec2(-0.2f, 0), glm::vec2(0, 0.2f), glm::vec2(0, -0.2f) })
                if (!Player::canStand(scene, p.x + d.x, p.y + d.y)) all = false;
            comfy[c] = all;
        }
    }

    int nearestOk(glm::vec2 p)
    {
        int best = -1;
        float bd = 1e9f;
        for (int c = 0; c < gw * gh; c++)
            if (ok[c]) { float d = glm::length(centre(c) - p); if (d < bd) { bd = d; best = c; } }
        return best;
    }

    // Dijkstra over the grid; cells close to a wall or furniture cost more, so paths keep clear.
    std::vector<float> distancesFrom(glm::vec2 from, std::vector<int>* parent = nullptr)
    {
        std::vector<float> dist(gw * gh, 1e9f);
        if (parent) parent->assign(gw * gh, -1);
        int s = cellOf(from);
        if (s < 0 || !ok[s]) s = nearestOk(from);
        if (s < 0) return dist;
        using QE = std::pair<float, int>;
        std::priority_queue<QE, std::vector<QE>, std::greater<QE>> q;
        dist[s] = 0.0f; q.push({ 0.0f, s });
        while (!q.empty())
        {
            auto [d, c] = q.top(); q.pop();
            if (d > dist[c]) continue;
            int ci = c % gw, cj = c / gw;
            for (int dj = -1; dj <= 1; dj++)
                for (int di = -1; di <= 1; di++)
                {
                    if (!di && !dj) continue;
                    int ni = ci + di, nj = cj + dj;
                    if (ni < 0 || nj < 0 || ni >= gw || nj >= gh) continue;
                    int n = nj * gw + ni;
                    if (!ok[n]) continue;
                    if (di && dj && (!ok[cj * gw + ni] || !ok[nj * gw + ci])) continue;   // no corner cutting
                    float step = (di && dj ? 1.414f : 1.0f) * CELL * (comfy[n] ? 1.0f : 4.0f);
                    if (d + step < dist[n]) { dist[n] = d + step; if (parent) (*parent)[n] = c; q.push({ dist[n], n }); }
                }
        }
        return dist;
    }

    void plan(glm::vec2 to)
    {
        goal = to;
        buildGrid();
        std::vector<int> parent;
        glm::vec2 from(game.player.feet.x, game.player.feet.z);
        std::vector<float> dist = distancesFrom(from, &parent);
        int g = cellOf(to);
        if (g < 0 || dist[g] >= 1e8f)
        {   // the goal itself is not walkable: the reachable cell nearest to it
            float bd = 1e9f;
            for (int c = 0; c < gw * gh; c++)
                if (dist[c] < 1e8f) { float d = glm::length(centre(c) - to); if (d < bd) { bd = d; g = c; } }
        }
        reachable = g >= 0 && glm::length(centre(g) - to) < 0.3f;
        path.clear();
        for (int c = g; c >= 0 && !parent.empty(); c = parent[c]) path.push_back(centre(c));
        std::reverse(path.begin(), path.end());
        if (!path.empty() && cellOf(to) == g) path.back() = to;
        progress = 0; stuckTime = 0.0f; lastRemaining = 1e9f;
    }

    // One frame of walking the planned path; true when there.
    bool follow(float elapsed, float timeout)
    {
        glm::vec2 me(game.player.feet.x, game.player.feet.z);
        // The goal is behind a closed door (horror slams them): stand and wait until it opens.
        if (!reachable && elapsed < 10.0f)
        {
            if (demo::frame % 3 == 0) plan(goal);
            if (!reachable) return false;
        }
        if (path.empty()) return true;
        // Closest point on the path from where we are (only forwards).
        size_t bestI = progress;
        float bd = 1e9f;
        for (size_t i = progress; i < std::min(path.size(), progress + 12); i++)
        {
            float d = glm::length(path[i] - me);
            if (d < bd) { bd = d; bestI = i; }
        }
        progress = bestI;
        float remaining = glm::length(path.back() - me);
        size_t carrot = std::min(path.size() - 1, progress + 5);
        glm::vec2 aim = path[carrot] - me;
        if (glm::length(aim) < 0.05f) aim = path.back() - me;

        // Stuck (pushed against something): plan again from here.
        if (remaining < lastRemaining - 0.01f) { lastRemaining = remaining; stuckTime = 0.0f; }
        else stuckTime += 1.0f / demo::FPS;
        if (stuckTime > 1.2f && replans < 4) { replans++; plan(goal); return false; }

        // There (she coasts ~0.2 m after W is let go), or pushed against something for good.
        if (remaining < 0.3f || elapsed > timeout || (replans >= 4 && stuckTime > 1.5f))
        {
            if (elapsed > timeout) std::printf("[record] walk timed out %.2f m short of (%.2f, %.2f)\n", remaining, goal.x, goal.y);
            replans = 0;
            return true;
        }
        float want = glm::degrees(std::atan2(aim.y, aim.x));
        float diff = steer(want);
        if (std::abs(diff) < 35.0f && remaining > 0.3f) demo::keys[GLFW_KEY_W] = true;
        return false;
    }

    // ---------------------------------------------------------------- turning
    float lastYaw = 0.0f, lastPitch = 0.0f;
    static float wrap(float a) { while (a > 180.0f) a -= 360.0f; while (a < -180.0f) a += 360.0f; return a; }

    // Presses LEFT / RIGHT towards `want`; lets go early, as the turn eases out (Player blends
    // its turn rate at 12 per second). Returns the angle still to turn.
    float steer(float want)
    {
        float yaw = game.player.yaw;
        float rate = wrap(yaw - lastYaw) * demo::FPS;
        lastYaw = yaw;
        float diff = wrap(want - yaw);
        float coast = (rate * diff > 0.0f) ? std::abs(rate) / 12.0f : 0.0f;
        if (std::abs(diff) > coast + 1.0f) demo::keys[diff > 0.0f ? GLFW_KEY_RIGHT : GLFW_KEY_LEFT] = true;
        return diff;
    }
    bool turnTo(float want, float elapsed)
    {
        float rate = std::abs(wrap(game.player.yaw - lastYaw)) * demo::FPS;
        float diff = steer(want);
        return (std::abs(diff) < 3.0f && rate < 4.0f && elapsed > 0.1f) || elapsed > 6.0f;
    }
    bool pitchTo(float want, float elapsed)
    {
        float p = game.player.pitch;
        float rate = (p - lastPitch) * demo::FPS;
        lastPitch = p;
        float diff = want - p;
        float coast = (rate * diff > 0.0f) ? std::abs(rate) / 12.0f : 0.0f;
        if (std::abs(diff) > coast + 1.0f) demo::keys[diff > 0.0f ? GLFW_KEY_UP : GLFW_KEY_DOWN] = true;
        return (std::abs(diff) < 3.0f && std::abs(rate) < 4.0f && elapsed > 0.1f) || elapsed > 5.0f;
    }
};
