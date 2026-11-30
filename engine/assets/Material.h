// AETHER ENGINE - materials (.amat JSON assets)
#pragma once

#include <memory>
#include <string>
#include <unordered_map>

#include "../core/Math.h"
#include "../scene/Prop.h"

namespace aether {

struct Material {
    Vec3 baseColor{0.8f, 0.8f, 0.8f};
    float metallic = 0.0f;
    float roughness = 0.65f;
    Vec3 emissiveColor{0, 0, 0};
    float emissiveStrength = 0.0f;
    float opacity = 1.0f;
    float normalScale = 1.0f;
    float uvScale = 1.0f;

    void visit(PropVisitor& v) {
        v.color("Base Color", baseColor, "Surface");
        v.property("Metallic", metallic, "Surface", "0 = dielectric, 1 = metal.");
        v.property("Roughness", roughness, "Surface", "0 = mirror, 1 = fully rough.");
        v.color("Emissive", emissiveColor, "Emissive");
        v.property("Emissive Strength", emissiveStrength, "Emissive");
        v.property("Opacity", opacity, "Surface", "1 = opaque, lower = transparent.");
        v.property("Normal Scale", normalScale, "Surface");
        v.property("UV Scale", uvScale, "Surface");
    }
};

class MaterialLibrary {
public:
    std::shared_ptr<Material> get(const std::string& assetPath);   // project-relative
    bool load(const std::string& absPath, Material& out, std::string& errorOut);
    bool save(const std::string& absPath, const Material& m, std::string& errorOut);
    Material defaultMaterial();
    void clear() { cache_.clear(); }

private:
    std::unordered_map<std::string, std::shared_ptr<Material>> cache_;
};

} // namespace aether
