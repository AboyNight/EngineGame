// AETHER ENGINE - physics: rigid bodies, collision resolution, raycasts.
// Deterministic fixed-step solver (60 Hz) with discrete AABB/sphere contacts.
#pragma once

#include <cstdint>
#include <functional>
#include <vector>

#include "../core/Math.h"
#include "../scene/Scene.h"

namespace aether {

class MeshLibrary;
extern MeshLibrary* g_boundsMeshes;

struct Collider {
    enum class Shape { Box, Sphere } shape = Shape::Box;
    Vec3 center;        // world center (entity position + box offset)
    Vec3 halfExtents;   // box
    float radius = 0.5f; // sphere
    bool isTrigger = false;
};

struct ContactEvent {
    EntityId a = 0, b = 0;
    Vec3 point;
    Vec3 normal;
    float impulse = 0;
};

struct RaycastHit {
    bool hit = false;
    EntityId entity = 0;
    Vec3 point, normal;
    float distance = 0;
};

class PhysicsWorld {
public:
    explicit PhysicsWorld(Scene* scene) : scene_(scene) {}

    void setGravity(const Vec3& g) { gravity_ = g; }
    Vec3 gravity() const { return gravity_; }

    // Advance the simulation by dt (seconds). Internally steps at fixed 1/60.
    void step(float dt);

    std::vector<ContactEvent> takeContactEvents() { return std::move(contactEvents_); }

    // Query API used by gameplay, blueprints and Python.
    RaycastHit raycast(const Vec3& origin, const Vec3& direction, float maxDistance = 1000.0f,
                       EntityId ignore = 0) const;
    bool sphereOverlap(const Vec3& center, float radius, EntityId ignore = 0) const;

    float waterLevelAt(const Vec3& pos) const; // returns water surface height or -1e30

private:
    struct Body {
        EntityId id = 0;
        Collider collider;
        Vec3 velocity;
        float mass = 1.0f;
        float friction = 0.6f;
        float restitution = 0.3f;
        float damping = 0.05f;
        float gravityScale = 1.0f;
        bool dynamic = false;
        bool kinematic = false;
        bool isTrigger = false;
        bool onGround = false;
    };

    Scene* scene_;
    Vec3 gravity_{0, -9.81f, 0};
    std::vector<ContactEvent> contactEvents_;

    void collectBodies(std::vector<Body>& out);
    void simulateStep(float dt);
    bool waterLevel(const std::vector<Body>& bodies, float& levelOut) const;
    static bool intersects(const Collider& a, const Collider& b, Vec3& normalOut, float& depthOut);
    void applyWaterBuoyancy(std::vector<Body>& bodies, float dt);
};

// CharacterController: kinematic capsule (approximated by a sphere stack)
// driven by input intents; resolves against the physics colliders.
struct CharacterInput {
    Vec2 moveAxis;      // -1..1 (x = strafe, y = forward)
    bool jump = false;
    bool sprint = false;
    Vec3 cameraForward; // movement is camera-relative
};

class CharacterController {
public:
    CharacterController(Scene* scene, PhysicsWorld* physics)
        : scene_(scene), physics_(physics) {}

    void update(EntityId id, const CharacterInput& input, float dt);
    bool isOnGround(EntityId id) const { return onGround_; }

private:
    Scene* scene_;
    PhysicsWorld* physics_;
    bool onGround_ = false;
    float verticalVelocity_ = 0;
};

} // namespace aether
