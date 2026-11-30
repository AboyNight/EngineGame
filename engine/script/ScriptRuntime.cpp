// AETHER ENGINE - Python runtime implementation (CPython C API + bootstrap shim)
#include "ScriptRuntime.h"

#include <Python.h>

#include <cctype>
#include <cmath>
#include <fstream>
#include <sstream>

#include "../core/Log.h"
#include "../gameplay/SaveSystem.h"
#include "../physics/Physics.h"

namespace aether {

struct HostContext {
    Scene* scene = nullptr;
    ScriptInputState* input = nullptr;
    EntityId selfId = 0;
    float time = 0;
    std::string projectRoot;
    std::function<void(const std::string&)> console;
};
static HostContext g_host;

static Entity* entityById(EntityId id) {
    return g_host.scene ? g_host.scene->getEntity(id) : nullptr;
}

static PyObject* h_log(PyObject*, PyObject* args) {
    const char* msg = "";
    if (!PyArg_ParseTuple(args, "s", &msg)) return nullptr;
    if (g_host.console) g_host.console(msg);
    else Log::info(std::string("[py] ") + msg);
    Py_RETURN_NONE;
}

static PyObject* h_is_pressed(PyObject*, PyObject* args) {
    const char* key = "";
    if (!PyArg_ParseTuple(args, "s", &key)) return nullptr;
    return PyBool_FromLong(g_host.input && g_host.input->pressed(key) ? 1 : 0);
}

static PyObject* h_get_position(PyObject*, PyObject* args) {
    long long id = 0;
    if (!PyArg_ParseTuple(args, "L", &id)) return nullptr;
    Entity* e = entityById((EntityId)id);
    if (!e) Py_RETURN_NONE;
    return Py_BuildValue("(fff)", e->transform.position.x, e->transform.position.y,
                         e->transform.position.z);
}

static PyObject* h_set_position(PyObject*, PyObject* args) {
    long long id = 0;
    float x, y, z;
    if (!PyArg_ParseTuple(args, "Lfff", &id, &x, &y, &z)) return nullptr;
    Entity* e = entityById((EntityId)id);
    if (e) e->transform.position = Vec3(x, y, z);
    Py_RETURN_NONE;
}

static PyObject* h_get_rotation(PyObject*, PyObject* args) {
    long long id = 0;
    if (!PyArg_ParseTuple(args, "L", &id)) return nullptr;
    Entity* e = entityById((EntityId)id);
    if (!e) Py_RETURN_NONE;
    return Py_BuildValue("(fff)", e->transform.rotationEulerDeg.x, e->transform.rotationEulerDeg.y,
                         e->transform.rotationEulerDeg.z);
}

static PyObject* h_set_rotation(PyObject*, PyObject* args) {
    long long id = 0;
    float x, y, z;
    if (!PyArg_ParseTuple(args, "Lfff", &id, &x, &y, &z)) return nullptr;
    Entity* e = entityById((EntityId)id);
    if (e) e->transform.rotationEulerDeg = Vec3(x, y, z);
    Py_RETURN_NONE;
}

static PyObject* h_get_scale(PyObject*, PyObject* args) {
    long long id = 0;
    if (!PyArg_ParseTuple(args, "L", &id)) return nullptr;
    Entity* e = entityById((EntityId)id);
    if (!e) Py_RETURN_NONE;
    return Py_BuildValue("(fff)", e->transform.scale.x, e->transform.scale.y, e->transform.scale.z);
}

static PyObject* h_set_scale(PyObject*, PyObject* args) {
    long long id = 0;
    float x, y, z;
    if (!PyArg_ParseTuple(args, "Lfff", &id, &x, &y, &z)) return nullptr;
    Entity* e = entityById((EntityId)id);
    if (e) e->transform.scale = Vec3(x, y, z);
    Py_RETURN_NONE;
}

static PyObject* h_entity_name(PyObject*, PyObject* args) {
    long long id = 0;
    if (!PyArg_ParseTuple(args, "L", &id)) return nullptr;
    Entity* e = entityById((EntityId)id);
    return PyUnicode_FromString(e ? e->name.c_str() : "");
}

static PyObject* h_find(PyObject*, PyObject* args) {
    const char* name = "";
    if (!PyArg_ParseTuple(args, "s", &name)) return nullptr;
    Entity* e = g_host.scene ? g_host.scene->findByName(name) : nullptr;
    if (!e) Py_RETURN_NONE;
    return PyLong_FromLongLong((long long)e->id);
}

static PyObject* h_spawn(PyObject*, PyObject* args) {
    const char* name = "Entity";
    float x = 0, y = 0, z = 0;
    const char* mesh = "";
    if (!PyArg_ParseTuple(args, "sfff|s", &name, &x, &y, &z, &mesh)) return nullptr;
    if (!g_host.scene) Py_RETURN_NONE;
    Entity* e = g_host.scene->createEntity(name);
    e->transform.position = Vec3(x, y, z);
    e->add(ComponentKind::MeshRenderer);
    e->meshRenderer->meshAsset = mesh;
    return PyLong_FromLongLong((long long)e->id);
}

static PyObject* h_destroy(PyObject*, PyObject* args) {
    long long id = 0;
    if (!PyArg_ParseTuple(args, "L", &id)) return nullptr;
    if (g_host.scene) g_host.scene->destroyEntity((EntityId)id);
    Py_RETURN_NONE;
}

static PyObject* h_distance(PyObject*, PyObject* args) {
    long long a = 0, b = 0;
    if (!PyArg_ParseTuple(args, "LL", &a, &b)) return nullptr;
    Entity* ea = entityById((EntityId)a);
    Entity* eb = entityById((EntityId)b);
    if (!ea || !eb) Py_RETURN_NONE;
    return PyFloat_FromDouble((ea->transform.position - eb->transform.position).length());
}

static PyObject* h_time(PyObject*, PyObject*) { return PyFloat_FromDouble(g_host.time); }

static PyObject* h_raycast(PyObject*, PyObject* args) {
    if (!g_host.scene) Py_RETURN_NONE;
    float ox, oy, oz, dx, dy, dz, maxDist;
    if (!PyArg_ParseTuple(args, "(fff)(fff)f", &ox, &oy, &oz, &dx, &dy, &dz, &maxDist))
        return nullptr;
    static PhysicsWorld* world = nullptr;
    if (!world) world = new PhysicsWorld(g_host.scene);
    auto hit = world->raycast(Vec3(ox, oy, oz), Vec3(dx, dy, dz), maxDist, g_host.selfId);
    if (!hit.hit) Py_RETURN_NONE;
    return Py_BuildValue("{s:L,s:(fff),s:(fff),s:f}", "entity", (long long)hit.entity, "point",
                         hit.point.x, hit.point.y, hit.point.z, "normal", hit.normal.x,
                         hit.normal.y, hit.normal.z, "distance", hit.distance);
}

static PyObject* h_save_game(PyObject*, PyObject* args) {
    const char* slot = "slot_01";
    if (!PyArg_ParseTuple(args, "s", &slot)) return nullptr;
    if (!g_host.scene) Py_RETURN_FALSE;
    SaveSystem saves(g_host.projectRoot.empty() ? "Saves" : g_host.projectRoot + "/Saves");
    std::string err;
    bool ok = saves.saveGame(slot, *g_host.scene, "{}", err);
    if (!ok) Log::error("save_game: " + err);
    return PyBool_FromLong(ok ? 1 : 0);
}

static PyObject* h_load_game(PyObject*, PyObject* args) {
    const char* slot = "slot_01";
    if (!PyArg_ParseTuple(args, "s", &slot)) return nullptr;
    if (!g_host.scene) Py_RETURN_FALSE;
    SaveSystem saves(g_host.projectRoot.empty() ? "Saves" : g_host.projectRoot + "/Saves");
    std::string meta, err;
    bool ok = saves.loadGame(slot, *g_host.scene, meta, err);
    if (!ok) Log::error("load_game: " + err);
    return PyBool_FromLong(ok ? 1 : 0);
}

static PyObject* h_list_saves(PyObject*, PyObject*) {
    SaveSystem saves(g_host.projectRoot.empty() ? "Saves" : g_host.projectRoot + "/Saves");
    PyObject* list = PyList_New(0);
    for (auto& s : saves.listSaves()) PyList_Append(list, PyUnicode_FromString(s.name.c_str()));
    return list;
}

static PyMethodDef hostMethods[] = {
    {"log", h_log, METH_VARARGS, ""},
    {"is_pressed", h_is_pressed, METH_VARARGS, ""},
    {"get_position", h_get_position, METH_VARARGS, ""},
    {"set_position", h_set_position, METH_VARARGS, ""},
    {"get_rotation", h_get_rotation, METH_VARARGS, ""},
    {"set_rotation", h_set_rotation, METH_VARARGS, ""},
    {"get_scale", h_get_scale, METH_VARARGS, ""},
    {"set_scale", h_set_scale, METH_VARARGS, ""},
    {"entity_name", h_entity_name, METH_VARARGS, ""},
    {"find", h_find, METH_VARARGS, ""},
    {"spawn", h_spawn, METH_VARARGS, ""},
    {"destroy", h_destroy, METH_VARARGS, ""},
    {"distance", h_distance, METH_VARARGS, ""},
    {"time", h_time, METH_NOARGS, ""},
    {"raycast", h_raycast, METH_VARARGS, ""},
    {"save_game", h_save_game, METH_VARARGS, ""},
    {"load_game", h_load_game, METH_VARARGS, ""},
    {"list_saves", h_list_saves, METH_NOARGS, ""},
    {nullptr, nullptr, 0, nullptr},
};

static struct PyModuleDef hostModuleDef = {
    PyModuleDef_HEAD_INIT, "aether_host", "AETHER ENGINE host bridge", -1, hostMethods,
    nullptr, nullptr, nullptr, nullptr,
};

static const char* kBootstrap = R"PYBOOT(
import aether_host as _h

class _Input:
    def is_pressed(self, key):
        return bool(_h.is_pressed(key))

class _Transform:
    def __init__(self, eid):
        self._id = eid
    @property
    def position(self):
        return _h.get_position(self._id)
    @position.setter
    def position(self, v):
        _h.set_position(self._id, v[0], v[1], v[2])
    @property
    def rotation(self):
        return _h.get_rotation(self._id)
    @rotation.setter
    def rotation(self, v):
        _h.set_rotation(self._id, v[0], v[1], v[2])
    @property
    def scale(self):
        return _h.get_scale(self._id)
    @scale.setter
    def scale(self, v):
        _h.set_scale(self._id, v[0], v[1], v[2])

class EntityRef:
    def __init__(self, eid):
        self.id = eid
    @property
    def name(self):
        return _h.entity_name(self.id)
    @property
    def position(self):
        return _h.get_position(self.id)
    @position.setter
    def position(self, v):
        _h.set_position(self.id, v[0], v[1], v[2])
    def destroy(self):
        _h.destroy(self.id)
    def __repr__(self):
        return "<Entity %s>" % self.name

class EngineAPI:
    def __init__(self, eid, variables):
        self._id = eid
        self.entity = EntityRef(eid)
        self.transform = _Transform(eid)
        self.input = _Input()
        self.vars = dict(variables)
    def log(self, msg):
        _h.log(str(msg))
    def time(self):
        return _h.time()
    def find(self, name):
        eid = _h.find(name)
        return EntityRef(eid) if eid is not None else None
    def spawn(self, name, position=(0, 0, 0), mesh=""):
        eid = _h.spawn(name, position[0], position[1], position[2], mesh)
        return EntityRef(eid)
    def distance(self, other):
        oid = other.id if hasattr(other, "id") else int(other)
        return _h.distance(self._id, oid)
    def translate(self, delta):
        p = _h.get_position(self._id)
        _h.set_position(self._id, p[0] + delta[0], p[1] + delta[1], p[2] + delta[2])
    def move_forward(self, distance):
        import math
        yaw = math.radians(_h.get_rotation(self._id)[1])
        p = _h.get_position(self._id)
        _h.set_position(self._id, p[0] - math.sin(yaw) * distance, p[1],
                        p[2] - math.cos(yaw) * distance)
    def strafe(self, distance):
        import math
        yaw = math.radians(_h.get_rotation(self._id)[1])
        p = _h.get_position(self._id)
        _h.set_position(self._id, p[0] + math.cos(yaw) * distance, p[1],
                        p[2] - math.sin(yaw) * distance)
    def raycast(self, origin, direction, max_distance=1000.0):
        return _h.raycast(origin, direction, max_distance)
    def save_game(self, slot="slot_01"):
        return bool(_h.save_game(slot))
    def load_game(self, slot="slot_01"):
        return bool(_h.load_game(slot))
    def list_saves(self):
        return _h.list_saves()

def make_api(entity_id, variables):
    return EngineAPI(entity_id, variables)
)PYBOOT";

