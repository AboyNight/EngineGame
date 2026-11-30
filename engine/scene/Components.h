// AETHER ENGINE - built-in components.
// All component fields flow through visit(PropVisitor&) so the Inspector and
// the scene serializer are automatically in sync.
#pragma once

#include <string>
#include <vector>

#include "../core/Math.h"
#include "Prop.h"

namespace aether {

enum class LightType { Directional = 0, Point = 1, Spot = 2 };

struct Transform {
    Vec3 position{0, 0, 0};
    Vec3 rotationEulerDeg{0, 0, 0}; // degrees, YXZ
    Vec3 scale{1, 1, 1};

    Quat rotation() const {
        return Quat::fromEuler({rotationEulerDeg.x * 3.14159265f / 180.f,
                                rotationEulerDeg.y * 3.14159265f / 180.f,
                                rotationEulerDeg.z * 3.14159265f / 180.f});
    }
    Mat4 matrix() const { return Mat4::trs(position, rotation(), scale); }
};

struct MeshRendererComponent {
    std::string meshAsset;      // path within project, e.g. "Models/cube.obj"
    std::string materialAsset;  // e.g. "Materials/rock.amat"
    bool visible = true;
    bool castShadows = true;
    bool receiveShadows = true;
    int lodBias = 0;            // 0 = auto LOD

    void visit(PropVisitor& v) {
        v.asset("Mesh", meshAsset, "Mesh", "Mesh", "3D model used by this object (OBJ).");
        v.asset("Material", materialAsset, "Material", "Mesh",
                "Material applied to every triangle of the mesh.");
        v.property("Cast Shadows", castShadows, "Rendering", "Object casts shadow map shadows.");
        v.property("Receive Shadows", receiveShadows, "Rendering");
    }
};

struct LightComponent {
    int type = 0; // LightType
    Vec3 color{1, 1, 1};
    float intensity = 10.0f;
    float range = 25.0f;
    float innerAngleDeg = 30.0f;
    float outerAngleDeg = 45.0f;
    bool castShadows = true;

    void visit(PropVisitor& v) {
        v.enumeration("Type", type, {"Directional", "Point", "Spot"}, "Light",
                      "Directional = sun-like. Point = omni. Spot = cone.");
        v.color("Color", color, "Light");
        v.property("Intensity", intensity, "Light", "Light power in engine units.");
        v.property("Range", range, "Light", "Attenuation distance (Point/Spot).");
        v.property("Inner Angle", innerAngleDeg, "Light", "Spot cone inner angle (degrees).");
        v.property("Outer Angle", outerAngleDeg, "Light", "Spot cone outer angle (degrees).");
        v.property("Cast Shadows", castShadows, "Light", "Shadow map casting (directional only in v0.1).");
    }
};

struct SunComponent {
    float timeOfDay = 10.5f;   // hours 0..24 - drives sun direction
    float intensity = 3.2f;
    float temperature = 5600.0f; // kelvin-ish, drives color
    float sunSize = 1.0f;      // apparent disc size
    bool shadows = true;
    bool dayNightCycle = false;
    float cycleSpeed = 0.05f;  // hours per second

    void visit(PropVisitor& v) {
        v.property("Time of Day", timeOfDay, "Sun", "Hour of day, 0..24. Drives sun direction and color.");
        v.property("Intensity", intensity, "Sun");
        v.property("Temperature", temperature, "Sun", "Color temperature in kelvin.");
        v.property("Sun Size", sunSize, "Sun", "Apparent disc size in the sky.");
        v.property("Shadows", shadows, "Sun");
        v.property("Day/Night Cycle", dayNightCycle, "Sun", "Animate time of day automatically.");
        v.property("Cycle Speed", cycleSpeed, "Sun", "Hours of daylight per real second.");
    }

