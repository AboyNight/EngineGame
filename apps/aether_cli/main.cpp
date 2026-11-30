// AETHER CLI - headless tooling: render, simulate, validate, package, info.
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#ifndef _WIN32
#include <sys/stat.h>
#else
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include "engine/core/Log.h"
#include "engine/gameplay/GameRuntime.h"

using namespace aether;

namespace fs = std::filesystem;

static int cmdRender(int argc, char** argv) {
    std::string scenePath, out = "frame.png";
    int w = 960, h = 540;
    float posX = 0, posY = 8, posZ = 25, yaw = 0, pitch = -12, fov = 60;
    std::string mode = "lit", quality = "high";
    for (int i = 2; i < argc; i++) {
        auto next = [&]() -> std::string { return argv[++i]; };
        if (!strcmp(argv[i], "--scene")) scenePath = next();
        else if (!strcmp(argv[i], "--out")) out = next();
        else if (!strcmp(argv[i], "--w")) w = atoi(next().c_str());
        else if (!strcmp(argv[i], "--h")) h = atoi(next().c_str());
        else if (!strcmp(argv[i], "--pos")) sscanf(next().c_str(), "%f,%f,%f", &posX, &posY, &posZ);
        else if (!strcmp(argv[i], "--rot")) sscanf(next().c_str(), "%f,%f", &pitch, &yaw);
        else if (!strcmp(argv[i], "--fov")) fov = atof(next().c_str());
        else if (!strcmp(argv[i], "--mode")) mode = next();
        else if (!strcmp(argv[i], "--quality")) quality = next();
    }
    if (scenePath.empty()) {
        std::cerr << "usage: aether_cli render --scene <file.ascene> [--out f.png] [--w W --h H]\n"
                     "       [--pos x,y,z] [--rot pitch,yaw] [--fov d] [--mode lit|unlit|wire|materials|lighting] [--quality low|medium|high|ultra]\n";
        return 2;
    }
    std::string projectRoot = fs::path(scenePath).parent_path().parent_path().string();
    std::string sceneRel = scenePath;
    if (!projectRoot.empty() && sceneRel.rfind(projectRoot + "/", 0) == 0)
        sceneRel = sceneRel.substr(projectRoot.size() + 1);
    GameRuntime rt(projectRoot.empty() ? "." : projectRoot);
    std::string err;
    if (!rt.loadScene(sceneRel, err)) {
        std::cerr << "error: " << err << "\n";
        return 1;
    }
    RenderSettings settings;
    if (mode == "unlit") settings.mode = RenderMode::Unlit;
    else if (mode == "wire") settings.mode = RenderMode::Wireframe;
    else if (mode == "materials") settings.mode = RenderMode::Materials;
    else if (mode == "lighting") settings.mode = RenderMode::LightingOnly;
    if (quality == "low") settings.quality = QualityProfile::Low;
    else if (quality == "medium") settings.quality = QualityProfile::Medium;
    else if (quality == "ultra") settings.quality = QualityProfile::Ultra;

    rt.renderer().framebuffer().resize(w, h);
    float pitchR = pitch * 3.14159265f / 180, yawR = yaw * 3.14159265f / 180;
    Quat q = Quat::fromEuler({pitchR, yawR, 0});
    Vec3 camPos(posX, posY, posZ);
    Mat4 view = Mat4::lookAt(camPos, camPos + q.rotate(Vec3(0, 0, -1)), Vec3(0, 1, 0));
    Mat4 proj = Mat4::perspective(fov * 3.14159265f / 180, float(w) / h, 0.1f, 4000.f);
    rt.render(view, proj, camPos, settings);
    if (!rt.renderer().savePNG(fs::absolute(out).string(), err)) {
        std::cerr << "error: " << err << "\n";
        return 1;
    }
    auto& st = rt.renderer().lastStats();
    std::cout << "rendered " << out << " (" << w << "x" << h << ", " << st.triangles
              << " triangles, " << st.drawCalls << " draw calls, " << st.renderMs << " ms)\n";
    return 0;
}

