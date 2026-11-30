// AETHER ENGINE - Blueprint visual scripting: JSON graph + executable VM.
//
// Graph file (.abp):
// {
//   "format": "aether-blueprint",
//   "variables": {"speed": 5.0},
//   "nodes": [
//     {"id": 1, "type": "EventBeginPlay", "x": 80, "y": 120},
//     {"id": 2, "type": "Move", "params": {"dx": 0, "dy": 0, "dz": 1, "speed": 3}}
//   ],
//   "links": [
//     {"from": [1, "exec"], "to": [2, "exec"]},
//     {"from": [3, "value"], "to": [2, "dz"]}
//   ]
// }
//
// Event nodes:   EventBeginPlay, EventUpdate, EventKey(param key), EventCollide
// Flow nodes:    Branch(cond), Sequence, ForLoop(first,last), Delay(seconds)
// Action nodes:  Print, SetVariable(name), SetPosition(x,y,z), Move(dx,dy,dz,speed),
//                Rotate(degPerSec,axis), Spawn(name,mesh), Destroy, SetScale,
//                ToggleVisibility, PlayAnimation(value)  [v0.1: scale/pos only]
// Data nodes:    Number(value), Variable(name), KeyDown(key), Position(target),
//                Distance(a,b), Time, Math(op), Compare(op), Random(min,max)
//
// The VM records executed node ids for the editor debugger.
#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

#include "../core/Math.h"
#include "../scene/Scene.h"
#include "../script/ScriptRuntime.h"

namespace aether {

struct BPNode {
    int id = 0;
    std::string type;
    float x = 0, y = 0;
    std::map<std::string, std::string> params;  // literal values (strings)
};

struct BPLink {
    int fromNode = 0;
    std::string fromPin;
    int toNode = 0;
    std::string toPin;
};

class Blueprint {
public:
    std::string name;
    std::map<std::string, double> variables;
    std::vector<BPNode> nodes;
    std::vector<BPLink> links;

    bool loadFile(const std::string& absPath, std::string& errorOut);
    bool saveFile(const std::string& absPath, std::string& errorOut) const;
    const BPNode* find(int id) const;
    std::string toJson() const;
    bool fromJson(const std::string& text, std::string& errorOut);
};

struct BPContext {
    Scene* scene = nullptr;
    EntityId selfId = 0;
    ScriptInputState* input = nullptr;
    float time = 0;
    float deltaTime = 0;
    std::set<int> executedNodes;
    std::string error;
    bool hitError = false;
    std::map<std::string, double> variables;
    // timers: (wake time, node id)
    std::vector<std::pair<float, int>> timers;
};

class BlueprintVM {
public:
    void bind(const Blueprint* bp, Scene* scene, EntityId selfId) {
        bp_ = bp;
        ctx_.scene = scene;
        ctx_.selfId = selfId;
        ctx_.variables = bp ? bp->variables : std::map<std::string, double>{};
    }
    void beginPlay();
    void update(float dt, ScriptInputState* input, float time);
    void fireEvent(const std::string& eventName);

    std::set<int> lastExecuted() const { return lastExecuted_; }
    bool hasError() const { return ctx_.hitError; }
    std::string error() const { return ctx_.error; }

private:
    const Blueprint* bp_ = nullptr;
    BPContext ctx_;
    std::set<int> lastExecuted_;
    bool began_ = false;
    std::map<std::string, bool> edgeState_;

    bool runFrom(int nodeId, int depth = 0);
    bool evalPin(int nodeId, const std::string& pin, double& out, int depth = 0);
    const BPNode* node(int id) const;
    bool nextExec(int nodeId, const std::string& pin = "exec", int depth = 0);
    void paramValue(const BPNode& n, const std::string& key, double fallback, double& out,
                    int depth);
};

} // namespace aether