ScriptRuntime::~ScriptRuntime() { finalize(); }

bool ScriptRuntime::initialize(std::string& errorOut) {
    if (initialized_) return true;
    if (!Py_IsInitialized()) Py_Initialize();
    PyObject* host = PyModule_Create(&hostModuleDef);
    if (!host) {
        PyErr_Print();
        errorOut = "cannot create aether_host module";
        return false;
    }
    PyObject* main = PyImport_AddModule("__main__");
    PyObject* dict = PyModule_GetDict(main);
    PyDict_SetItemString(dict, "aether_host", host);
    PyObject* sysModules = PyImport_GetModuleDict();
    if (sysModules) PyDict_SetItemString(sysModules, "aether_host", host);
    Py_DECREF(host);
    PyObject* result = PyRun_String(kBootstrap, Py_file_input, dict, dict);
    if (!result) {
        PyErr_Print();
        errorOut = "bootstrap failed";
        return false;
    }
    Py_DECREF(result);
    PyRun_String(
        "import builtins, aether_host as _h\n"
        "def _print(*a, **k):\n"
        "    _h.log(' '.join(str(x) for x in a))\n"
        "builtins.print = _print\n",
        Py_file_input, dict, dict);
    initialized_ = true;
    Log::info(std::string("Python runtime initialized (CPython ") + PY_VERSION + ")");
    return true;
}