static int cmdSimulate(int argc, char** argv) {
    std::string scenePath, outDir = "frames", inputScript;
    float seconds = 3;
    int w = 640, h = 360;
    for (int i = 2; i < argc; i++) {
        auto next = [&]() -> std::string { return argv[++i]; };
        if (!strcmp(argv[i], "--scene")) scenePath = next();
        else if (!strcmp(argv[i], "--seconds")) seconds = atof(next().c_str());
        else if (!strcmp(argv[i], "--out")) outDir = next();
        else if (!strcmp(argv[i], "--record")) outDir = next();
        else if (!strcmp(argv[i], "--input")) inputScript = next();
        else if (!strcmp(argv[i], "--w")) w = atoi(next().c_str());
        else if (!strcmp(argv[i], "--h")) h = atoi(next().c_str());
    }
    if (scenePath.empty()) {
        std::cerr << "usage: aether_cli simulate --scene <file.ascene> [--seconds 3] [--input keys.txt] [--record dir]\n";
        return 2;
    }
    std::string projectRoot = fs::path(scenePath).parent_path().parent_path().string();
    std::string sceneRel = scenePath;
    if (!projectRoot.empty() && sceneRel.rfind(projectRoot + "/", 0) == 0)
        sceneRel = sceneRel.substr(projectRoot.size() + 1);
    GameRuntime rt(projectRoot.empty() ? "." : projectRoot);
    std::string err;
    if (!rt.loadScene(sceneRel, err)) {
        std::cerr << "error: " << err << "\n";
        return 1;
    }
    rt.startPlay();

    // Input script: "<time> <key>" per line = press at time.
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

    fs::create_directories(outDir);
    const float dt = 1.0f / 30.0f;
    int frames = int(seconds / dt);
    GameInput gi;
    for (int fIdx = 0; fIdx < frames; fIdx++) {
        float t = fIdx * dt;
        for (auto& [et, key] : events)
            if (t >= et && t < et + dt * 2) gi.keys.keys[key] = true;
        rt.tick(dt, &gi);
        gi.keys.keys.clear();
        // chase camera on the possessed character
        Vec3 camPos(0, 12, 30);
        if (rt.possessedCharacter()) {
            Entity* p = rt.scene().getEntity(rt.possessedCharacter());
            if (p) camPos = p->transform.position + Vec3(0, 4, 10);
        }
        rt.renderer().framebuffer().resize(w, h);
        Mat4 view = Mat4::lookAt(camPos, camPos + Vec3(0, -0.35f, -1).normalized(), Vec3(0, 1, 0));
        Mat4 proj = Mat4::perspective(60 * 3.14159265f / 180, float(w) / h, 0.1f, 4000.f);
        RenderSettings rs;
        rs.time = t;
        rs.drawGrid = false;
        rt.render(view, proj, camPos, rs);
        char fn[256];
        snprintf(fn, sizeof(fn), "%s/frame_%04d.png", outDir.c_str(), fIdx);
        rt.renderer().savePNG(fn, err);
    }
    std::cout << "simulated " << seconds << "s (" << frames << " frames) into " << outDir << "\n";
    if (!rt.scriptError().empty()) std::cout << "script error: " << rt.scriptError() << "\n";
    return rt.scriptError().empty() ? 0 : 1;
}

static int cmdInfo(const std::string& scenePath) {
    Scene scene;
    std::string err;
    if (!scene.loadFromFile(scenePath, err)) {
        std::cerr << "error: " << err << "\n";
        return 1;
    }
    std::cout << "Scene: " << scene.name << " (" << scene.count() << " entities)\n";
    for (auto* e : scene.listEntities()) {
        std::cout << " - " << e->name;
        if (e->terrain) std::cout << " [terrain " << e->terrain->size << "m res" << e->terrain->resolution << "]";
        if (e->water) std::cout << " [water]";
        if (e->character) std::cout << " [character]";
        if (e->script) std::cout << " [script: " << e->script->scriptAsset << "]";
        if (e->blueprint) std::cout << " [blueprint: " << e->blueprint->blueprintAsset << "]";
        std::cout << "\n";
    }
    return 0;
}