    Vec3 sunDirection() const {
        // Sun rises in +X, sets in -X; zenith at 12h.
        float angle = (timeOfDay / 24.0f) * 6.2831853f - 1.5707963f;
        float elev = std::sin(angle);
        float horiz = std::cos(angle);
        return Vec3(-horiz, elev, -0.25f).normalized();
    }
    Vec3 sunColor() const {
        // Simple blackbody-ish ramp: warm at low elevation, white at zenith.
        float t = clampf(sunDirection().y, 0.0f, 1.0f);
        Vec3 warm{1.0f, 0.45f, 0.15f};
        Vec3 white{1.0f, 0.96f, 0.9f};
        Vec3 c = lerp(warm, white, t * t);
        if (temperature < 4500) c = lerp(Vec3{1, 0.7f, 0.4f}, c, (temperature - 2000) / 2500.f);
        return c;
    }
};

struct SkyComponent {
    Vec3 zenithColor{0.16f, 0.36f, 0.75f};
    Vec3 horizonColor{0.72f, 0.82f, 0.94f};
    Vec3 sunsetColor{0.98f, 0.48f, 0.22f};
    float atmosphereDensity = 1.0f;
    float starIntensity = 0.0f;   // 0..1, fades in at night
    bool drawStars = true;

    void visit(PropVisitor& v) {
        v.color("Zenith Color", zenithColor, "Sky");
        v.color("Horizon Color", horizonColor, "Sky");
        v.color("Sunset Color", sunsetColor, "Sky", "Tint applied when the sun is low.");
        v.property("Atmosphere Density", atmosphereDensity, "Sky", "Scattering strength.");
        v.property("Stars", drawStars, "Sky", "Show stars at night.");
        v.property("Star Intensity", starIntensity, "Sky");
    }
};

struct CloudsComponent {
    bool enabled = true;
    float coverage = 0.45f;     // 0..1
    float density = 0.6f;
    float altitude = 600.0f;
    float thickness = 1.0f;
    Vec3 color{1, 1, 1};
    float windSpeed = 4.0f;
    Vec3 windDirection{1.0f, 0.0f, 0.3f};
    float shadowOpacity = 0.35f;
    float renderDistance = 12000.0f;

    void visit(PropVisitor& v) {
        v.property("Coverage", coverage, "Clouds", "0 = clear sky, 1 = overcast.");
        v.property("Density", density, "Clouds");
        v.property("Altitude", altitude, "Clouds");
        v.property("Thickness", thickness, "Clouds");
        v.color("Color", color, "Clouds");
        v.property("Wind Speed", windSpeed, "Clouds", "Cloud drift speed (m/s).");
        v.vec3("Wind Direction", windDirection, "Clouds");
        v.property("Shadow Opacity", shadowOpacity, "Clouds");
        v.property("Render Distance", renderDistance, "Clouds");
    }
};

struct FogComponent {
    bool enabled = true;
    float density = 0.012f;
    Vec3 color{0.75f, 0.8f, 0.9f};
    float heightFalloff = 0.08f; // 0 = uniform volumetric-ish, higher = ground fog
    float anisotropy = 0.4f;     // forward-scattering toward the sun
    bool volumetric = false;     // reserved for the GPU backend

    void visit(PropVisitor& v) {
        v.property("Density", density, "Fog");
        v.color("Color", color, "Fog");
        v.property("Height Falloff", heightFalloff, "Fog", "How quickly fog thins with altitude.");
        v.property("Anisotropy", anisotropy, "Fog", "Sun-scattering forward bias.");
        v.property("Volumetric", volumetric, "Fog", "Reserved for the GPU backend (v0.1: analytic fog).");
    }
};

struct TerrainComponent {
    float size = 512.0f;          // world meters
    int resolution = 128;         // vertices per side
    float maxHeight = 40.0f;
    int seed = 7;
    float noiseScale = 1.6f;
    int octaves = 5;
    // Layer paint weights are derived from slope/altitude (auto-paint) in v0.1.
    Vec3 grassColor{0.30f, 0.48f, 0.18f};
    Vec3 rockColor{0.42f, 0.40f, 0.38f};
    Vec3 sandColor{0.78f, 0.70f, 0.48f};
    Vec3 snowColor{0.94f, 0.95f, 0.97f};
    float snowAltitude = 32.0f;
    float sandAltitude = 2.0f;
    bool generated = false;
    // Height data (resolution x resolution), row-major, generated at runtime.
    std::vector<float> heights;

