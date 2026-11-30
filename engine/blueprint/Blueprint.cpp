// AETHER ENGINE - Blueprint VM implementation
#include "Blueprint.h"

#include <cmath>
#include <cstdlib>

#include "../../third_party/nlohmann/json.hpp"
#include "../core/Log.h"

namespace aether {

using json = nlohmann::json;

// ---------------------------------------------------------------------------
// Blueprint (graph container)
// ---------------------------------------------------------------------------
bool Blueprint::fromJson(const std::string& text, std::string& errorOut) {
    json j = json::parse(text, nullptr, false);
    if (j.is_discarded()) {
        errorOut = "invalid blueprint json";
        return false;
    }
    if (j.contains("variables"))
        for (auto& [k, v] : j["variables"].items()) variables[k] = v.get<double>();
    nodes.clear();
    links.clear();
    if (j.contains("nodes"))
        for (auto& nj : j["nodes"]) {
            BPNode n;
            n.id = nj.value("id", 0);
            n.type = nj.value("type", "");
            n.x = nj.value("x", 0.f);
            n.y = nj.value("y", 0.f);
            if (nj.contains("params"))
                for (auto& [k, v] : nj["params"].items()) n.params[k] = v.is_string()
                                                                      ? v.get<std::string>()
                                                                      : v.dump();
            nodes.push_back(n);
        }
    if (j.contains("links"))
        for (auto& lj : j["links"]) {
            BPLink l;
            if (lj.contains("from") && lj["from"].size() >= 2) {
                l.fromNode = lj["from"][0].get<int>();
                l.fromPin = lj["from"][1].get<std::string>();
            }
            if (lj.contains("to") && lj["to"].size() >= 2) {
                l.toNode = lj["to"][0].get<int>();
                l.toPin = lj["to"][1].get<std::string>();
            }
            links.push_back(l);
        }
    return true;
}

std::string Blueprint::toJson() const {
    json j;
    j["format"] = "aether-blueprint";
    j["name"] = name;
    for (auto& [k, v] : variables) j["variables"][k] = v;
    for (auto& n : nodes) {
        json nj;
        nj["id"] = n.id;
        nj["type"] = n.type;
        nj["x"] = n.x;
        nj["y"] = n.y;
        for (auto& [k, v] : n.params) nj["params"][k] = v;
        j["nodes"].push_back(nj);
    }
    for (auto& l : links)
        j["links"].push_back({{"from", {l.fromNode, l.fromPin}}, {"to", {l.toNode, l.toPin}}});
    return j.dump(1);
}

bool Blueprint::loadFile(const std::string& absPath, std::string& errorOut) {
    FILE* f = fopen(absPath.c_str(), "rb");
    if (!f) {
        errorOut = "cannot open blueprint: " + absPath;
        return false;
    }
    std::string text;
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) text.append(buf, n);
    fclose(f);
    return fromJson(text, errorOut);
}

bool Blueprint::saveFile(const std::string& absPath, std::string& errorOut) const {
    FILE* f = fopen(absPath.c_str(), "wb");
    if (!f) {
        errorOut = "cannot write blueprint: " + absPath;
        return false;
    }
    std::string text = toJson();
    fwrite(text.data(), 1, text.size(), f);
    fclose(f);
    return true;
}

const BPNode* Blueprint::find(int id) const {
    for (auto& n : nodes)
        if (n.id == id) return &n;
    return nullptr;
}

// ---------------------------------------------------------------------------
// VM
// ---------------------------------------------------------------------------
const BPNode* BlueprintVM::node(int id) const { return bp_ ? bp_->find(id) : nullptr; }

void BlueprintVM::beginPlay() {
    if (!bp_) return;
    ctx_.variables = bp_->variables;
    began_ = true;
    for (auto& n : bp_->nodes)
        if (n.type == "EventBeginPlay") {
            runFrom(n.id);
        }
    lastExecuted_ = ctx_.executedNodes;
}

