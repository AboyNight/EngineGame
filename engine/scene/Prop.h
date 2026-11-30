// AETHER ENGINE - property reflection.
// Every component exposes its fields through PropVisitor so the Inspector,
// the JSON serializer and the Python/Blueprint bindings all share one source of truth.
#pragma once

#include <string>
#include <vector>
#include <functional>
#include <cstdint>

#include "../core/Math.h"

namespace aether {

struct PropertyInfo {
    std::string name;      // display name
    std::string group;     // section in inspector
    std::string kind;      // float, int, bool, string, color, vec3, enum, asset
    std::vector<std::string> enumOptions;
    std::string assetType; // for kind == asset: Mesh, Material, Script, Blueprint, Audio...
    std::string tooltip;   // contextual help shown by the editor
};

// Visitor base. Components implement visit(PropVisitor&) calling the typed
// helpers; each helper records metadata then calls back into the concrete sink.
class PropVisitor {
public:
    virtual ~PropVisitor() = default;

    void property(const std::string& name, float& v, const std::string& group = "",
                  const std::string& tooltip = "") {
        PropertyInfo info{{}, group, "float", {}, {}, tooltip};
        info.name = name;
        floatImpl(info, v);
    }
    void property(const std::string& name, int& v, const std::string& group = "",
                  const std::string& tooltip = "") {
        PropertyInfo info{{}, group, "int", {}, {}, tooltip};
        info.name = name;
        intImpl(info, v);
    }
    void property(const std::string& name, bool& v, const std::string& group = "",
                  const std::string& tooltip = "") {
        PropertyInfo info{{}, group, "bool", {}, {}, tooltip};
        info.name = name;
        boolImpl(info, v);
    }
    void property(const std::string& name, std::string& v, const std::string& group = "",
                  const std::string& tooltip = "") {
        PropertyInfo info{{}, group, "string", {}, {}, tooltip};
        info.name = name;
        stringImpl(info, v);
    }
    void color(const std::string& name, Vec3& v, const std::string& group = "",
               const std::string& tooltip = "") {
        PropertyInfo info{{}, group, "color", {}, {}, tooltip};
        info.name = name;
        vec3Impl(info, v);
    }
    void vec3(const std::string& name, Vec3& v, const std::string& group = "",
              const std::string& tooltip = "") {
        PropertyInfo info{{}, group, "vec3", {}, {}, tooltip};
        info.name = name;
        vec3Impl(info, v);
    }
    void asset(const std::string& name, std::string& v, const std::string& assetType,
               const std::string& group = "", const std::string& tooltip = "") {
        PropertyInfo info{{}, group, "asset", {}, assetType, tooltip};
        info.name = name;
        stringImpl(info, v);
    }
    void enumeration(const std::string& name, int& v,
                     const std::vector<std::string>& options, const std::string& group = "",
                     const std::string& tooltip = "") {
        PropertyInfo info{{}, group, "enum", options, {}, tooltip};
        info.name = name;
        intImpl(info, v);
    }

    // Field storage accessors - how values are read/written.
    virtual void valueImpl(const PropertyInfo&, float&) {}
    virtual void valueImpl(const PropertyInfo&, int&) {}
    virtual void valueImpl(const PropertyInfo&, bool&) {}
    virtual void valueImpl(const PropertyInfo&, std::string&) {}
    virtual void valueImpl(const PropertyInfo&, Vec3&) {}

private:
    virtual void floatImpl(const PropertyInfo& info, float& v) { valueImpl(info, v); }
    virtual void intImpl(const PropertyInfo& info, int& v) { valueImpl(info, v); }
    virtual void boolImpl(const PropertyInfo& info, bool& v) { valueImpl(info, v); }
    virtual void stringImpl(const PropertyInfo& info, std::string& v) { valueImpl(info, v); }
    virtual void vec3Impl(const PropertyInfo& info, Vec3& v) { valueImpl(info, v); }
};

} // namespace aether
