// Tests: math, undo/redo
#include <cmath>

#include "test_main.hpp"
#include "engine/core/Math.h"
#include "engine/core/Undo.h"

using namespace aether;

TEST(math_transform) {
    Mat4 m = Mat4::trs(Vec3(1, 2, 3), Quat::fromAxisAngle(Vec3(0, 1, 0), 1.5707963f), Vec3(2, 2, 2));
    Vec3 p = m.transformPoint(Vec3(1, 0, 0));
    CHECK_NEAR(p.x, 1.0f, 1e-4f);   // +X rotated 90 deg -> stays on X axis position-wise: local (1,0,0) becomes (0,0,-1)*2 + (1,2,3)
    CHECK_NEAR(p.y, 2.0f, 1e-4f);
    CHECK_NEAR(p.z, 1.0f, 1e-4f);
}

TEST(math_quat_euler_roundtrip) {
    Quat q = Quat::fromEuler({0.3f, 1.1f, -0.7f});
    Vec3 e = q.toEuler();
    Quat q2 = Quat::fromEuler(e);
    CHECK_NEAR(q.x, q2.x, 1e-4f);
    CHECK_NEAR(q.w, q2.w, 1e-4f);
}

TEST(math_perspective_lookat) {
    Mat4 view = Mat4::lookAt({0, 0, 5}, {0, 0, 0}, {0, 1, 0});
    Mat4 proj = Mat4::perspective(1.0f, 1.6f, 0.1f, 100.0f);
    Vec3 p = (proj * view).transformPoint({0, 0, 0});
    CHECK_NEAR(p.z, 0.9810f, 1e-3f);  // D3D-style depth [0,1] of a point 5 units away
    CHECK_NEAR(p.x, 0.0f, 1e-6f);
}

TEST(undo_redo) {
    static int value = 0;
    struct Set : Command {
        int oldV, newV;
        Set(int o, int n) : oldV(o), newV(n) {}
        void undo() override { value = oldV; }
        void redo() override { value = newV; }
        std::string label() const override { return "set"; }
    };
    UndoStack stack;
    value = 5;
    stack.execute(std::make_unique<Set>(5, 10));
    CHECK_EQ(value, 10);
    stack.setRedo();  // our naming: setRedo == undo step
    CHECK_EQ(value, 5);
    stack.setUndo();  // redo step
    CHECK_EQ(value, 10);
}