    void visit(PropVisitor& v) {
        v.property("Size", size, "Terrain", "World size in meters.");
        v.property("Resolution", resolution, "Terrain", "Vertices per side (power-of-two friendly).");
        v.property("Max Height", maxHeight, "Terrain");
        v.property("Seed", seed, "Terrain", "Deterministic noise seed.");
        v.property("Noise Scale", noiseScale, "Terrain");
        v.property("Octaves", octaves, "Terrain", "Noise detail level.");
        v.color("Grass", grassColor, "Layers");
        v.color("Rock", rockColor, "Layers");
        v.color("Sand", sandColor, "Layers");
        v.color("Snow", snowColor, "Layers");
        v.property("Snow Altitude", snowAltitude, "Layers");
        v.property("Sand Altitude", sandAltitude, "Layers", "Beach layer below this height.");
    }

    void generate() {
        heights.assign(size_t(resolution) * resolution, 0.0f);
        for (int z = 0; z < resolution; z++)
            for (int x = 0; x < resolution; x++) {
                float u = x / float(resolution - 1), w = z / float(resolution - 1);
                float n = fbm2D(u * noiseScale + seed * 13.7f, w * noiseScale + seed * 7.3f, octaves);
                heights[size_t(z) * resolution + x] = n * maxHeight;
            }
        generated = true;
    }
    float heightAtWorld(float wx, float wz) const {
        if (heights.empty()) return 0.0f;
        float half = size * 0.5f;
        float u = (wx + half) / size, w = (wz + half) / size;
        u = clampf(u, 0.0f, 0.9999f);
        w = clampf(w, 0.0f, 0.9999f);
        int x0 = int(u * (resolution - 1)), z0 = int(w * (resolution - 1));
        return heights[size_t(z0) * resolution + x0];
    }
    Vec3 layerColorAtWorld(float wx, float wz) const {
        float h = heightAtWorld(wx, wz);
        float half = size * 0.5f;
        float dx = (heightAtWorld(wx + 1.5f, wz) - heightAtWorld(wx - 1.5f, wz)) / 3.0f;
        float dz = (heightAtWorld(wx, wz + 1.5f) - heightAtWorld(wx, wz - 1.5f)) / 3.0f;
        float slope = std::sqrt(dx * dx + dz * dz);
        Vec3 c = grassColor;
        if (h < sandAltitude) c = sandColor;
        if (slope > 0.55f) c = lerp(c, rockColor, clampf((slope - 0.55f) * 2.5f, 0, 1));
        if (h > snowAltitude) c = lerp(c, snowColor, clampf((h - snowAltitude) / 6.0f, 0, 1));
        return c;
    }
};

struct WaterComponent {
    float size = 200.0f;
    float level = 1.0f;           // water height relative to component position
    float waveHeight = 0.35f;
    float waveSpeed = 1.0f;
    Vec3 shallowColor{0.15f, 0.55f, 0.60f};
    Vec3 deepColor{0.02f, 0.14f, 0.30f};
    float transparency = 0.72f;   // 0 = opaque, 1 = fully transparent
    float reflection = 0.45f;
    float foam = 0.25f;

    void visit(PropVisitor& v) {
        v.property("Size", size, "Water");
        v.property("Level", level, "Water", "Water surface height relative to object position.");
        v.property("Wave Height", waveHeight, "Waves");
        v.property("Wave Speed", waveSpeed, "Waves");
        v.color("Shallow Color", shallowColor, "Water");
        v.color("Deep Color", deepColor, "Water");
        v.property("Transparency", transparency, "Water");
        v.property("Reflection", reflection, "Water");
        v.property("Foam", foam, "Water");
    }
};

struct CameraComponent {
    float fovDeg = 60.0f;
    float nearClip = 0.1f;
    float farClip = 4000.0f;
    bool isGameCamera = false;   // camera used by Play mode / exported game
    int projectionMode = 0;      // 0 = perspective, 1 = orthographic

