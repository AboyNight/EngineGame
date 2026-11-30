// AETHER ENGINE - scene graph: entities, components, hierarchy, serialization.
#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../core/Math.h"
#include "Components.h"
#include "Prop.h"

namespace aether {

using EntityId = uint64_t;

enum class ComponentKind {
    MeshRenderer, Light, Sun, Sky, Clouds, Fog, Terrain, Water,
    Camera, RigidBody, CharacterController, Script, Blueprint, Wind
};

const char* componentKindName(ComponentKind k);
ComponentKind componentKindFromName(const std::string& name);

struct Entity {
    EntityId id = 0;
    std::string name;
    std::string folder;          // outliner grouping, e.g. "Environment"
    bool visible = true;
    bool locked = false;
    Transform transform;

    std::unique_ptr<MeshRendererComponent> meshRenderer;
    std::unique_ptr<LightComponent> light;
    std::unique_ptr<SunComponent> sun;
    std::unique_ptr<SkyComponent> sky;
    std::unique_ptr<CloudsComponent> clouds;
    std::unique_ptr<FogComponent> fog;
    std::unique_ptr<TerrainComponent> terrain;
    std::unique_ptr<WaterComponent> water;
    std::unique_ptr<CameraComponent> camera;
    std::unique_ptr<RigidBodyComponent> rigidBody;
    std::unique_ptr<CharacterControllerComponent> character;
    std::unique_ptr<ScriptComponent> script;
    std::unique_ptr<BlueprintComponent> blueprint;
    std::unique_ptr<WindComponent> wind;

    bool has(ComponentKind k) const;
    void add(ComponentKind k);
    void remove(ComponentKind k);
    void* componentPtr(ComponentKind k);   // typed access via helpers below

    void visitComponent(ComponentKind k, PropVisitor& v);  // throws if absent
    template <typename T> T* get();

    Vec3 worldPosition() const { return transform.position; }
};

template <> inline MeshRendererComponent* Entity::get() { return meshRenderer.get(); }
template <> inline LightComponent* Entity::get() { return light.get(); }
template <> inline SunComponent* Entity::get() { return sun.get(); }
template <> inline SkyComponent* Entity::get() { return sky.get(); }
template <> inline CloudsComponent* Entity::get() { return clouds.get(); }
template <> inline FogComponent* Entity::get() { return fog.get(); }
template <> inline TerrainComponent* Entity::get() { return terrain.get(); }
template <> inline WaterComponent* Entity::get() { return water.get(); }
template <> inline CameraComponent* Entity::get() { return camera.get(); }
template <> inline RigidBodyComponent* Entity::get() { return rigidBody.get(); }
template <> inline CharacterControllerComponent* Entity::get() { return character.get(); }
template <> inline ScriptComponent* Entity::get() { return script.get(); }
template <> inline BlueprintComponent* Entity::get() { return blueprint.get(); }
template <> inline WindComponent* Entity::get() { return wind.get(); }

class Scene {
public:
    std::string name = "Untitled";
    std::string scenePath;       // relative path, e.g. "Scenes/main.ascene"
    EntityId nextId = 1;

    std::map<EntityId, std::unique_ptr<Entity>> entities;

    Entity* createEntity(const std::string& name, const std::string& folder = "");
    Entity* getEntity(EntityId id);
    Entity* getEntity(EntityId id) const;
    void destroyEntity(EntityId id);
    void duplicateEntity(EntityId id);   // creates a copy named "xxx Copy"
    std::vector<Entity*> listEntities() const;  // stable id order
    Entity* findByName(const std::string& name);
    size_t count() const { return entities.size(); }

    // Terrain helper: first terrain in the scene.
    Entity* firstTerrainEntity();

    bool saveToFile(const std::string& absolutePath, std::string& errorOut) const;
    bool loadFromFile(const std::string& absolutePath, std::string& errorOut);

    // JSON interchange (used by undo snapshots and the editor protocol too).
    std::string toJson() const;
    bool fromJson(const std::string& text, std::string& errorOut);
    std::string entityToJson(EntityId id) const;
    bool entityFromJsonPatch(EntityId id, const std::string& text, std::string& errorOut);
};

} // namespace aether
