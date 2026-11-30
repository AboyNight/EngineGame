// AETHER ENGINE - embedded Python 3 runtime (CPython).
//
// A user script is a Python class named `Script` with optional
// begin_play(self)/update(self, delta). The engine injects an API object as
// `self.engine`:
//
//   self.engine.entity.name, .entity.id
//   self.engine.transform.position  -> (x, y, z) get/set (world)
//   self.engine.transform.rotation  -> (pitch, yaw, roll) degrees get/set
//   self.engine.transform.scale     -> (x, y, z) get/set
//   self.engine.move_forward(d), .strafe(d), .translate((x,y,z))
//   self.engine.input.is_pressed("forward"|"back"|"left"|"right"|"jump"|"run")
//   self.engine.vars                -> dict of inspector variables
//   self.engine.find("Name")        -> EntityRef or None (has .name, .position, .destroy())
//   self.engine.spawn(name, pos, mesh="builtin:cube") -> EntityRef
//   self.engine.log(msg)            -> engine log; print() is redirected too
//   self.engine.time()              -> elapsed play time
//   self.engine.raycast(origin, dir, max_dist) -> hit dict or None
//   save_game(name)/load_game(name) -> persistence (engine/gameplay/SaveSystem.h)
#pragma once

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "../scene/Scene.h"

namespace aether {

struct ScriptInputState {
    std::map<std::string, bool> keys;
    bool pressed(const std::string& key) const {
        auto it = keys.find(key);
        return it != keys.end() && it->second;
    }
};

class ScriptRuntime {
public:
    ScriptRuntime() = default;
    ~ScriptRuntime();
    ScriptRuntime(const ScriptRuntime&) = delete;
    ScriptRuntime& operator=(const ScriptRuntime&) = delete;

    bool initialize(std::string& errorOut);
    void finalize();

    bool attach(EntityId entityId, const std::string& projectRoot, const std::string& scriptAsset,
                const std::vector<std::pair<std::string, float>>& variables, std::string& errorOut);

    void beginPlay();
    void update(float dt, ScriptInputState* input, float time);
    void hotReload();

    std::string projectRoot;   // used for Saves/ paths
    Scene* scene = nullptr;    // scene the host bridge resolves entities in

    bool hasError() const { return !lastError_.empty(); }
    void clearError() { lastError_.clear(); }
    const std::string& lastError() const { return lastError_; }
    void setConsoleSink(std::function<void(const std::string&)> fn) { consoleSink_ = std::move(fn); }

    struct Bound {
        EntityId entityId = 0;
        std::string scriptAsset;
        void* instance = nullptr;
        bool began = false;
    };
    std::vector<Bound>& bounds() { return bounds_; }

private:
    std::vector<Bound> bounds_;
    bool initialized_ = false;
    std::string lastError_;
    std::function<void(const std::string&)> consoleSink_;
};

} // namespace aether
