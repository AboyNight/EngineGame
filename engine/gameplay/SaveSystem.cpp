// AETHER ENGINE - save system implementation
#include "SaveSystem.h"

#include <dirent.h>
#include <sys/stat.h>
#include <ctime>

#include "../../third_party/nlohmann/json.hpp"

namespace aether {

using json = nlohmann::json;

static void mkdirs(const std::string& path) {
    std::string cur;
    for (size_t i = 0; i <= path.size(); i++)
        if (i == path.size() || path[i] == '/') mkdir(path.substr(0, i).c_str(), 0755);
}

bool SaveSystem::saveGame(const std::string& slotName, const Scene& scene,
                          const std::string& metadataJson, std::string& errorOut) const {
    mkdirs(savesDir_);
    json j;
    j["format"] = "aether-save";
    j["slot"] = slotName;
    std::time_t t = std::time(nullptr);
    char ts[64];
    std::strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", std::localtime(&t));
    j["timestamp"] = ts;
    j["metadata"] = json::parse(metadataJson, nullptr, false);
    json ents = json::array();
    for (auto* e : scene.listEntities()) {
        json ej;
        ej["name"] = e->name;
        ej["visible"] = e->visible;
        ej["position"] = {e->transform.position.x, e->transform.position.y, e->transform.position.z};
        ej["rotation"] = {e->transform.rotationEulerDeg.x, e->transform.rotationEulerDeg.y,
                          e->transform.rotationEulerDeg.z};
        ej["scale"] = {e->transform.scale.x, e->transform.scale.y, e->transform.scale.z};
        if (e->script)
            for (auto& [k, v] : e->script->variables) ej["vars"][k] = v;
        ents.push_back(ej);
    }
    j["entities"] = ents;

    FILE* f = fopen(slotPath(slotName).c_str(), "wb");
    if (!f) {
        errorOut = "cannot write save file: " + slotPath(slotName);
        return false;
    }
    std::string text = j.dump(1);
    fwrite(text.data(), 1, text.size(), f);
    fclose(f);
    return true;
}

bool SaveSystem::loadGame(const std::string& slotName, Scene& scene, std::string& metadataOut,
                          std::string& errorOut) const {
    FILE* f = fopen(slotPath(slotName).c_str(), "rb");
    if (!f) {
        errorOut = "save not found: " + slotName;
        return false;
    }
    std::string text;
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) text.append(buf, n);
    fclose(f);
    json j = json::parse(text, nullptr, false);
    if (j.is_discarded()) {
        errorOut = "corrupted save: " + slotPath(slotName);
        return false;
    }
    metadataOut = j.contains("metadata") && !j["metadata"].is_discarded()
                      ? j["metadata"].dump()
                      : "{}";
    if (!j.contains("entities")) return true;
    for (auto& ej : j["entities"]) {
        Entity* e = scene.findByName(ej.value("name", ""));
        if (!e) continue;
        auto v3 = [&](const char* key, Vec3& dst) {
            if (!ej.contains(key) || ej[key].size() < 3) return;
            dst = {ej[key][0].get<float>(), ej[key][1].get<float>(), ej[key][2].get<float>()};
        };
        v3("position", e->transform.position);
        v3("rotation", e->transform.rotationEulerDeg);
        v3("scale", e->transform.scale);
        e->visible = ej.value("visible", true);
        if (e->script && ej.contains("vars")) {
            for (auto& [k, v] : ej["vars"].items())
                for (auto& pair : e->script->variables)
                    if (pair.first == k) pair.second = v.get<float>();
        }
    }
    return true;
}

std::vector<SaveInfo> SaveSystem::listSaves() const {
    std::vector<SaveInfo> out;
    DIR* d = opendir(savesDir_.c_str());
    if (!d) return out;
    struct dirent* ent;
    while ((ent = readdir(d)) != nullptr) {
        std::string name = ent->d_name;
        if (name.size() < 7 || name.substr(name.size() - 6) != ".asave") continue;
        SaveInfo info;
        info.name = name.substr(0, name.size() - 6);
        info.filePath = savesDir_ + "/" + name;
        struct stat st;
        if (stat(info.filePath.c_str(), &st) == 0) {
            info.sizeBytes = size_t(st.st_size);
            char ts[64];
            std::strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M", std::localtime(&st.st_mtime));
            info.timestamp = ts;
        }
        out.push_back(info);
    }
    closedir(d);
    return out;
}

} // namespace aether
