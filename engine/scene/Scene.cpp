// AETHER ENGINE - scene implementation
#include "Scene.h"

#include <sstream>
#include <stdexcept>

#include "../../third_party/nlohmann/json.hpp"
#include "../core/Log.h"

namespace aether {

using json = nlohmann::json;

const char* componentKindName(ComponentKind k) {
    switch (k) {
        case ComponentKind::MeshRenderer: return "MeshRenderer";
        case ComponentKind::Light: return "Light";
        case ComponentKind::Sun: return "Sun";
        case ComponentKind::Sky: return "Sky";
        case ComponentKind::Clouds: return "Clouds";
        case ComponentKind::Fog: return "Fog";
        case ComponentKind::Terrain: return "Terrain";
        case ComponentKind::Water: return "Water";
        case ComponentKind::Camera: return "Camera";
        case ComponentKind::RigidBody: return "RigidBody";
        case ComponentKind::CharacterController: return "CharacterController";
        case ComponentKind::Script: return "Script";
        case ComponentKind::Blueprint: return "Blueprint";
        case ComponentKind::Wind: return "Wind";
    }
    return "Unknown";
}

ComponentKind componentKindFromName(const std::string& name) {
    static const std::map<std::string, ComponentKind> table = {
        {"MeshRenderer", ComponentKind::MeshRenderer},
        {"Light", ComponentKind::Light},
        {"Sun", ComponentKind::Sun},
        {"Sky", ComponentKind::Sky},
        {"Clouds", ComponentKind::Clouds},
        {"Fog", ComponentKind::Fog},
        {"Terrain", ComponentKind::Terrain},
        {"Water", ComponentKind::Water},
        {"Camera", ComponentKind::Camera},
        {"RigidBody", ComponentKind::RigidBody},
        {"CharacterController", ComponentKind::CharacterController},
        {"Script", ComponentKind::Script},
        {"Blueprint", ComponentKind::Blueprint},
        {"Wind", ComponentKind::Wind},
    };
    auto it = table.find(name);
    return it == table.end() ? ComponentKind::MeshRenderer : it->second;
}

bool Entity::has(ComponentKind k) const {
    switch (k) {
        case ComponentKind::MeshRenderer: return meshRenderer != nullptr;
        case ComponentKind::Light: return light != nullptr;
        case ComponentKind::Sun: return sun != nullptr;
        case ComponentKind::Sky: return sky != nullptr;
        case ComponentKind::Clouds: return clouds != nullptr;
        case ComponentKind::Fog: return fog != nullptr;
        case ComponentKind::Terrain: return terrain != nullptr;
        case ComponentKind::Water: return water != nullptr;
        case ComponentKind::Camera: return camera != nullptr;
        case ComponentKind::RigidBody: return rigidBody != nullptr;
        case ComponentKind::CharacterController: return character != nullptr;
        case ComponentKind::Script: return script != nullptr;
        case ComponentKind::Blueprint: return blueprint != nullptr;
        case ComponentKind::Wind: return wind != nullptr;
    }
    return false;
}

void* Entity::componentPtr(ComponentKind k) {
    switch (k) {
        case ComponentKind::MeshRenderer: return meshRenderer.get();
        case ComponentKind::Light: return light.get();
        case ComponentKind::Sun: return sun.get();
        case ComponentKind::Sky: return sky.get();
        case ComponentKind::Clouds: return clouds.get();
        case ComponentKind::Fog: return fog.get();
        case ComponentKind::Terrain: return terrain.get();
        case ComponentKind::Water: return water.get();
        case ComponentKind::Camera: return camera.get();
        case ComponentKind::RigidBody: return rigidBody.get();
        case ComponentKind::CharacterController: return character.get();
        case ComponentKind::Script: return script.get();
        case ComponentKind::Blueprint: return blueprint.get();
        case ComponentKind::Wind: return wind.get();
    }
    return nullptr;
}

void Entity::add(ComponentKind k) {
    if (has(k)) return;
    switch (k) {
        case ComponentKind::MeshRenderer: meshRenderer = std::make_unique<MeshRendererComponent>(); break;
        case ComponentKind::Light: light = std::make_unique<LightComponent>(); break;
        case ComponentKind::Sun: sun = std::make_unique<SunComponent>(); break;
        case ComponentKind::Sky: sky = std::make_unique<SkyComponent>(); break;
        case ComponentKind::Clouds: clouds = std::make_unique<CloudsComponent>(); break;
        case ComponentKind::Fog: fog = std::make_unique<FogComponent>(); break;
        case ComponentKind::Terrain: terrain = std::make_unique<TerrainComponent>(); break;
        case ComponentKind::Water: water = std::make_unique<WaterComponent>(); break;
        case ComponentKind::Camera: camera = std::make_unique<CameraComponent>(); break;
        case ComponentKind::RigidBody: rigidBody = std::make_unique<RigidBodyComponent>(); break;
        case ComponentKind::CharacterController: character = std::make_unique<CharacterControllerComponent>(); break;
        case ComponentKind::Script: script = std::make_unique<ScriptComponent>(); break;
        case ComponentKind::Blueprint: blueprint = std::make_unique<BlueprintComponent>(); break;
        case ComponentKind::Wind: wind = std::make_unique<WindComponent>(); break;
    }
}

void Entity::remove(ComponentKind k) {
    switch (k) {
        case ComponentKind::MeshRenderer: meshRenderer.reset(); break;
        case ComponentKind::Light: light.reset(); break;
        case ComponentKind::Sun: sun.reset(); break;
        case ComponentKind::Sky: sky.reset(); break;
        case ComponentKind::Clouds: clouds.reset(); break;
        case ComponentKind::Fog: fog.reset(); break;
        case ComponentKind::Terrain: terrain.reset(); break;
        case ComponentKind::Water: water.reset(); break;
        case ComponentKind::Camera: camera.reset(); break;
        case ComponentKind::RigidBody: rigidBody.reset(); break;
        case ComponentKind::CharacterController: character.reset(); break;
        case ComponentKind::Script: script.reset(); break;
        case ComponentKind::Blueprint: blueprint.reset(); break;
        case ComponentKind::Wind: wind.reset(); break;
    }
}

void Entity::visitComponent(ComponentKind k, PropVisitor& v) {
    void* p = componentPtr(k);
    if (!p) throw std::runtime_error("entity has no component " + std::string(componentKindName(k)));
    switch (k) {
        case ComponentKind::MeshRenderer: static_cast<MeshRendererComponent*>(p)->visit(v); break;
        case ComponentKind::Light: static_cast<LightComponent*>(p)->visit(v); break;
        case ComponentKind::Sun: static_cast<SunComponent*>(p)->visit(v); break;
        case ComponentKind::Sky: static_cast<SkyComponent*>(p)->visit(v); break;
        case ComponentKind::Clouds: static_cast<CloudsComponent*>(p)->visit(v); break;
        case ComponentKind::Fog: static_cast<FogComponent*>(p)->visit(v); break;
        case ComponentKind::Terrain: static_cast<TerrainComponent*>(p)->visit(v); break;
        case ComponentKind::Water: static_cast<WaterComponent*>(p)->visit(v); break;
        case ComponentKind::Camera: static_cast<CameraComponent*>(p)->visit(v); break;
        case ComponentKind::RigidBody: static_cast<RigidBodyComponent*>(p)->visit(v); break;
        case ComponentKind::CharacterController: static_cast<CharacterControllerComponent*>(p)->visit(v); break;
        case ComponentKind::Script: static_cast<ScriptComponent*>(p)->visit(v); break;
        case ComponentKind::Blueprint: static_cast<BlueprintComponent*>(p)->visit(v); break;
        case ComponentKind::Wind: static_cast<WindComponent*>(p)->visit(v); break;
    }
}

// ---------------------------------------------------------------------------
// JSON property visitors
// ---------------------------------------------------------------------------
class JsonPropWriter : public PropVisitor {
public:
    json out;
    json meta = json::array();
    void recordMeta(const PropertyInfo& info) {
        json m = {{"name", info.name}, {"kind", info.kind}, {"group", info.group}};
        if (!info.enumOptions.empty()) m["options"] = info.enumOptions;
        if (!info.assetType.empty()) m["asset"] = info.assetType;
        if (!info.tooltip.empty()) m["tooltip"] = info.tooltip;
        meta.push_back(m);
    }
    void valueImpl(const PropertyInfo& info, float& v) override { recordMeta(info); out[info.name] = v; }
    void valueImpl(const PropertyInfo& info, int& v) override {
        recordMeta(info);
        out[info.name] = v;
    }
    void valueImpl(const PropertyInfo& info, bool& v) override { recordMeta(info); out[info.name] = v; }
    void valueImpl(const PropertyInfo& info, std::string& v) override { recordMeta(info); out[info.name] = v; }
    void valueImpl(const PropertyInfo& info, Vec3& v) override {
        recordMeta(info);
        out[info.name] = {v.x, v.y, v.z};
    }
};

class JsonPropReader : public PropVisitor {
public:
    const json& in;
    std::string error;
    explicit JsonPropReader(const json& j) : in(j) {}
    template <typename T>
    void readValue(const PropertyInfo& info, T& v) {
        auto it = in.find(info.name);
        if (it == in.end() || it->is_null()) return;
        try {
            v = it->get<T>();
        } catch (const std::exception& e) {
            error = "field '" + info.name + "': " + e.what();
        }
    }
    void valueImpl(const PropertyInfo& info, float& v) override { readValue(info, v); }
    void valueImpl(const PropertyInfo& info, int& v) override { readValue(info, v); }
    void valueImpl(const PropertyInfo& info, bool& v) override { readValue(info, v); }
    void valueImpl(const PropertyInfo& info, std::string& v) override { readValue(info, v); }
    void valueImpl(const PropertyInfo& info, Vec3& v) override {
        auto it = in.find(info.name);
        if (it == in.end() || !it->is_array() || it->size() < 3) return;
        try {
            v = {(*it)[0].get<float>(), (*it)[1].get<float>(), (*it)[2].get<float>()};
        } catch (const std::exception& e) {
            error = "field '" + info.name + "': " + e.what();
        }
    }
};

static json serializeEntity(const Entity& e) {
    json j;
    j["id"] = e.id;
    j["name"] = e.name;
    j["folder"] = e.folder;
    j["visible"] = e.visible;
    j["locked"] = e.locked;
    j["transform"] = {
        {"position", {e.transform.position.x, e.transform.position.y, e.transform.position.z}},
        {"rotation", {e.transform.rotationEulerDeg.x, e.transform.rotationEulerDeg.y, e.transform.rotationEulerDeg.z}},
        {"scale", {e.transform.scale.x, e.transform.scale.y, e.transform.scale.z}},
    };
    json comps = json::array();
    for (int k = 0; k < int(ComponentKind::Wind); k++) {
        ComponentKind kind = ComponentKind(k);
        if (!e.has(kind)) continue;
        JsonPropWriter w;
        const_cast<Entity&>(e).visitComponent(kind, w);
        json cj = w.out;
        cj["__component"] = componentKindName(kind);
        cj["__meta"] = w.meta;
        comps.push_back(cj);
    }
    j["components"] = comps;
    return j;
}

static bool deserializeEntity(Entity& e, const json& j, std::string& err) {
    try {
        e.name = j.value("name", "Entity");
        e.folder = j.value("folder", "");
        e.visible = j.value("visible", true);
        e.locked = j.value("locked", false);
        if (j.contains("transform")) {
            auto& t = j["transform"];
            auto readV3 = [&](const char* key, Vec3& out) {
                if (!t.contains(key) || !t[key].is_array() || t[key].size() < 3) return;
                out = {t[key][0].get<float>(), t[key][1].get<float>(), t[key][2].get<float>()};
            };
            readV3("position", e.transform.position);
            readV3("rotation", e.transform.rotationEulerDeg);
            readV3("scale", e.transform.scale);
        }
        if (j.contains("components") && j["components"].is_array()) {
            for (auto& cj : j["components"]) {
                if (!cj.contains("__component")) continue;
                ComponentKind kind = componentKindFromName(cj["__component"].get<std::string>());
                e.add(kind);
                JsonPropReader r(cj);
                e.visitComponent(kind, r);
                if (!r.error.empty()) err += r.error + "; ";
            }
        }
        return err.empty();
    } catch (const std::exception& ex) {
        err = ex.what();
        return false;
    }
}

Entity* Scene::createEntity(const std::string& name, const std::string& folder) {
    auto e = std::make_unique<Entity>();
    e->id = nextId++;
    e->name = name.empty() ? "Entity" : name;
    e->folder = folder;
    Entity* ptr = e.get();
    entities[e->id] = std::move(e);
    return ptr;
}

Entity* Scene::getEntity(EntityId id) {
    auto it = entities.find(id);
    return it == entities.end() ? nullptr : it->second.get();
}

Entity* Scene::getEntity(EntityId id) const {
    auto it = entities.find(id);
    return it == entities.end() ? nullptr : const_cast<Entity*>(it->second.get());
}

void Scene::destroyEntity(EntityId id) { entities.erase(id); }

void Scene::duplicateEntity(EntityId id) {
    Entity* src = getEntity(id);
    if (!src) return;
    std::string text = entityToJson(id);
    std::string err;
    json j = json::parse(text, nullptr, false);
    if (j.is_discarded()) return;
    auto copy = std::make_unique<Entity>();
    copy->id = nextId++;
    copy->name = src->name + " Copy";
    copy->folder = src->folder;
    deserializeEntity(*copy, j, err);
    entities[copy->id] = std::move(copy);
}

std::vector<Entity*> Scene::listEntities() const {
    std::vector<Entity*> out;
    out.reserve(entities.size());
    for (auto& [id, e] : entities) out.push_back(e.get());
    return out;
}

Entity* Scene::findByName(const std::string& name) {
    for (auto& [id, e] : entities)
        if (e->name == name) return e.get();
    return nullptr;
}

Entity* Scene::firstTerrainEntity() {
    for (auto& [id, e] : entities)
        if (e->terrain) return e.get();
    return nullptr;
}

std::string Scene::entityToJson(EntityId id) const {
    Entity* e = const_cast<Scene*>(this)->getEntity(id);
    if (!e) return "{}";
    return serializeEntity(*e).dump();
}

bool Scene::entityFromJsonPatch(EntityId id, const std::string& text, std::string& errorOut) {
    Entity* e = getEntity(id);
    if (!e) {
        errorOut = "no such entity";
        return false;
    }
    json j = json::parse(text, nullptr, false);
    if (j.is_discarded()) {
        errorOut = "invalid json";
        return false;
    }
    std::string err;
    bool ok = deserializeEntity(*e, j, err);
    errorOut = err;
    return ok;
}

std::string Scene::toJson() const {
    json j;
    j["format"] = "aether-scene";
    j["version"] = 1;
    j["name"] = name;
    json arr = json::array();
    for (auto& [id, e] : entities) arr.push_back(serializeEntity(*e));
    j["entities"] = arr;
    return j.dump(1);
}

bool Scene::fromJson(const std::string& text, std::string& errorOut) {
    json j = json::parse(text, nullptr, false);
    if (j.is_discarded()) {
        errorOut = "invalid scene json";
        return false;
    }
    if (!j.contains("entities") || !j["entities"].is_array()) {
        errorOut = "missing entities array";
        return false;
    }
    entities.clear();
    name = j.value("name", "Untitled");
    EntityId maxId = 0;
    std::string errs;
    for (auto& ej : j["entities"]) {
        auto e = std::make_unique<Entity>();
        e->id = ej.value("id", 0ull);
        if (e->id == 0) e->id = maxId + 1;  // hand-written scenes may omit ids
        if (!deserializeEntity(*e, ej, errs)) {
            Log::warning("scene entity '" + e->name + "' partially loaded: " + errs);
        }
        maxId = std::max(maxId, e->id);
        entities[e->id] = std::move(e);
    }
    nextId = maxId + 1;
    errorOut = errs;
    return true;
}

bool Scene::saveToFile(const std::string& absolutePath, std::string& errorOut) const {
    FILE* f = fopen(absolutePath.c_str(), "wb");
    if (!f) {
        errorOut = "cannot open file for writing: " + absolutePath;
        return false;
    }
    std::string text = toJson();
    fwrite(text.data(), 1, text.size(), f);
    fclose(f);
    return true;
}

bool Scene::loadFromFile(const std::string& absolutePath, std::string& errorOut) {
    FILE* f = fopen(absolutePath.c_str(), "rb");
    if (!f) {
        errorOut = "cannot open scene file: " + absolutePath;
        return false;
    }
    std::string text;
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) text.append(buf, n);
    fclose(f);
    scenePath = absolutePath;
    return fromJson(text, errorOut);
}

} // namespace aether
