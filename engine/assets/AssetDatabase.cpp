// AETHER ENGINE - asset database implementation (POSIX filesystem)
#include "AssetDatabase.h"

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cstdio>

#include "../core/Log.h"

namespace aether {

static void mkdirs(const std::string& path) {
    std::string cur;
    for (size_t i = 0; i <= path.size(); i++) {
        if (i == path.size() || path[i] == '/') {
            cur = path.substr(0, i);
            if (!cur.empty()) mkdir(cur.c_str(), 0755);
        }
    }
}

std::string AssetDatabase::absolute(const std::string& relPath) const {
    if (relPath.empty()) return root_;
    if (relPath.front() == '/') return relPath;
    return root_ + "/" + relPath;
}

bool AssetDatabase::exists(const std::string& relPath) const {
    struct stat st;
    return stat(absolute(relPath).c_str(), &st) == 0;
}

std::string AssetDatabase::typeForExtension(const std::string& ext) {
    if (ext == ".ascene") return "Scene";
    if (ext == ".py") return "Script";
    if (ext == ".obj") return "Model";
    if (ext == ".amat") return "Material";
    if (ext == ".png" || ext == ".jpg" || ext == ".tga" || ext == ".bmp") return "Texture";
    if (ext == ".wav" || ext == ".ogg" || ext == ".mp3") return "Audio";
    if (ext == ".abp") return "Blueprint";
    if (ext == ".prefab") return "Prefab";
    return "Other";
}

static void scanDirRecursive(const std::string& dir, const std::string& relPrefix,
                             std::vector<AssetEntry>& out) {
    DIR* d = opendir(dir.c_str());
    if (!d) return;
    struct dirent* ent;
    while ((ent = readdir(d)) != nullptr) {
        std::string name = ent->d_name;
        if (name == "." || name == ".." || name.empty()) continue;
        if (name == ".thumbs" || name == ".aether") continue;
        std::string abs = dir + "/" + name;
        std::string rel = relPrefix.empty() ? name : relPrefix + "/" + name;
        struct stat st;
        if (stat(abs.c_str(), &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            scanDirRecursive(abs, rel, out);
        } else {
            AssetEntry e;
            e.relPath = rel;
            e.absPath = abs;
            e.size = size_t(st.st_size);
            size_t dot = name.find_last_of('.');
            std::string ext = dot == std::string::npos ? "" : name.substr(dot);
            std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
            e.type = AssetDatabase::typeForExtension(ext);
            out.push_back(e);
        }
    }
    closedir(d);
}

void AssetDatabase::rescan() {
    entries_.clear();
    scanDirRecursive(root_, "", entries_);
    std::sort(entries_.begin(), entries_.end(),
              [](const AssetEntry& a, AssetEntry const& b) { return a.relPath < b.relPath; });
}

std::vector<AssetEntry> AssetDatabase::entriesOfType(const std::string& type) const {
    std::vector<AssetEntry> out;
    for (auto& e : entries_)
        if (e.type == type) out.push_back(e);
    return out;
}

std::string AssetDatabase::importFile(const std::string& externalPath, const std::string& subdir,
                                      std::string& errorOut) {
    FILE* src = fopen(externalPath.c_str(), "rb");
    if (!src) {
        errorOut = "cannot read source file: " + externalPath;
        return "";
    }
    std::string fileName = externalPath.substr(externalPath.find_last_of("/\\") + 1);
    std::string destDir = root_ + (subdir.empty() ? "" : "/" + subdir);
    mkdirs(destDir);
    std::string dest = destDir + "/" + fileName;
    FILE* dst = fopen(dest.c_str(), "wb");
    if (!dst) {
        fclose(src);
        errorOut = "cannot write into project: " + dest;
        return "";
    }
    char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), src)) > 0) fwrite(buf, 1, n, dst);
    fclose(src);
    fclose(dst);
    std::string rel = subdir.empty() ? fileName : subdir + "/" + fileName;
    rescan();
    Log::info("imported asset " + rel);
    return rel;
}

