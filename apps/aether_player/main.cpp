// AETHER PLAYER - standalone runtime for packaged games (headless-capable).
//
//   aether_player <projectDir> <sceneRelPath> [--seconds N] [--input keys.txt] [--render dir]
//
// Without a display backend (v0.1), it runs the simulation and optionally
// records frames - useful for CI, servers and automated testing. The windowed
// shell (editor in play mode / run_game.sh) is the interactive front-end.
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

#include "engine/core/Log.h"
#include "engine/gameplay/GameRuntime.h"

using namespace aether;
namespace fs = std::filesystem;

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "usage: aether_player <projectDir> <sceneRelPath> [--seconds N] [--input k.txt] [--render outdir]\n";
        return 2;
    }
    std::string projectDir = argv[1], scenePath = argv[2];
    float seconds = 10;
    std::string inputScript, renderDir;
    for (int i = 3; i < argc; i++) {
        auto next = [&]() -> std::string { return argv[++i]; };
        if (!strcmp(argv[i], "--seconds")) seconds = atof(next().c_str());
        else if (!strcmp(argv[i], "--input")) inputScript = next();
        else if (!strcmp(argv[i], "--render")) renderDir = next();
    }
    Log::setFile(projectDir + "/Logs/game.log");
    GameRuntime rt(projectDir);
    std::string err;
    if (!rt.loadScene(scenePath, err)) {
        std::cerr << "fatal: " << err << "\n";
        return 1;
    }
    rt.startPlay();

    std::map<float, std::string> events;
    if (!inputScript.empty()) {
        std::ifstream f(inputScript);
        std::string line;
        while (std::getline(f, line)) {
            std::istringstream ss(line);
            float t;
            std::string key;
            if (ss >> t >> key) events[t] = key;
        }
    }
    if (!renderDir.empty()) fs::create_directories(renderDir);

    const float dt = 1.0f / 60.0f;
    int frames = int(seconds / dt);
    GameInput gi;
    for (int f = 0; f < frames; f++) {
        float t = f * dt;
        for (auto& [et, key] : events)
            if (t >= et && t < et + dt) gi.keys.keys[key] = true;
        rt.tick(dt, &gi);
        if (t + dt >= std::floor(t)) gi.keys.keys.clear();
        if (!renderDir.empty() && f % 6 == 0) {
            Vec3 camPos(0, 12, 30);
            if (rt.possessedCharacter()) {
                Entity* p = rt.scene().getEntity(rt.possessedCharacter());
                if (p) camPos = p->transform.position + Vec3(0, 4, 10);
            }
            rt.renderer().framebuffer().resize(640, 360);
            Mat4 view = Mat4::lookAt(camPos, camPos + Vec3(0, -0.3f, -1).normalized(), Vec3(0, 1, 0));
            Mat4 proj = Mat4::perspective(60 * 3.14159265f / 180, 640.f / 360.f, 0.1f, 4000.f);
            RenderSettings rs;
            rs.time = t;
            rt.render(view, proj, camPos, rs);
            char fn[256];
            snprintf(fn, sizeof(fn), "%s/game_%04d.png", renderDir.c_str(), f / 6);
            rt.renderer().savePNG(fn, err);
        }
    }
    auto& st = rt.renderer().lastStats();
    std::cout << "played " << seconds << "s; last frame: " << st.triangles << " tris, "
              << st.drawCalls << " draws\n";
    if (!rt.scriptError().empty()) {
        std::cerr << "script error: " << rt.scriptError() << "\n";
        return 1;
    }
    return 0;
}