    void visit(PropVisitor& v) {
        v.property("FOV", fovDeg, "Camera", "Vertical field of view in degrees.");
        v.property("Near Clip", nearClip, "Camera");
        v.property("Far Clip", farClip, "Camera");
        v.enumeration("Projection", projectionMode, {"Perspective", "Orthographic"}, "Camera");
        v.property("Game Camera", isGameCamera, "Camera", "Use this camera in Play mode and in the built game.");
    }
};

struct RigidBodyComponent {
    int bodyType = 0;            // 0 = Static, 1 = Dynamic, 2 = Kinematic
    float mass = 1.0f;
    float friction = 0.6f;
    float restitution = 0.3f;
    float linearDamping = 0.05f;
    int shapeType = 0;           // 0 = Box (from mesh bounds), 1 = Sphere, 2 = Hull (treated as box in v0.1)
    float gravityScale = 1.0f;
    bool isTrigger = false;
    Vec3 linearVelocity;         // internal: persisted between simulation steps

    void visit(PropVisitor& v) {
        v.enumeration("Body Type", bodyType, {"Static", "Dynamic", "Kinematic"}, "Physics",
                      "Static never moves. Dynamic is simulated. Kinematic moves by script.");
        v.property("Mass", mass, "Physics", "Kilograms (Dynamic only).");
        v.property("Friction", friction, "Physics");
        v.property("Restitution", restitution, "Physics", "Bounciness 0..1.");
        v.property("Linear Damping", linearDamping, "Physics");
        v.enumeration("Shape", shapeType, {"Box", "Sphere", "Convex"}, "Physics", "Collision shape.");
        v.property("Gravity Scale", gravityScale, "Physics");
        v.property("Is Trigger", isTrigger, "Physics", "Detect overlap without blocking movement.");
    }
};

struct CharacterControllerComponent {
    float walkSpeed = 4.0f;
    float runSpeed = 8.0f;
    float jumpForce = 7.5f;
    float gravity = 22.0f;
    float height = 1.8f;
    float radius = 0.4f;
    int cameraMode = 1;          // 0 = FirstPerson, 1 = ThirdPerson, 2 = Cinematic
    bool playable = true;        // possessed by the local player

    void visit(PropVisitor& v) {
        v.property("Walk Speed", walkSpeed, "Character");
        v.property("Run Speed", runSpeed, "Character", "Speed while Shift is held.");
        v.property("Jump Force", jumpForce, "Character");
        v.property("Gravity", gravity, "Character");
        v.property("Height", height, "Character");
        v.property("Radius", radius, "Character");
        v.enumeration("Camera Mode", cameraMode, {"First Person", "Third Person", "Cinematic"}, "Character");
        v.property("Playable", playable, "Character", "Possessed by the player on Play.");
    }
};

struct ScriptComponent {
    std::string scriptAsset;     // e.g. "Scripts/orbit.py"
    // Public variables exposed to the Inspector and to Python as self.vars
    std::vector<std::pair<std::string, float>> variables;

    void visit(PropVisitor& v) {
        v.asset("Script", scriptAsset, "Script", "Script", "Python script attached to this object.");
        // Variables are edited dynamically by the Inspector (see Editor code).
    }
};

struct BlueprintComponent {
    std::string blueprintAsset;  // e.g. "Blueprints/door.json"
    void visit(PropVisitor& v) {
        v.asset("Blueprint", blueprintAsset, "Blueprint", "Blueprint",
                "Visual script graph executed on this object.");
    }
};

struct WindComponent {
    float strength = 3.0f;
    Vec3 direction{1, 0, 0.3f};
    float turbulence = 0.4f;
    void visit(PropVisitor& v) {
        v.property("Strength", strength, "Wind");
        v.vec3("Direction", direction, "Wind");
        v.property("Turbulence", turbulence, "Wind");
    }
};

} // namespace aether