static int cmdPackage(const std::string& projectDir, const std::string& outDir) {
    std::string err;
    fs::create_directories(outDir);
    // Copy project assets (excluding editor cache)
    auto opts = fs::copy_options::recursive | fs::copy_options::skip_existing;
    for (auto& dir : {"Scenes", "Scripts", "Blueprints", "Models", "Materials", "Textures", "Audio"}) {
        std::string src = projectDir + "/" + dir;
        if (fs::exists(src)) fs::copy(src, outDir + "/" + dir, opts);
    }
    // Copy the runtime binary and write the standalone windowed player shell.
    std::error_code ec;
#ifdef _WIN32
    char exePath[MAX_PATH];
    GetModuleFileNameA(nullptr, exePath, MAX_PATH);
    fs::path cliExe(exePath);
#else
    fs::path cliExe = fs::read_symlink("/proc/self/exe", ec);
#endif
    std::string vpName = "aether_viewport";
#ifdef _WIN32
    vpName += ".exe";
#endif
    fs::path vp = ec ? fs::path(vpName) : cliExe.parent_path() / vpName;
    if (fs::exists(vp)) {
        fs::create_directories(fs::path(outDir) / "bin");
        fs::copy(vp, fs::path(outDir) / "bin" / vpName,
                 fs::copy_options::overwrite_existing);
    } else {
        std::cout << "warning: aether_viewport not found next to aether_cli; "
                  << "the package needs it at bin/aether_viewport\n";
    }
    std::string sceneHint = "Scenes/main.ascene";
    std::string playerPy = outDir + "/aether_player.pyw";
    {
        std::ofstream f(playerPy);
        f << R"PY(#!/usr/bin/env python3
# AETHER standalone player - windowed game shell over the engine runtime.
# Requires: python3 + pygame + bin/aether_viewport (copied by the packager).
import json, os, subprocess, sys
try:
    import pygame
except ImportError:
    print("pygame requis: pip install pygame"); sys.exit(1)

here = os.path.dirname(os.path.abspath(__file__))
project = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else here)
scene = sys.argv[2] if len(sys.argv) > 2 else "Scenes/main.ascene"
W, H = 1280, 720

vpexe = "aether_viewport.exe" if os.name == "nt" else "aether_viewport"
vp = subprocess.Popen([os.path.join(here, "bin", vpexe), project],
                      stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                      stderr=subprocess.DEVNULL, bufsize=0)

def send(obj):
    vp.stdin.write((json.dumps(obj) + "\n").encode()); vp.stdin.flush()

def call(obj):
    send(obj)
    return json.loads(vp.stdout.readline().decode())

call({"cmd": "load", "scene": scene})
call({"cmd": "view", "w": W, "h": H, "mode": "lit", "grid": False, "gizmos": False})
call({"cmd": "play"})

pygame.init()
pygame.display.set_caption("AETHER GAME")
screen = pygame.display.set_mode((W, H))
KEYMAP = {pygame.K_w: "forward", pygame.K_s: "back", pygame.K_a: "left",
          pygame.K_d: "right", pygame.K_SPACE: "jump", pygame.K_LSHIFT: "run"}
clock = pygame.time.Clock()
keys_down = set()
running = True
while running and vp.poll() is None:
    for ev in pygame.event.get():
        if ev.type == pygame.QUIT or (ev.type == pygame.KEYDOWN and ev.key == pygame.K_ESCAPE):
            running = False
        elif ev.type == pygame.KEYDOWN and ev.key in KEYMAP:
            keys_down.add(KEYMAP[ev.key])
        elif ev.type == pygame.KEYUP and ev.key in KEYMAP:
            keys_down.discard(KEYMAP[ev.key])
        elif ev.type == pygame.MOUSEMOTION and ev.buttons[0]:
            send({"cmd": "look", "dx": ev.rel[0] * 0.002, "dy": ev.rel[1] * 0.002})
    call({"cmd": "tick", "keys": {k: True for k in keys_down}})
    send({"cmd": "frame"})
    line = vp.stdout.readline().decode()
    try:
        hdr = json.loads(line)
    except ValueError:
        continue
    need = hdr["w"] * hdr["h"] * 3
    raw = b""
    while len(raw) < need:
        chunk = vp.stdout.read(need - len(raw))
        if not chunk:
            break
        raw += chunk
    if len(raw) == need:
        surf = pygame.image.frombuffer(raw, (hdr["w"], hdr["h"]), "RGB")
        if surf.get_size() != (W, H):
            surf = pygame.transform.smoothscale(surf, (W, H))
        screen.blit(surf, (0, 0))
    pygame.display.set_caption("AETHER GAME - Echap pour quitter")
    pygame.display.flip()
    clock.tick(60)
try:
    send({"cmd": "quit"})
except (BrokenPipeError, OSError):
    pass
pygame.quit()
)PY";
    }