void BlueprintVM::fireEvent(const std::string& eventName) {
    if (!bp_) return;
    for (auto& n : bp_->nodes)
        if (n.type == "EventCustom" && n.params.count("event") && n.params.at("event") == eventName)
            runFrom(n.id);
    lastExecuted_ = ctx_.executedNodes;
}

void BlueprintVM::update(float dt, ScriptInputState* input, float time) {
    if (!bp_ || !began_) return;
    ctx_.deltaTime = dt;
    ctx_.time = time;
    ctx_.input = input;

    // Wake timers.
    std::vector<std::pair<float, int>> still;
    for (auto& [wake, nodeId] : ctx_.timers) {
        if (wake <= time) runFrom(nodeId);
        else still.push_back({wake, nodeId});
    }
    ctx_.timers = still;

    for (auto& n : bp_->nodes) {
        if (n.type == "EventUpdate") runFrom(n.id);
        else if (n.type == "EventKey" && n.params.count("key") && input &&
                 input->pressed(n.params.at("key"))) {
            std::string edgeKey = "__edge_" + std::to_string(n.id);
            bool wasDown = edgeState_.count(edgeKey) && edgeState_[edgeKey];
            edgeState_[edgeKey] = true;
            if (!wasDown) runFrom(n.id);  // fire on key-down edge
        }
    }
    // clear edges for keys no longer pressed
    for (auto it = edgeState_.begin(); it != edgeState_.end();) {
        if (it->first.rfind("__edge_", 0) == 0) {
            auto& n0 = it->first;
            (void)n0;
        }
        ++it;
    }
    for (auto& n : bp_->nodes)
        if (n.type == "EventKey" && n.params.count("key") && input && !input->pressed(n.params.at("key")))
            edgeState_["__edge_" + std::to_string(n.id)] = false;

    lastExecuted_ = ctx_.executedNodes;
    ctx_.executedNodes.clear();
}

bool BlueprintVM::nextExec(int nodeId, const std::string& pin, int depth) {
    if (!bp_) return false;
    for (auto& l : bp_->links)
        if (l.fromNode == nodeId && l.fromPin == pin) return runFrom(l.toNode, depth + 1);
    return true;  // unconnected exec output = end of chain
}

void BlueprintVM::paramValue(const BPNode& n, const std::string& key, double fallback,
                             double& out, int depth) {
    // A data link into "<key>" wins over the literal parameter.
    for (auto& l : bp_->links)
        if (l.toNode == n.id && l.toPin == key) {
            double v;
            if (evalPin(l.fromNode, l.fromPin.empty() ? "value" : l.fromPin, v, depth + 1)) {
                out = v;
                return;
            }
        }
    auto it = n.params.find(key);
    if (it != n.params.end()) out = atof(it->second.c_str());
    else out = fallback;
}

