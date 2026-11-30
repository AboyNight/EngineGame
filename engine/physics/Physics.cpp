// AETHER ENGINE - physics implementation
#include "Physics.h"

#include <algorithm>
#include <cmath>

#include "../assets/Mesh.h"
#include "../core/Log.h"

namespace aether {

// MeshLibrary pointer injected at runtime so colliders can use real bounds.
MeshLibrary* g_boundsMeshes = nullptr;  // defined here, declared in Physics.h

static Collider colliderForEntity(const Entity& e) {
    Collider c;
    c.isTrigger = e.rigidBody && e.rigidBody->isTrigger;
    if (e.terrain) {
        // Terrain collision is handled analytically via heightAtWorld.
        c.shape = Collider::Shape::Box;
        c.halfExtents = {e.terrain->size * 0.5f, 1.0f, e.terrain->size * 0.5f};
        c.center = e.transform.position + Vec3(0, e.terrain->heightAtWorld(
                                                       e.transform.position.x, e.transform.position.z),
                                               0);
        return c;
    }
    if (e.water) {
        return c; // water is not a collider; buoyancy handles it
    }
    c.shape = Collider::Shape::Box;
    if (e.meshRenderer) {
        // Box from primitive/mesh bounds scaled by entity scale (v0.1 default).
        std::shared_ptr<Mesh> mesh;
        if (!e.meshRenderer->meshAsset.empty()) mesh = g_boundsMeshes ? g_boundsMeshes->get(e.meshRenderer->meshAsset) : nullptr;
        Vec3 he(0.5f);
        if (mesh && !mesh->positions.empty()) {
            Vec3 ext = (mesh->boundsMax - mesh->boundsMin) * 0.5f;
            he = Vec3(std::max(0.05f, ext.x), std::max(0.05f, ext.y), std::max(0.05f, ext.z));
        }
        c.halfExtents = Vec3(std::fabs(e.transform.scale.x) * he.x,
                             std::fabs(e.transform.scale.y) * he.y,
                             std::fabs(e.transform.scale.z) * he.z);
    } else if (e.character) {
        c.shape = Collider::Shape::Sphere;
        c.radius = e.character->radius;
        c.center = e.transform.position + Vec3(0, e.character->height * 0.5f, 0);
    } else {
        c.halfExtents = Vec3(0.5f) * Vec3(std::fabs(e.transform.scale.x),
                                          std::fabs(e.transform.scale.y),
                                          std::fabs(e.transform.scale.z));
    }
    c.center = e.transform.position + c.halfExtents * Vec3(0, 1, 0) * (e.meshRenderer ? 1.0f : 0.0f);
    if (e.meshRenderer) c.center = e.transform.position;
    return c;
}

void PhysicsWorld::collectBodies(std::vector<Body>& out) {
    for (auto* e : scene_->listEntities()) {
        if (!e->visible) continue;
        bool dynamicBody = e->rigidBody && e->rigidBody->bodyType == 1;
        bool kinematic = e->rigidBody && e->rigidBody->bodyType == 2;
        if (!e->terrain && !dynamicBody && !kinematic && !e->character) {
            // Static geometry: act as collider only if it has a mesh.
            if (!e->meshRenderer || e->meshRenderer->meshAsset.empty() ||
                e->meshRenderer->meshAsset == "builtin:cube" || !e->meshRenderer->visible)
                continue;
        }
        Body b;
        b.id = e->id;
        b.collider = colliderForEntity(*e);
        b.dynamic = dynamicBody;
        b.kinematic = kinematic;
        b.isTrigger = b.collider.isTrigger;
        if (e->rigidBody) {
            b.mass = std::max(0.01f, e->rigidBody->mass);
            b.friction = e->rigidBody->friction;
            b.restitution = e->rigidBody->restitution;
            b.damping = e->rigidBody->linearDamping;
            b.gravityScale = e->rigidBody->gravityScale;
            b.velocity = e->rigidBody->linearVelocity;
            if (e->rigidBody->shapeType == 1) {
                b.collider.shape = Collider::Shape::Sphere;
                Vec3 ext = b.collider.halfExtents;
                b.collider.radius = std::max(0.05f, std::min({ext.x, ext.y, ext.z}));
            }
        }
        out.push_back(b);
    }
}

bool PhysicsWorld::intersects(const Collider& a, const Collider& b, Vec3& normalOut,
                              float& depthOut) {
    if (a.shape == Collider::Shape::Sphere && b.shape == Collider::Shape::Sphere) {
        Vec3 d = b.center - a.center;
        float dist = d.length();
        float rSum = a.radius + b.radius;
        if (dist >= rSum || dist < 1e-8f) return false;
        normalOut = d / dist;
        depthOut = rSum - dist;
        return true;
    }
    // Sphere vs box or box vs box: clamp to closest point.
    Collider A = a, B = b;
    if (A.shape == Collider::Shape::Sphere && B.shape == Collider::Shape::Box) std::swap(A, B);
    bool flipped = false;
    if (A.shape == Collider::Shape::Box && B.shape == Collider::Shape::Sphere) flipped = true;
    if (A.shape == Collider::Shape::Box && B.shape == Collider::Shape::Box) {
        Vec3 d = B.center - A.center;
        Vec3 overlap = A.halfExtents + B.halfExtents - Vec3(std::fabs(d.x), std::fabs(d.y), std::fabs(d.z));
        if (overlap.x <= 0 || overlap.y <= 0 || overlap.z <= 0) return false;
        // minimal axis
        if (overlap.x <= overlap.y && overlap.x <= overlap.z) {
            normalOut = Vec3(d.x < 0 ? -1.f : 1.f, 0, 0);
            depthOut = overlap.x;
        } else if (overlap.y <= overlap.z) {
            normalOut = Vec3(0, d.y < 0 ? -1.f : 1.f, 0);
            depthOut = overlap.y;
        } else {
            normalOut = Vec3(0, 0, d.z < 0 ? -1.f : 1.f);
            depthOut = overlap.z;
        }
        return true;
    }
    // A = box, B = sphere
    Vec3 rel = B.center - A.center;
    Vec3 clamped = Vec3(clampf(rel.x, -A.halfExtents.x, A.halfExtents.x),
                        clampf(rel.y, -A.halfExtents.y, A.halfExtents.y),
                        clampf(rel.z, -A.halfExtents.z, A.halfExtents.z));
    Vec3 closest = A.center + clamped;
    Vec3 d = B.center - closest;
    float dist = d.length();
    if (dist >= B.radius || dist < 1e-8f) return false;
    normalOut = (dist > 1e-6f) ? d / dist : Vec3(0, 1, 0);
    if (flipped) normalOut = -normalOut;
    depthOut = B.radius - dist;
    return true;
}

void PhysicsWorld::applyWaterBuoyancy(std::vector<Body>& bodies, float dt) {
    (void)dt;
    float level;
    if (!waterLevel(bodies, level)) return;
    for (auto& b : bodies) {
        if (!b.dynamic) continue;
        float bottom = b.collider.center.y - (b.collider.shape == Collider::Shape::Sphere
                                                  ? b.collider.radius
                                                  : b.collider.halfExtents.y);
        if (bottom > level) continue;
        float submerged = std::clamp((level - bottom) /
                                         (2.0f * (b.collider.shape == Collider::Shape::Sphere
                                                      ? b.collider.radius
                                                      : b.collider.halfExtents.y)),
                                     0.f, 1.f);
        b.velocity.y += 9.81f * submerged * 1.35f * 0.016f * 60.0f * 0.016f; // damped buoyancy
        b.velocity.y *= 0.92f;
        b.velocity.x *= 0.96f;
        b.velocity.z *= 0.96f;
    }
}

bool PhysicsWorld::waterLevel(const std::vector<Body>&, float& levelOut) const {
    for (auto* e : scene_->listEntities()) {
        if (!e->water || !e->visible) continue;
        levelOut = e->transform.position.y + e->water->level;
        return true;
    }
    return false;
}

float PhysicsWorld::waterLevelAt(const Vec3& pos) const {
    for (auto* e : scene_->listEntities()) {
        if (!e->water || !e->visible) continue;
        float half = e->water->size * 0.5f;
        Vec3 c = e->transform.position;
        if (std::fabs(pos.x - c.x) <= half && std::fabs(pos.z - c.z) <= half)
            return c.y + e->water->level;
    }
    return -1e30f;
}

void PhysicsWorld::step(float dt) {
    const float fixedStep = 1.0f / 60.0f;
    float remaining = std::min(dt, 0.25f);
    while (remaining > 0) {
        float stepDt = std::min(fixedStep, remaining);
        remaining -= stepDt;
        simulateStep(stepDt);
    }
}

void PhysicsWorld::simulateStep(float dt) {
    std::vector<Body> bodies;
    collectBodies(bodies);

    // Integrate dynamics
    for (auto& b : bodies) {
        if (!b.dynamic || b.isTrigger) continue;
        b.velocity += gravity_ * b.gravityScale * dt;
        b.velocity *= std::exp(-b.damping * dt);
    }
    applyWaterBuoyancy(bodies, dt);

    // Terrain push-out for everything that can collide with it.
    for (auto& b : bodies) {
        if (b.dynamic && !b.isTrigger) {
            Entity* ent = scene_->getEntity(b.id);
            Entity* terrainEnt = scene_->firstTerrainEntity();
            if (ent && terrainEnt && terrainEnt->terrain) {
                float ground = terrainEnt->transform.position.y +
                               terrainEnt->terrain->heightAtWorld(ent->transform.position.x,
                                                                  ent->transform.position.z);
                float bottom = ent->transform.position.y -
                               (b.collider.shape == Collider::Shape::Sphere
                                    ? b.collider.radius
                                    : b.collider.halfExtents.y);
                if (bottom < ground) {
                    ent->transform.position.y += ground - bottom;
                    if (b.velocity.y < 0) {
                        ContactEvent ev;
                        ev.a = b.id;
                        ev.b = terrainEnt->id;
                        ev.normal = Vec3(0, 1, 0);
                        ev.impulse = -b.velocity.y;
                        contactEvents_.push_back(ev);
                        b.velocity.y = -b.velocity.y * b.restitution;
                        if (std::fabs(b.velocity.y) < 1.0f) b.velocity.y = 0;
                        b.velocity.x *= (1.0f - b.friction * 0.1f);
                        b.velocity.z *= (1.0f - b.friction * 0.1f);
                    }
                    b.onGround = true;
                }
            }
        }
    }

    // Pairwise collision resolution (dynamic vs anything solid).
    for (size_t i = 0; i < bodies.size(); i++) {
        Body& a = bodies[i];
        if (!a.dynamic || a.isTrigger) continue;
        Entity* ea = scene_->getEntity(a.id);
        if (!ea) continue;
        for (size_t j = 0; j < bodies.size(); j++) {
            if (i == j) continue;
            Body& b = bodies[j];
            if (b.isTrigger) continue;
            Vec3 normal;
            float depth;
            if (!intersects(a.collider, b.collider, normal, depth)) continue;
            // Push the dynamic body out along the normal (from b towards a).
            Vec3 push = normal * depth;
            if (dot(normal, a.collider.center - b.collider.center) < 0) normal = -normal;
            ea->transform.position += push * 0.5f;
            float vn = dot(a.velocity, normal);
            if (vn < 0) {
                ContactEvent ev;
                ev.a = a.id;
                ev.b = b.id;
                ev.normal = normal;
                ev.impulse = -vn * a.mass;
                contactEvents_.push_back(ev);
                a.velocity -= normal * vn * (1.0f + a.restitution);
            }
            a.collider.center = ea->transform.position + a.collider.halfExtents;
        }
    }

    // Write dynamic positions back (already mutated in place via entity pointer).

    // Apply velocities to entities and persist them for the next step.
    for (auto& b : bodies) {
        if (!b.dynamic || b.isTrigger) continue;
        Entity* ent = scene_->getEntity(b.id);
        if (!ent) continue;
        ent->transform.position += b.velocity * dt;
        if (ent->rigidBody) ent->rigidBody->linearVelocity = b.velocity;
    }

    if (contactEvents_.size() > 512) contactEvents_.erase(contactEvents_.begin(), contactEvents_.end() - 512);
}

RaycastHit PhysicsWorld::raycast(const Vec3& origin, const Vec3& direction, float maxDistance,
                                 EntityId ignore) const {
    RaycastHit out;
    Vec3 dir = direction.normalized();
    float best = maxDistance;
    for (auto* e : scene_->listEntities()) {
        if (!e->visible || e->id == ignore) continue;
        // Terrain: ray-march the heightfield.
        if (e->terrain) {
            float t = 0;
            float lastH = origin.y - (e->transform.position.y +
                                      e->terrain->heightAtWorld(origin.x, origin.z));
            for (int i = 1; i <= 256 && t < best; i++) {
                t += std::max(0.25f, best / 256.0f);
                Vec3 p = origin + dir * t;
                float h = e->transform.position.y + e->terrain->heightAtWorld(p.x, p.z);
                if (p.y <= h) {
                    // refine
                    float lo = t - std::max(0.25f, best / 256.0f), hi = t;
                    for (int k = 0; k < 12; k++) {
                        float mid = (lo + hi) * 0.5f;
                        Vec3 pm = origin + dir * mid;
                        float hm = e->transform.position.y + e->terrain->heightAtWorld(pm.x, pm.z);
                        if (pm.y <= hm) hi = mid;
                        else lo = mid;
                    }
                    best = hi;
                    out.hit = true;
                    out.entity = e->id;
                    out.point = origin + dir * best;
                    out.normal = Vec3(0, 1, 0);
                    out.distance = best;
                    break;
                }
                (void)lastH;
            }
            continue;
        }
        // Water surface plane.
        if (e->water) {
            float level = e->transform.position.y + e->water->level;
            if (dir.y != 0) {
                float t = (level - origin.y) / dir.y;
                if (t > 0 && t < best) {
                    Vec3 p = origin + dir * t;
                    float half = e->water->size * 0.5f;
                    if (std::fabs(p.x - e->transform.position.x) <= half &&
                        std::fabs(p.z - e->transform.position.z) <= half) {
                        best = t;
                        out.hit = true;
                        out.entity = e->id;
                        out.point = p;
                        out.normal = Vec3(0, 1, 0);
                        out.distance = best;
                    }
                }
            }
            continue;
        }
        // Box colliders (slab method).
        if (!e->meshRenderer) continue;
        Vec3 he = Vec3(std::fabs(e->transform.scale.x) * 0.5f,
                       std::fabs(e->transform.scale.y) * 0.5f,
                       std::fabs(e->transform.scale.z) * 0.5f);
        Vec3 bmin = e->transform.position - he;
        Vec3 bmax = e->transform.position + he;
        float tmin = 0, tmax = best;
        bool hitBox = true;
        for (int axis = 0; axis < 3; axis++) {
            float d = dir[axis], o = origin[axis];
            if (std::fabs(d) < 1e-8f) {
                if (o < bmin[axis] || o > bmax[axis]) {
                    hitBox = false;
                    break;
                }
                continue;
            }
            float t1 = (bmin[axis] - o) / d, t2 = (bmax[axis] - o) / d;
            if (t1 > t2) std::swap(t1, t2);
            tmin = std::max(tmin, t1);
            tmax = std::min(tmax, t2);
            if (tmin > tmax) {
                hitBox = false;
                break;
            }
        }
        if (hitBox && tmin < best && tmin > 0.0001f) {
            best = tmin;
            out.hit = true;
            out.entity = e->id;
            out.point = origin + dir * best;
            out.distance = best;
            out.normal = Vec3(0, 1, 0);
        }
    }
    return out;
}

bool PhysicsWorld::sphereOverlap(const Vec3& center, float radius, EntityId ignore) const {
    for (auto* e : scene_->listEntities()) {
        if (!e->visible || e->id == ignore || !e->meshRenderer) continue;
        Collider c = colliderForEntity(*e);
        Vec3 rel = center - c.center;
        if (c.shape == Collider::Shape::Sphere) {
            if ((rel).length() < radius + c.radius) return true;
        } else {
            Vec3 clamped = Vec3(clampf(rel.x, -c.halfExtents.x, c.halfExtents.x),
                                clampf(rel.y, -c.halfExtents.y, c.halfExtents.y),
                                clampf(rel.z, -c.halfExtents.z, c.halfExtents.z));
            if ((rel - clamped).length() < radius) return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// CharacterController
// ---------------------------------------------------------------------------
void CharacterController::update(EntityId id, const CharacterInput& input, float dt) {
    Entity* e = scene_->getEntity(id);
    if (!e || !e->character) return;
    const CharacterControllerComponent& cc = *e->character;

    Vec3 fwd = input.cameraForward;
    fwd.y = 0;
    if (fwd.lengthSq() < 1e-6f) fwd = Vec3(0, 0, -1);
    fwd = fwd.normalized();
    Vec3 right = cross(fwd, Vec3(0, 1, 0)).normalized();

    float speed = input.sprint ? cc.runSpeed : cc.walkSpeed;
    Vec3 desired = (fwd * input.moveAxis.y + right * input.moveAxis.x) * speed;

    // Terrain following
    float groundY = -1e30f;
    Entity* terrainEnt = scene_->firstTerrainEntity();
    if (terrainEnt && terrainEnt->terrain)
        groundY = terrainEnt->transform.position.y +
                  terrainEnt->terrain->heightAtWorld(e->transform.position.x, e->transform.position.z);

    e->transform.position += desired * dt;

    // Gravity / jump
    verticalVelocity_ -= cc.gravity * dt;
    if (input.jump && onGround_) {
        verticalVelocity_ = cc.jumpForce;
        onGround_ = false;
    }
    e->transform.position.y += verticalVelocity_ * dt;

    // Static obstacles (raycast forward at knee height)
    if (desired.lengthSq() > 1e-8f) {
        Vec3 knee = e->transform.position + Vec3(0, cc.height * 0.4f, 0);
        auto hit = physics_->raycast(knee, desired.normalized(), cc.radius + 0.4f, id);
        if (hit.hit) {
            Vec3 slide = desired - hit.normal * dot(desired, hit.normal);
            e->transform.position -= desired * dt;
            e->transform.position += slide.normalized() * speed * dt * 0.5f;
        }
    }

    if (e->transform.position.y <= groundY + 0.001f) {
        e->transform.position.y = groundY;
        verticalVelocity_ = 0;
        onGround_ = true;
    } else {
        onGround_ = false;
    }
}

} // namespace aether