std::string AssetDatabase::createAsset(const std::string& kind, const std::string& nameIn,
                                       std::string& errorOut) {
    std::string name = nameIn.empty() ? "New" + kind : nameIn;
    std::string subdir, ext, content;
    if (kind == "material") {
        subdir = "Materials";
        ext = ".amat";
        content = "{\n \"format\": \"aether-material\",\n \"baseColor\": [0.8, 0.8, 0.8],\n"
                  " \"metallic\": 0.0,\n \"roughness\": 0.65,\n \"emissiveColor\": [0, 0, 0],\n"
                  " \"emissiveStrength\": 0.0,\n \"opacity\": 1.0,\n \"normalScale\": 1.0,\n"
                  " \"uvScale\": 1.0\n}\n";
    } else if (kind == "script") {
        subdir = "Scripts";
        ext = ".py";
        content =
            "class Script:\n"
            "    def begin_play(self):\n"
            "        print(\"hello from\", self.entity.name)\n\n"
            "    def update(self, delta):\n"
            "        pass\n";
    } else if (kind == "blueprint") {
        subdir = "Blueprints";
        ext = ".abp";
        content =
            "{\n \"format\": \"aether-blueprint\",\n \"nodes\": [],\n \"links\": []\n}\n";
    } else if (kind == "scene") {
        subdir = "Scenes";
        ext = ".ascene";
        content =
            "{\n \"format\": \"aether-scene\",\n \"version\": 1,\n \"name\": \"" + name +
            "\",\n \"entities\": []\n}\n";
    } else {
        errorOut = "unknown asset kind: " + kind;
        return "";
    }
    std::string rel = subdir + "/" + name + ext;
    mkdirs(root_ + "/" + subdir);
    std::string abs = root_ + "/" + rel;
    if (exists(rel)) {
        errorOut = "already exists: " + rel;
        return "";
    }
    FILE* f = fopen(abs.c_str(), "wb");
    if (!f) {
        errorOut = "cannot create: " + abs;
        return "";
    }
    fwrite(content.data(), 1, content.size(), f);
    fclose(f);
    rescan();
    return rel;
}

bool AssetDatabase::rename(const std::string& relPath, const std::string& newName,
                           std::string& errorOut) {
    std::string abs = absolute(relPath);
    std::string dir = abs.substr(0, abs.find_last_of('/'));
    size_t dot = relPath.find_last_of('.');
    std::string ext = dot == std::string::npos ? "" : relPath.substr(dot);
    std::string newAbs = dir + "/" + newName + ext;
    if (::rename(abs.c_str(), newAbs.c_str()) != 0) {
        errorOut = "rename failed";
        return false;
    }
    rescan();
    return true;
}

bool AssetDatabase::remove(const std::string& relPath, std::string& errorOut) {
    if (::remove(absolute(relPath).c_str()) != 0) {
        errorOut = "delete failed: " + relPath;
        return false;
    }
    rescan();
    return true;
}

bool AssetDatabase::createFolder(const std::string& relPath, std::string& errorOut) {
    std::string abs = root_ + "/" + relPath;
    mkdirs(abs);
    struct stat st;
    if (stat(abs.c_str(), &st) != 0 || !S_ISDIR(st.st_mode)) {
        errorOut = "cannot create folder: " + relPath;
        return false;
    }
    rescan();
    return true;
}

std::string AssetDatabase::thumbnailPath(const std::string& relPath) const {
    size_t slash = relPath.find_last_of('/');
    std::string dir = slash == std::string::npos ? "" : relPath.substr(0, slash);
    std::string name = slash == std::string::npos ? relPath : relPath.substr(slash + 1);
    return root_ + "/.thumbs/" + dir + "/" + name + ".png";
}

} // namespace aether