bool BlueprintVM::evalPin(int nodeId, const std::string& pin, double& out, int depth) {
    const BPNode* n = node(nodeId);
    if (!n) {
        ctx_.error = "unknown node id " + std::to_string(nodeId);
        ctx_.hitError = true;
        return false;
    }
    ctx_.executedNodes.insert(nodeId);
    if (depth > 64) {
        ctx_.error = "data recursion too deep (cycle?)";
        ctx_.hitError = true;
        return false;
    }
    const std::string& t = n->type;
    if (t == "Number") {
        paramValue(*n, "value", 0, out, depth);
        return true;
    }
    if (t == "Variable") {
        std::string name = n->params.count("name") ? n->params.at("name") : "";
        out = ctx_.variables.count(name) ? ctx_.variables[name] : 0;
        return true;
    }
    if (t == "KeyDown") {
        std::string key = n->params.count("key") ? n->params.at("key") : "";
        out = (ctx_.input && ctx_.input->pressed(key)) ? 1 : 0;
        return true;
    }
    if (t == "Time") {
        out = ctx_.time;
        return true;
    }
    if (t == "Random") {
        double lo = 0, hi = 1;
        paramValue(*n, "min", 0, lo, depth);
        paramValue(*n, "max", 1, hi, depth);
        out = lo + (hi - lo) * float(std::rand() % 10000) / 10000.0f;
        return true;
    }
    if (t == "PositionX" || t == "PositionY" || t == "PositionZ") {
        Entity* e = ctx_.scene ? ctx_.scene->getEntity(ctx_.selfId) : nullptr;
        if (!e) return false;
        out = t == "PositionX" ? e->transform.position.x
              : t == "PositionY" ? e->transform.position.y
                                 : e->transform.position.z;
        return true;
    }
    if (t == "Math") {
        std::string op = n->params.count("op") ? n->params.at("op") : "add";
        double a = 0, b = 0;
        paramValue(*n, "a", 0, a, depth);
        paramValue(*n, "b", 0, b, depth);
        if (op == "add") out = a + b;
        else if (op == "sub") out = a - b;
        else if (op == "mul") out = a * b;
        else if (op == "div") out = std::fabs(b) < 1e-9 ? 0 : a / b;
        else if (op == "sin") out = std::sin(a);
        else if (op == "cos") out = std::cos(a);
        else {
            ctx_.error = "Math op '" + op + "' inconnu";
            ctx_.hitError = true;
            return false;
        }
        return true;
    }
    if (t == "Compare") {
        std::string op = n->params.count("op") ? n->params.at("op") : "gt";
        double a = 0, b = 0;
        paramValue(*n, "a", 0, a, depth);
        paramValue(*n, "b", 0, b, depth);
        out = (op == "gt" && a > b) || (op == "lt" && a < b) || (op == "eq" && a == b) ||
              (op == "ge" && a >= b) || (op == "le" && a <= b) || (op == "ne" && a != b);
        return true;
    }
    // Non-data node used as data source: error
    ctx_.error = "node '" + t + "' does not output a value";
    ctx_.hitError = true;
    return false;
}

