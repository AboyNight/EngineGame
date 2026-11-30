// AETHER ENGINE - game runtime: owns the simulation shared by the editor
// (Play mode), the standalone player and the CLI.
#pragma once

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "../assets/AssetDatabase.h"
#include "../assets/Material.h"
#include "../assets/Mesh.h"
#include "../blueprint/Blueprint.h"
#include "../physics/Physics.h"
#include "../render/SoftwareRenderer.h"
#include "../script/ScriptRuntime.h"
#include "SaveSystem.h"

namespace aether {

struct GameInput {
    ScriptInputState keys;
    // Mouse look deltas for the possessed character (radians).
    float lookYawDelta = 0;
    float lookPitchDelta = 0;
};

class GameRuntime {
public:
    explicit GameRuntime(const std::string& projectRoot);

    bool loadScene(const std::string& sceneRelPath, std::string& errorOut);
    Scene& scene() { return scene_; }
    bool loaded() const { return loaded_; }

    // Simulation
    void startPlay();                 // begin_play events, possess character
    void tick(float dt, GameInput* input);
    bool playing() const { return playing_; }
    void setPlaying(bool p) { playing_ = p; }
    float playTime() const { return playTime_; }

    // Rendering (identical path for editor viewport and game)
    void render(const Mat4& view, const Mat4& proj, const Vec3& camPos,
                const RenderSettings& settings, int width = 1280, int height = 720);
    SoftwareRenderer& renderer() { return renderer_; }

    EntityId possessedCharacter() const { return possessedId_; }
    bool possessFirstCharacter();

    // Blueprint/script access for the viewport debugger
    ScriptRuntime& scripts() { return scripts_; }
    const std::set<int>& executedBlueprintNodes() const { return bpExecuted_; }
    std::string scriptError() const { return scripts_.lastError(); }

    SaveSystem& saves() { return saves_; }
    AssetDatabase& assets() { return assets_; }

    // Collision/contact log for the current tick (used by triggers + debug).
    const std::vector<ContactEvent>& lastContacts() const { return lastContacts_; }

private:
    std::string projectRoot_;
    Scene scene_;
    AssetDatabase assets_;
    MeshLibrary meshes_;
    MaterialLibrary materials_;
    SoftwareRenderer renderer_;
    PhysicsWorld physics_;
    ScriptRuntime scripts_;
    std::map<EntityId, Blueprint> blueprints_;
    std::map<EntityId, BlueprintVM> bpVMs_;
    SaveSystem saves_;
    CharacterController characterCtl_;
    bool loaded_ = false;
    bool playing_ = false;
    float playTime_ = 0;
    EntityId possessedId_ = 0;
    std::set<int> bpExecuted_;
    std::vector<ContactEvent> lastContacts_;
};

} // namespace aether