#ifndef _WIN32
    chmod(playerPy.c_str(), 0755);
#endif
    std::string runSh = outDir + "/run_game.sh";
    {
        std::ofstream f(runSh);
        f << "#!/bin/sh\n"
          << "# AETHER packaged game - standalone (no editor needed).\n"
          << "cd \"$(dirname \"$0\")\" && python3 aether_player.pyw \""
          << fs::absolute(projectDir).string() << "\" \"" << sceneHint << "\"\n";
    }
#ifndef _WIN32
    chmod(runSh.c_str(), 0755);
#endif
    {
        std::ofstream f(outDir + "/run_game.bat");
        f << "@echo off\n"
          << "cd /d %~dp0\n"
          << "python aether_player.pyw \"" << fs::absolute(projectDir).string()
          << "\" \"" << sceneHint << "\"\n";
    }
    std::cout << "packaged " << projectDir << " -> " << outDir << "\n";
    std::cout << "to play: run_game.sh (Linux) / run_game.bat (Windows) - requires python3 + pygame\n";
    return 0;
}

static int cmdValidate(const std::string& projectDir) {
    AssetDatabase db(projectDir);
    db.rescan();
    int issues = 0;
    for (auto& f : fs::recursive_directory_iterator(projectDir)) {
        if (f.path().extension() != ".ascene") continue;
        Scene scene;
        std::string err;
        if (!scene.loadFromFile(f.path().string(), err)) {
            std::cout << "CORRUPT: " << f.path().string() << " (" << err << ")\n";
            issues++;
            continue;
        }
        for (auto* e : scene.listEntities()) {
            if (e->meshRenderer && !e->meshRenderer->meshAsset.empty() &&
                e->meshRenderer->meshAsset.rfind("builtin:", 0) != 0 && !db.exists(e->meshRenderer->meshAsset)) {
                std::cout << "MISSING MESH: " << e->meshRenderer->meshAsset << " (entity "
                          << e->name << " in " << f.path().filename().string() << ")\n";
                issues++;
            }
            if (e->script && !e->script->scriptAsset.empty() && !db.exists(e->script->scriptAsset)) {
                std::cout << "MISSING SCRIPT: " << e->script->scriptAsset << "\n";
                issues++;
            }
        }
    }
    std::cout << (issues == 0 ? "OK: no issues found\n" : std::to_string(issues) + " issue(s)\n");
    return issues == 0 ? 0 : 1;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "AETHER ENGINE CLI v0.1\n"
                     "commands:\n"
                     "  render    --scene X.ascene --out frame.png\n"
                     "  simulate  --scene X.ascene --seconds 5 --input keys.txt --record frames/\n"
                     "  info      X.ascene\n"
                     "  validate  <projectDir>\n"
                     "  package   <projectDir> <outDir>\n";
        return 2;
    }
    std::string cmd = argv[1];
    if (cmd == "render") return cmdRender(argc, argv);
    if (cmd == "simulate") return cmdSimulate(argc, argv);
    if (cmd == "info" && argc >= 3) return cmdInfo(argv[2]);
    if (cmd == "package" && argc >= 4) return cmdPackage(argv[2], argv[3]);
    if (cmd == "validate" && argc >= 3) return cmdValidate(argv[2]);
    std::cerr << "unknown command: " << cmd << "\n";
    return 2;
}