void ScriptRuntime::finalize() {
    for (auto& b : bounds_)
        if (b.instance) Py_DECREF((PyObject*)b.instance);
    bounds_.clear();
}

void ScriptRuntime::hotReload() {
    PyObject* sysModules = PyImport_GetModuleDict();
    if (!sysModules) return;
    PyObject* keys = PyDict_Keys(sysModules);
    if (!keys) return;
    std::vector<std::string> toDrop;
    Py_ssize_t n = PyList_Size(keys);
    for (Py_ssize_t i = 0; i < n; i++) {
        PyObject* k = PyList_GetItem(keys, i);
        const char* s = PyUnicode_AsUTF8(k);
        if (s && std::string(s).rfind("aether_script_", 0) == 0) toDrop.push_back(s);
    }
    Py_DECREF(keys);
    for (auto& m : toDrop) PyDict_DelItemString(sysModules, m.c_str());
    Log::info("hot reload: dropped " + std::to_string(toDrop.size()) + " script module(s)");
}

bool ScriptRuntime::attach(EntityId entityId, const std::string& projectRoot,
                           const std::string& scriptAsset,
                           const std::vector<std::pair<std::string, float>>& variables,
                           std::string& errorOut) {
    if (!initialized_ && !initialize(errorOut)) return false;
    std::string absPath = projectRoot.empty() ? scriptAsset : projectRoot + "/" + scriptAsset;
    std::ifstream f(absPath);
    if (!f.is_open()) {
        errorOut = "script not found: " + absPath;
        return false;
    }
    std::stringstream ss;
    ss << f.rdbuf();
    std::string source = ss.str();

    std::string base = scriptAsset.substr(scriptAsset.find_last_of("/\\") + 1);
    size_t dot = base.find_last_of('.');
    if (dot != std::string::npos) base = base.substr(0, dot);
    for (auto& c : base)
        if (!isalnum((unsigned char)c)) c = '_';
    std::string moduleName = "aether_script_" + base + "_" + std::to_string(entityId);

    PyObject* main = PyImport_AddModule("__main__");
    PyObject* dict = PyModule_GetDict(main);

    PyObject* code = Py_CompileString(source.c_str(), absPath.c_str(), Py_file_input);
    if (!code) {
        PyErr_Print();
        errorOut = "syntax error in " + scriptAsset;
        lastError_ = errorOut;
        return false;
    }
    PyObject* module = PyImport_ExecCodeModule(const_cast<char*>(moduleName.c_str()), code);
    Py_DECREF(code);
    if (!module) {
        PyErr_Print();
        errorOut = "error executing " + scriptAsset;
        lastError_ = errorOut;
        return false;
    }
    PyObject* cls = PyObject_GetAttrString(module, "Script");
    if (!cls || !PyType_Check(cls)) {
        if (PyErr_Occurred()) PyErr_Print();
        errorOut = scriptAsset + " must define a class named Script";
        lastError_ = errorOut;
        Py_XDECREF(cls);
        return false;
    }
    PyObject* instance = PyObject_CallObject(cls, nullptr);
    Py_DECREF(cls);
    if (!instance) {
        PyErr_Print();
        errorOut = "cannot instantiate Script from " + scriptAsset;
        lastError_ = errorOut;
        return false;
    }
    PyObject* makeApi = PyDict_GetItemString(dict, "make_api");
    PyObject* varsDict = PyDict_New();
    for (auto& [k, v] : variables) {
        PyObject* fv = PyFloat_FromDouble(v);
        PyDict_SetItemString(varsDict, k.c_str(), fv);
        Py_DECREF(fv);
    }
    PyObject* idObj = PyLong_FromLongLong((long long)entityId);
    PyObject* args = PyTuple_Pack(2, idObj, varsDict);
    Py_DECREF(idObj);
    Py_DECREF(varsDict);
    PyObject* api = PyObject_CallObject(makeApi, args);
    Py_XDECREF(args);
    if (!api) {
        PyErr_Print();
        errorOut = "cannot create engine API for " + scriptAsset;
        Py_DECREF(instance);
        return false;
    }
    if (PyObject_SetAttrString(instance, "engine", api) < 0) {
        PyErr_Print();
        errorOut = "cannot bind engine API to script";
        Py_DECREF(api);
        Py_DECREF(instance);
        return false;
    }
    Py_DECREF(api);

    Bound b;
    b.entityId = entityId;
    b.scriptAsset = scriptAsset;
    b.instance = instance;
    bounds_.push_back(b);
    return true;
}