bool BlueprintVM::runFrom(int nodeId, int depth) {
    if (depth > 256) {
        ctx_.error = "execution too deep (cycle in exec graph?)";
        ctx_.hitError = true;
        return false;
    }
    const BPNode* n = node(nodeId);
    if (!n) {
        ctx_.error = "unknown node id " + std::to_string(nodeId);
        ctx_.hitError = true;
        return false;
    }
    ctx_.executedNodes.insert(nodeId);
    const std::string& t = n->type;
    Entity* self = ctx_.scene ? ctx_.scene->getEntity(ctx_.selfId) : nullptr;

    if (t == "EventBeginPlay" || t == "EventUpdate") return nextExec(nodeId, "exec", depth);
    if (t == "EventKey") return nextExec(nodeId, "exec", depth);

    if (t == "Print") {
        double v = 0;
        paramValue(*n, "value", 0, v, depth);
        std::string msg = n->params.count("text") ? n->params.at("text") : "";
        Log::info("[bp] " + (msg.empty() ? std::to_string(v) : msg + " " + std::to_string(v)));
        return nextExec(nodeId, "exec", depth);
    }
    if (t == "SetVariable") {
        std::string name = n->params.count("name") ? n->params.at("name") : "";
        paramValue(*n, "value", 0, ctx_.variables[name], depth);
        return nextExec(nodeId, "exec", depth);
    }
    if (t == "Branch") {
        double cond = 0;
        paramValue(*n, "condition", 0, cond, depth);
        return nextExec(nodeId, cond != 0 ? "true" : "false", depth);
    }
    if (t == "Sequence") {
        if (!nextExec(nodeId, "then_0", depth)) return false;
        if (!nextExec(nodeId, "then_1", depth)) return false;
        return nextExec(nodeId, "then_2", depth);
    }
    if (t == "Delay") {
        double seconds = 1;
        paramValue(*n, "seconds", 1, seconds, depth);
        ctx_.timers.push_back({ctx_.time + float(seconds), 0});
        // store continuation: rerun of the linked exec target after wake
        for (auto& l : bp_->links)
            if (l.fromNode == nodeId && l.fromPin == "exec") ctx_.timers.back().second = l.toNode;
        return true;
    }
    if (t == "ForLoop") {
        double first = 0, last = 0;
        paramValue(*n, "first", 0, first, depth);
        paramValue(*n, "last", 3, last, depth);
        for (int i = int(first); i <= int(last); i++) {
            // loop index exposed as variable "loop_index"
            ctx_.variables["loop_index"] = i;
            if (!nextExec(nodeId, "body", depth)) return false;
        }
        return nextExec(nodeId, "done", depth);
    }
    if (t == "Move" || t == "SetPosition") {
        if (!self) return true;
        double dx = 0, dy = 0, dz = 0, speed = 1;
        paramValue(*n, "dx", 0, dx, depth);
        paramValue(*n, "dy", 0, dy, depth);
        paramValue(*n, "dz", 0, dz, depth);
        paramValue(*n, "speed", 1, speed, depth);
        if (t == "SetPosition") {
            self->transform.position = Vec3(float(dx), float(dy), float(dz));
        } else {
            float len = float(std::sqrt(dx * dx + dy * dy + dz * dz));
            if (len > 1e-6f)
                self->transform.position +=
                    Vec3(float(dx), float(dy), float(dz)) / len *
                    float(speed * ctx_.deltaTime);
        }
        return nextExec(nodeId, "exec", depth);
    }
    if (t == "Rotate") {
        if (!self) return true;
        double degPerSec = 0, axis = 1;
        paramValue(*n, "degPerSec", 0, degPerSec, depth);
        paramValue(*n, "axis", 1, axis, depth);
        Vec3& r = self->transform.rotationEulerDeg;
        if (axis == 0) r.x += float(degPerSec * ctx_.deltaTime);
        else if (axis == 1) r.y += float(degPerSec * ctx_.deltaTime);
        else r.z += float(degPerSec * ctx_.deltaTime);
        return nextExec(nodeId, "exec", depth);
    }
    if (t == "SetScale") {
        if (!self) return true;
        double s = 1;
        paramValue(*n, "scale", 1, s, depth);
        self->transform.scale = Vec3(float(s));
        return nextExec(nodeId, "exec", depth);
    }
    if (t == "ToggleVisibility") {
        if (self) self->visible = !self->visible;
        return nextExec(nodeId, "exec", depth);
    }
    if (t == "Spawn") {
        if (!ctx_.scene) return true;
        std::string name = n->params.count("name") ? n->params.at("name") : "Spawned";
        std::string mesh = n->params.count("mesh") ? n->params.at("mesh") : "";
        double x = 0, y = 0, z = 0;
        paramValue(*n, "x", 0, x, depth);
        paramValue(*n, "y", 0, y, depth);
        paramValue(*n, "z", 0, z, depth);
        Entity* e = ctx_.scene->createEntity(name);
        e->transform.position = Vec3(float(x), float(y), float(z));
        e->add(ComponentKind::MeshRenderer);
        e->meshRenderer->meshAsset = mesh;
        ctx_.variables["last_spawned"] = double(e->id);
        return nextExec(nodeId, "exec", depth);
    }
    if (t == "Destroy") {
        double target = 0;
        paramValue(*n, "entity", double(ctx_.selfId), target, depth);
        if (ctx_.scene) ctx_.scene->destroyEntity(EntityId(target));
        return true;  // graph owner may be gone; stop the chain
    }
    if (t == "SaveGame" || t == "LoadGame") {
        std::string slot = n->params.count("slot") ? n->params.at("slot") : "slot_01";
        // persistence handled via the scripting host; log for v0.1
        Log::info(std::string("[bp] ") + (t == "SaveGame" ? "save" : "load") + " " + slot);
        return nextExec(nodeId, "exec", depth);
    }

    ctx_.error = "type de node inconnu: '" + t + "'";
    ctx_.hitError = true;
    return false;
}

} // namespace aether
