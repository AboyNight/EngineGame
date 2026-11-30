// AETHER ENGINE - game runtime implementation
#include "GameRuntime.h"

#include <set>

#include "../core/Log.h"

namespace aether {

GameRuntime::GameRuntime(const std::string& projectRoot)
    : projectRoot_(projectRoot), assets_(projectRoot), physics_(&scene_), saves_(projectRoot + "/Saves"), characterCtl_(&scene_, &physics_) {
    g_boundsMeshes = &meshes_;
    renderer_.setLibraries(&meshes_, &materials_);
    scripts_.projectRoot = projectRoot;
    scripts_.scene = &scene_;
}

bool GameRuntime::loadScene(const std::string& sceneRelPath, std::string& errorOut) {
    std::string abs = assets_.absolute(sceneRelPath);
    if (!scene_.loadFromFile(abs, errorOut)) return false;
    assets_.rescan();
    meshes_.clear();
    materials_.clear();
    scene_.scenePath = sceneRelPath;

    // Validate referenced assets, report missing ones.
    for (auto* e : scene_.listEntities()) {
        if (e->meshRenderer && !e->meshRenderer->meshAsset.empty() &&
            !assets_.exists(e->meshRenderer->meshAsset) &&
            e->meshRenderer->meshAsset.rfind("builtin:", 0) != 0)
            Log::warning("missing mesh asset: " + e->meshRenderer->meshAsset + " (entity " + e->name + ")");
        if (e->script && !e->script->scriptAsset.empty() && !assets_.exists(e->script->scriptAsset))
            Log::warning("missing script asset: " + e->script->scriptAsset + " (entity " + e->name + ")");
    }

    // Attach scripts + blueprints.
    scripts_.finalize();
    blueprints_.clear();
    bpVMs_.clear();
    for (auto* e : scene_.listEntities()) {
        if (e->script && !e->script->scriptAsset.empty()) {
            std::string err;
            if (!scripts_.attach(e->id, projectRoot_, e->script->scriptAsset, e->script->variables, err))
                Log::error("script attach failed on '" + e->name + "': " + err);
        }
        if (e->blueprint && !e->blueprint->blueprintAsset.empty()) {
            std::string absBp = assets_.absolute(e->blueprint->blueprintAsset);
            Blueprint bp;
            std::string err;
            if (bp.loadFile(absBp, err)) {
                bp.name = e->blueprint->blueprintAsset;
                blueprints_[e->id] = std::move(bp);
                bpVMs_[e->id].bind(&blueprints_[e->id], &scene_, e->id);
            } else {
                Log::error("blueprint load failed: " + err);
            }
        }
    }
    loaded_ = true;
    Log::info("scene loaded: " + sceneRelPath + " (" + std::to_string(scene_.count()) + " entities)");
    return true;
}

void GameRuntime::startPlay() {
    if (!loaded_) return;
    playTime_ = 0;
    playing_ = true;
    scripts_.beginPlay();
    for (auto& [id, vm] : bpVMs_) vm.beginPlay();
    possessFirstCharacter();
    Log::info("play started");
}

bool GameRuntime::possessFirstCharacter() {
    for (auto* e : scene_.listEntities())
        if (e->character && e->character->playable) {
            possessedId_ = e->id;
            return true;
        }
    possessedId_ = 0;
    return false;
}

void GameRuntime::tick(float dt, GameInput* input) {
    if (!loaded_) return;
    playTime_ += dt;

    // Day/night cycle advance happens in the renderer via Sun; scripts + physics:
    scripts_.update(dt, input ? &input->keys : nullptr, playTime_);
    for (auto& [id, vm] : bpVMs_) vm.update(dt, input ? &input->keys : nullptr, playTime_);
    bpExecuted_.clear();
    for (auto& [id, vm] : bpVMs_) {
        auto ex = vm.lastExecuted();
        bpExecuted_.insert(ex.begin(), ex.end());
    }

    if (playing_ && possessedId_ && input) {
        CharacterInput ci;
        ci.moveAxis = input->keys.pressed("forward") ? Vec2(ci.moveAxis.x, 1) : ci.moveAxis;
        if (input->keys.pressed("back")) ci.moveAxis = Vec2(ci.moveAxis.x, ci.moveAxis.y - 1);
        if (input->keys.pressed("left")) ci.moveAxis = Vec2(ci.moveAxis.x - 1, ci.moveAxis.y);
        if (input->keys.pressed("right")) ci.moveAxis = Vec2(ci.moveAxis.x + 1, ci.moveAxis.y);
        ci.jump = input->keys.pressed("jump");
        ci.sprint = input->keys.pressed("run");
        Entity* p = scene_.getEntity(possessedId_);
        if (p) {
            // Look yaw accumulates from mouse deltas.
            p->transform.rotationEulerDeg.y += input->lookYawDelta * 57.2958f;
            ci.cameraForward = p->transform.rotation().rotate(Vec3(0, 0, -1));
            if (p->character->cameraMode == 0)  // first person pitch on a child? v0.1: none
                ci.cameraForward = p->transform.rotation().rotate(Vec3(0, 0, -1));
        }
        characterCtl_.update(possessedId_, ci, dt);
    }

    physics_.step(dt);
    lastContacts_ = physics_.takeContactEvents();
}

void GameRuntime::render(const Mat4& view, const Mat4& proj, const Vec3& camPos,
                         const RenderSettings& settings, int width, int height) {
    if (width > 0 && height > 0 &&
        (renderer_.framebuffer().width != width || renderer_.framebuffer().height != height))
        renderer_.framebuffer().resize(width, height);
    renderer_.render(scene_, view, proj, camPos, settings);
}

} // namespace aether
