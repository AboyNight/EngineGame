// AETHER VIEWPORT - persistent render/simulation server driven by the editor.
//
// Protocol (stdin/stdout, one JSON per line in, binary replies):
//   {"cmd":"load","scene":"Scenes/main.ascene"}     -> {"ok":true,"entities":[...]}
//   {"cmd":"camera","pos":[x,y,z],"yaw":d,"pitch":d,"fov":d} -> {"ok":true}
//   {"cmd":"view","w":960,"h":540,"mode":"lit","grid":true,"gizmos":true,"selected":id}
//   {"cmd":"frame"}  -> binary: "<len>\n" JSON header line then raw RGB rows
//   {"cmd":"pick","x":px,"y":py} -> {"ok":true,"entity":id}
//   {"cmd":"play"} / {"cmd":"pause"} / {"cmd":"stop"} / {"cmd":"input","key":"forward","down":true}
//   {"cmd":"look","dx":rad,"dy":rad}
//   {"cmd":"set_entity","json":"{...patch...}"} -> {"ok":true}
//   {"cmd":"add_entity","name":"Cube","components":["MeshRenderer"]} -> {"ok":true,"id":N}
//   {"cmd":"delete_entity","id":N}
//   {"cmd":"save","scene":"Scenes/main.ascene"}
//   {"cmd":"stats"} -> {"ok":true,"fps":..,"triangles":..,"drawCalls":..,"renderMs":..}
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <string>

#include "../../third_party/nlohmann/json.hpp"
#include "engine/core/Log.h"
#include "engine/gameplay/GameRuntime.h"

using namespace aether;
using json = nlohmann::json;
namespace fs = std::filesystem;

static void writeAll(const std::string& s) {
    fwrite(s.data(), 1, s.size(), stdout);
    fflush(stdout);
}

