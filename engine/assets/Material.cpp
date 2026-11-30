// AETHER ENGINE - material serialization + library
#include "Material.h"

#include "../../third_party/nlohmann/json.hpp"
#include "../core/Log.h"

namespace aether {

using json = nlohmann::json;

bool MaterialLibrary::load(const std::string& absPath, Material& out, std::string& errorOut) {
    FILE* f = fopen(absPath.c_str(), "rb");
    if (!f) {
        errorOut = "cannot open material: " + absPath;
        return false;
    }
    std::string text;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) text.append(buf, n);
    fclose(f);
    json j = json::parse(text, nullptr, false);
    if (j.is_discarded()) {
        errorOut = "invalid material json: " + absPath;
        return false;
    }
    auto arr3 = [&](const char* key, Vec3& dst, Vec3 fallback) {
        if (!j.contains(key) || !j[key].is_array() || j[key].size() < 3) {
            dst = fallback;
            return;
        }
        dst = {j[key][0].get<float>(), j[key][1].get<float>(), j[key][2].get<float>()};
    };
    arr3("baseColor", out.baseColor, out.baseColor);
    arr3("emissiveColor", out.emissiveColor, out.emissiveColor);
    if (j.contains("metallic")) out.metallic = j["metallic"].get<float>();
    if (j.contains("roughness")) out.roughness = j["roughness"].get<float>();
    if (j.contains("emissiveStrength")) out.emissiveStrength = j["emissiveStrength"].get<float>();
    if (j.contains("opacity")) out.opacity = j["opacity"].get<float>();
    if (j.contains("normalScale")) out.normalScale = j["normalScale"].get<float>();
    if (j.contains("uvScale")) out.uvScale = j["uvScale"].get<float>();
    return true;
}

bool MaterialLibrary::save(const std::string& absPath, const Material& m, std::string& errorOut) {
    json j;
    j["format"] = "aether-material";
    j["baseColor"] = {m.baseColor.x, m.baseColor.y, m.baseColor.z};
    j["metallic"] = m.metallic;
    j["roughness"] = m.roughness;
    j["emissiveColor"] = {m.emissiveColor.x, m.emissiveColor.y, m.emissiveColor.z};
    j["emissiveStrength"] = m.emissiveStrength;
    j["opacity"] = m.opacity;
    j["normalScale"] = m.normalScale;
    j["uvScale"] = m.uvScale;
    FILE* f = fopen(absPath.c_str(), "wb");
    if (!f) {
        errorOut = "cannot write material: " + absPath;
        return false;
    }
    std::string text = j.dump(1);
    fwrite(text.data(), 1, text.size(), f);
    fclose(f);
    return true;
}

Material MaterialLibrary::defaultMaterial() { return Material(); }

std::shared_ptr<Material> MaterialLibrary::get(const std::string& assetPath) {
    if (assetPath.empty()) return nullptr;
    auto it = cache_.find(assetPath);
    if (it != cache_.end()) return it->second;
    auto m = std::make_shared<Material>();
    std::string err;
    if (!load(assetPath, *m, err)) {
        Log::warning("MaterialLibrary: " + err);
        cache_[assetPath] = nullptr;
        return nullptr;
    }
    cache_[assetPath] = m;
    return m;
}

} // namespace aether