void ScriptRuntime::beginPlay() {
    g_host.console = consoleSink_;
    g_host.projectRoot = projectRoot;
    if (scene) g_host.scene = scene;
    for (auto& b : bounds_) {
        if (b.began) continue;
        b.began = true;
        PyObject* fn = PyObject_GetAttrString((PyObject*)b.instance, "begin_play");
        if (fn && PyCallable_Check(fn)) {
            g_host.selfId = b.entityId;
            PyObject* r = PyObject_CallObject(fn, nullptr);
            if (!r) {
                PyErr_Print();
                lastError_ = "begin_play failed: " + b.scriptAsset;
                Log::error(lastError_);
            }
            Py_XDECREF(r);
        } else {
            PyErr_Clear();
        }
        Py_XDECREF(fn);
    }
}

void ScriptRuntime::update(float dt, ScriptInputState* input, float time) {
    g_host.console = consoleSink_;
    g_host.projectRoot = projectRoot;
    if (scene) g_host.scene = scene;
    g_host.input = input;
    g_host.time = time;
    for (auto& b : bounds_) {
        PyObject* fn = PyObject_GetAttrString((PyObject*)b.instance, "update");
        if (fn && PyCallable_Check(fn)) {
            g_host.selfId = b.entityId;
            PyObject* dtObj = PyFloat_FromDouble(dt);
            PyObject* args = PyTuple_Pack(1, dtObj);
            Py_DECREF(dtObj);
            PyObject* r = PyObject_CallObject(fn, args);
            Py_XDECREF(args);
            if (!r) {
                PyErr_Print();
                lastError_ = "update failed: " + b.scriptAsset;
                Log::error(lastError_);
            }
            Py_XDECREF(r);
        } else {
            PyErr_Clear();
        }
        Py_XDECREF(fn);
    }
    g_host.input = nullptr;
}

} // namespace aether