int main(int argc, char** argv) {
    std::string projectRoot = argc > 1 ? argv[1] : ".";
    std::string scenePath = argc > 2 ? argv[2] : "";
    std::string prePlayScene;
    Log::setFile(projectRoot + "/Logs/engine.log");

    GameRuntime rt(projectRoot);
    std::string err;
    if (!scenePath.empty() && !rt.loadScene(scenePath, err)) {
        json out = {{"ok", false}, {"error", err}};
        writeAll(out.dump() + "\n");
    }

    // Editor camera state
    Vec3 camPos(0, 8, 25);
    float yaw = 0, pitch = -12, fov = 60;
    int vw = 960, vh = 540;
    RenderSettings rs;
    rs.drawGrid = true;
    rs.drawGizmos = true;
    float dt = 1.0f / 60.0f;
    bool running = true;
    auto clockStart = std::chrono::steady_clock::now();

    std::string line;
    while (running && std::getline(std::cin, line)) {
        json in = json::parse(line, nullptr, false);
        if (in.is_discarded()) {
            writeAll("{\"ok\":false,\"error\":\"bad json\"}\n");
            continue;
        }
        std::string cmd = in.value("cmd", "");
        json out = {{"ok", true}};

        if (cmd == "camera") {
            auto v = in["pos"];
            camPos = Vec3(v[0].get<float>(), v[1].get<float>(), v[2].get<float>());
            yaw = in.value("yaw", yaw);
            pitch = in.value("pitch", pitch);
            fov = in.value("fov", fov);
        } else if (cmd == "view") {
            vw = in.value("w", vw);
            vh = in.value("h", vh);
            std::string mode = in.value("mode", "lit");
            rs.mode = mode == "unlit" ? RenderMode::Unlit
                      : mode == "wire" ? RenderMode::Wireframe
                      : mode == "materials" ? RenderMode::Materials
                      : mode == "lighting" ? RenderMode::LightingOnly
                                           : RenderMode::Lit;
            rs.drawGrid = in.value("grid", true);
            rs.drawGizmos = in.value("gizmos", true);
            rs.selectedEntity = in.value("selected", 0ull);
        } else if (cmd == "frame") {
            float pitchR = pitch * 3.14159265f / 180, yawR = yaw * 3.14159265f / 180;
            Quat q = Quat::fromEuler({pitchR, yawR, 0});
            Vec3 fwd = q.rotate(Vec3(0, 0, -1));
            Mat4 view = Mat4::lookAt(camPos, camPos + fwd, Vec3(0, 1, 0));
            Mat4 proj = Mat4::perspective(fov * 3.14159265f / 180, float(vw) / vh, 0.1f, 4000.f);
            if (rt.loaded()) {
                rs.time = rt.playing() ? rt.playTime() : 0;
                rt.render(view, proj, camPos, rs);
            } else {
                rt.renderer().framebuffer().resize(vw, vh);
                rt.renderer().framebuffer().clear(Vec3(0.08f, 0.09f, 0.12f));
            }
            auto& fb = rt.renderer().framebuffer();
            json header = {{"w", fb.width}, {"h", fb.height}};
            std::string h = header.dump();
            writeAll(h + "\n");
            writeAll(std::string((const char*)fb.color.data(), fb.color.size()));
            continue;
        } else if (cmd == "pick") {
            float pitchR = pitch * 3.14159265f / 180, yawR = yaw * 3.14159265f / 180;
            Quat q = Quat::fromEuler({pitchR, yawR, 0});
            Vec3 fwd = q.rotate(Vec3(0, 0, -1));
            Mat4 view = Mat4::lookAt(camPos, camPos + fwd, Vec3(0, 1, 0));
            Mat4 proj = Mat4::perspective(fov * 3.14159265f / 180, float(vw) / vh, 0.1f, 4000.f);
            Ray ray = SoftwareRenderer::screenRay(in.value("x", 0), in.value("y", 0), vw, vh, view, proj);
            PhysicsWorld world(&rt.scene());
            auto hit = world.raycast(ray.origin, ray.direction, 5000.0f, 0);
            out["entity"] = hit.hit ? (long long)hit.entity : 0;
            if (hit.hit) {
                out["point"] = {hit.point.x, hit.point.y, hit.point.z};
                out["normal"] = {hit.normal.x, hit.normal.y, hit.normal.z};
            }
        } else if (cmd == "pickbuf") {
            auto& fb = rt.renderer().framebuffer();
            int x = in.value("x", 0), y = in.value("y", 0);
            x = std::clamp(x, 0, fb.width - 1);
            y = std::clamp(y, 0, fb.height - 1);
            out["entity"] = (long long)fb.objectId[size_t(y) * fb.width + x];
        } else if (cmd == "play") {
            prePlayScene = rt.scene().toJson();
            rt.startPlay();
            out["possessed"] = (long long)rt.possessedCharacter();
        } else if (cmd == "pause") {
            rt.setPlaying(false);
        } else if (cmd == "resume") {
            rt.setPlaying(true);
        } else if (cmd == "stop") {
            rt.setPlaying(false);
            if (!prePlayScene.empty()) {
                out["ok"] = rt.scene().fromJson(prePlayScene, err);
                prePlayScene.clear();
            } else if (!scenePath.empty()) {
                out["ok"] = rt.loadScene(scenePath, err);
            }
        } else if (cmd == "input") {
            // consumed inside tick(); editor sends keys before "tick"
        } else if (cmd == "tick") {
            GameInput gi;
            if (in.contains("keys"))
                for (auto& [k, v] : in["keys"].items()) gi.keys.keys[k] = v.get<bool>();
            gi.lookYawDelta = in.value("lookYaw", 0.f);
            gi.lookPitchDelta = in.value("lookPitch", 0.f);
            rt.tick(dt, &gi);
        } else if (cmd == "look") {
            yaw += in.value("dx", 0.f) * 57.2958f;
            pitch = std::clamp(pitch + in.value("dy", 0.f) * 57.2958f, -89.f, 89.f);
        } else if (cmd == "set_entity") {
            EntityId id = in.value("id", 0ull);
            out["ok"] = rt.scene().entityFromJsonPatch(id, in.value("json", "{}"), err);
            if (!err.empty()) out["error"] = err;
        } else if (cmd == "add_entity") {
            Entity* e = rt.scene().createEntity(in.value("name", "Entity"), in.value("folder", ""));
            for (auto& c : in.value("components", std::vector<std::string>{}))
                e->add(componentKindFromName(c));
            out["id"] = (long long)e->id;
        } else if (cmd == "delete_entity") {
            rt.scene().destroyEntity(in.value("id", 0ull));
        } else if (cmd == "duplicate_entity") {
            rt.scene().duplicateEntity(in.value("id", 0ull));
        } else if (cmd == "save") {
            scenePath = in.value("scene", scenePath);
            out["ok"] = rt.scene().saveToFile(rt.assets().absolute(scenePath), err);
            if (!err.empty()) out["error"] = err;
        } else if (cmd == "load") {
            scenePath = in.value("scene", scenePath);
            out["ok"] = rt.loadScene(scenePath, err);
            if (!err.empty()) out["error"] = err;
            if (out.value("ok", false)) {
                json arr = json::array();
                for (auto* e : rt.scene().listEntities()) {
                    json ej = json::parse(rt.scene().entityToJson(e->id), nullptr, false);
                    arr.push_back(ej);
                }
                out["entities"] = arr;
            }
        } else if (cmd == "entities") {
            json arr = json::array();
            for (auto* e : rt.scene().listEntities()) {
                json ej = json::parse(rt.scene().entityToJson(e->id), nullptr, false);
                arr.push_back(ej);
            }
            out["entities"] = arr;
        } else if (cmd == "stats") {
            auto& st = rt.renderer().lastStats();
            out["triangles"] = (long long)st.triangles;
            out["drawCalls"] = (long long)st.drawCalls;
            out["renderMs"] = st.renderMs;
            out["playing"] = rt.playing();
            out["time"] = rt.playTime();
            out["scriptError"] = rt.scriptError();
            json ex = json::array();
            for (int id : rt.executedBlueprintNodes()) ex.push_back(id);
            out["bpExecuted"] = ex;
        } else if (cmd == "screenshot") {
            std::string p = in.value("path", "screenshot.png");
            rt.renderer().savePNG(rt.assets().absolute(p), err);
            out["path"] = p;
        } else if (cmd == "quit") {
            running = false;
        } else {
            out = {{"ok", false}, {"error", "unknown cmd: " + cmd}};
        }
        if (cmd != "frame") {
            if (in.contains("_id")) out["_id"] = in["_id"];
            writeAll(out.dump() + "\n");
        }
    }
    return 0;
}
