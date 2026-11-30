// AETHER ENGINE - math library (vectors, matrices, quaternions, noise)
// Zero external dependency. Row-major, right-handed, column-vector convention.
#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>
#include <algorithm>

namespace aether {

struct Vec2 {
    float x = 0, y = 0;
    Vec2() = default;
    Vec2(float x_, float y_) : x(x_), y(y_) {}
    Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
    Vec2& operator+=(const Vec2& o) { x += o.x; y += o.y; return *this; }
    float dot(const Vec2& o) const { return x * o.x + y * o.y; }
    float length() const { return std::sqrt(x * x + y * y); }
};

struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3() = default;
    Vec3(float v) : x(v), y(v), z(v) {}
    Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}

    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 operator*(const Vec3& o) const { return {x * o.x, y * o.y, z * o.z}; }
    Vec3 operator/(float s) const { return {x / s, y / s, z / s}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    Vec3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
    bool operator==(const Vec3& o) const { return x == o.x && y == o.y && z == o.z; }
    bool operator!=(const Vec3& o) const { return !(*this == o); }

    float dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
    Vec3 cross(const Vec3& o) const {
        return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x};
    }
    float length() const { return std::sqrt(x * x + y * y + z * z); }
    float lengthSq() const { return x * x + y * y + z * z; }
    Vec3 normalized() const {
        float l = length();
        return l > 1e-12f ? *this / l : Vec3(0, 0, 0);
    }
    float& operator[](int i) { return (&x)[i]; }
    float operator[](int i) const { return (&x)[i]; }
};

inline Vec3 operator*(float s, const Vec3& v) { return v * s; }
inline float dot(const Vec3& a, const Vec3& b) { return a.dot(b); }
inline Vec3 cross(const Vec3& a, const Vec3& b) { return a.cross(b); }
inline Vec3 lerp(const Vec3& a, const Vec3& b, float t) { return a + (b - a) * t; }
inline float clampf(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }

struct Vec4 {
    float x = 0, y = 0, z = 0, w = 0;
    Vec4() = default;
    Vec4(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}
    Vec4(const Vec3& v, float w_) : x(v.x), y(v.y), z(v.z), w(w_) {}
    float& operator[](int i) { return (&x)[i]; }
    float operator[](int i) const { return (&x)[i]; }
};

struct Quat {
    float x = 0, y = 0, z = 0, w = 1;
    Quat() = default;
    Quat(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}

    static Quat fromAxisAngle(const Vec3& axis, float radians) {
        Vec3 a = axis.normalized();
        float s = std::sin(radians * 0.5f);
        return {a.x * s, a.y * s, a.z * s, std::cos(radians * 0.5f)};
    }
    // Euler angles in radians, YXZ order (yaw, pitch, roll) - matches editor convention.
    static Quat fromEuler(const Vec3& euler) {
        float cy = std::cos(euler.y * 0.5f), sy = std::sin(euler.y * 0.5f);
        float cp = std::cos(euler.x * 0.5f), sp = std::sin(euler.x * 0.5f);
        float cr = std::cos(euler.z * 0.5f), sr = std::sin(euler.z * 0.5f);
        return {
            sp * cy * cr + cp * sy * sr,
            cp * sy * cr - sp * cy * sr,
            cp * cy * sr - sp * sy * cr,
            cp * cy * cr + sp * sy * sr};
    }
    Vec3 toEuler() const {
        Vec3 e;
        float sinp = 2.0f * (w * x - y * z);
        e.x = std::fabs(sinp) >= 1 ? std::copysign(1.5707963f, sinp) : std::asin(sinp);
        e.y = std::atan2(2.0f * (w * y + x * z), 1.0f - 2.0f * (x * x + y * y));
        e.z = std::atan2(2.0f * (w * z + x * y), 1.0f - 2.0f * (x * x + z * z));
        return e;
    }
    Quat operator*(const Quat& o) const {
        return {
            w * o.x + x * o.w + y * o.z - z * o.y,
            w * o.y - x * o.z + y * o.w + z * o.x,
            w * o.z + x * o.y - y * o.x + z * o.w,
            w * o.w - x * o.x - y * o.y - z * o.z};
    }
    Vec3 rotate(const Vec3& v) const {
        Vec3 u{x, y, z};
        Vec3 t = u.cross(v) * 2.0f;
        return v + t * w + u.cross(t);
    }
    Quat normalized() const {
        float l = std::sqrt(x * x + y * y + z * z + w * w);
        if (l < 1e-12f) return Quat();
        return {x / l, y / l, z / l, w / l};
    }
    static Quat lookAt(const Vec3& forward, const Vec3& up) {
        Vec3 f = forward.normalized();
        Vec3 right = up.cross(f).normalized();
        Vec3 realUp = f.cross(right);
        float m[4][4] = {
            {right.x, realUp.x, f.x, 0},
            {right.y, realUp.y, f.y, 0},
            {right.z, realUp.z, f.z, 0},
            {0, 0, 0, 1}};
        auto trace = m[0][0] + m[1][1] + m[2][2];
        if (trace > 0) {
            float s = std::sqrt(trace + 1.0f) * 2.0f;
            return Quat((m[1][2] - m[2][1]) / s, (m[2][0] - m[0][2]) / s,
                        (m[0][1] - m[1][0]) / s, 0.25f * s);
        } else if (m[0][0] > m[1][1] && m[0][0] > m[2][2]) {
            float s = std::sqrt(1.0f + m[0][0] - m[1][1] - m[2][2]) * 2.0f;
            return Quat(0.25f * s, (m[1][0] + m[0][1]) / s, (m[2][0] + m[0][2]) / s,
                        (m[2][1] - m[1][2]) / s);
        } else if (m[1][1] > m[2][2]) {
            float s = std::sqrt(1.0f + m[1][1] - m[0][0] - m[2][2]) * 2.0f;
            return Quat((m[1][0] + m[0][1]) / s, 0.25f * s, (m[2][1] + m[1][2]) / s,
                        (m[0][2] - m[2][0]) / s);
        } else {
            float s = std::sqrt(1.0f + m[2][2] - m[0][0] - m[1][1]) * 2.0f;
            return Quat((m[2][0] + m[0][2]) / s, (m[2][1] + m[1][2]) / s, 0.25f * s,
                        (m[1][0] - m[0][1]) / s);
        }
    }
};

struct Mat4 {
    // row-major: m[row][col]
    float m[4][4] = {};

    static Mat4 identity() {
        Mat4 r;
        r.m[0][0] = r.m[1][1] = r.m[2][2] = r.m[3][3] = 1.0f;
        return r;
    }
    static Mat4 translate(const Vec3& t) {
        Mat4 r = identity();
        r.m[0][3] = t.x; r.m[1][3] = t.y; r.m[2][3] = t.z;
        return r;
    }
    static Mat4 scale(const Vec3& s) {
        Mat4 r;
        r.m[0][0] = s.x; r.m[1][1] = s.y; r.m[2][2] = s.z; r.m[3][3] = 1.0f;
        return r;
    }
    static Mat4 fromQuat(const Quat& q) {
        Mat4 r;
        float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
        float xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
        float wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
        r.m[0][0] = 1 - 2 * (yy + zz); r.m[0][1] = 2 * (xy - wz);     r.m[0][2] = 2 * (xz + wy);
        r.m[1][0] = 2 * (xy + wz);     r.m[1][1] = 1 - 2 * (xx + zz); r.m[1][2] = 2 * (yz - wx);
        r.m[2][0] = 2 * (xz - wy);     r.m[2][1] = 2 * (yz + wx);     r.m[2][2] = 1 - 2 * (xx + yy);
        r.m[3][3] = 1.0f;
        return r;
    }
    static Mat4 trs(const Vec3& t, const Quat& q, const Vec3& s) {
        return translate(t) * fromQuat(q) * scale(s);
    }
    static Mat4 perspective(float fovYRadians, float aspect, float znear, float zfar) {
        float f = 1.0f / std::tan(fovYRadians * 0.5f);
        Mat4 r;
        r.m[0][0] = f / aspect;
        r.m[1][1] = f;
        r.m[2][2] = zfar / (znear - zfar);
        r.m[2][3] = (zfar * znear) / (znear - zfar);
        r.m[3][2] = -1.0f;
        return r;
    }
    static Mat4 lookAt(const Vec3& eye, const Vec3& target, const Vec3& up) {
        Vec3 f = (target - eye).normalized();
        Vec3 r = f.cross(up).normalized();
        Vec3 u = r.cross(f);
        Mat4 v = identity();
        v.m[0][0] = r.x; v.m[0][1] = r.y; v.m[0][2] = r.z;
        v.m[1][0] = u.x; v.m[1][1] = u.y; v.m[1][2] = u.z;
        v.m[2][0] = -f.x; v.m[2][1] = -f.y; v.m[2][2] = -f.z;
        v.m[0][3] = -r.dot(eye); v.m[1][3] = -u.dot(eye); v.m[2][3] = f.dot(eye);
        return v;
    }
    // Orthographic depth projection looking along -forward from eye (for shadow maps).
    static Mat4 ortho(float left, float right, float bottom, float top, float znear, float zfar) {
        Mat4 r = identity();
        r.m[0][0] = 2.0f / (right - left);
        r.m[1][1] = 2.0f / (top - bottom);
        r.m[2][2] = -2.0f / (zfar - znear);
        r.m[0][3] = -(right + left) / (right - left);
        r.m[1][3] = -(top + bottom) / (top - bottom);
        r.m[2][3] = -(zfar + znear) / (zfar - znear);
        return r;
    }

    Mat4 operator*(const Mat4& o) const {
        Mat4 r;
        for (int i = 0; i < 4; i++)
            for (int j = 0; j < 4; j++) {
                float s = 0;
                for (int k = 0; k < 4; k++) s += m[i][k] * o.m[k][j];
                r.m[i][j] = s;
            }
        return r;
    }
    Vec3 transformPoint(const Vec3& p) const {
        float x = m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z + m[0][3];
        float y = m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z + m[1][3];
        float z = m[2][0] * p.x + m[2][1] * p.y + m[2][2] * p.z + m[2][3];
        float w = m[3][0] * p.x + m[3][1] * p.y + m[3][2] * p.z + m[3][3];
        if (std::fabs(w) < 1e-9f) return {x, y, z};
        return {x / w, y / w, z / w};
    }
    Vec4 transformPoint4(const Vec3& p) const {
        return Vec4(m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z + m[0][3],
                    m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z + m[1][3],
                    m[2][0] * p.x + m[2][1] * p.y + m[2][2] * p.z + m[2][3],
                    m[3][0] * p.x + m[3][1] * p.y + m[3][2] * p.z + m[3][3]);
    }
    Vec3 transformVector(const Vec3& p) const {
        return {m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z,
                m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z,
                m[2][0] * p.x + m[2][1] * p.y + m[2][2] * p.z};
    }
    Vec3 up() const { return transformVector({0, 1, 0}); }
    Vec3 forward() const { return transformVector({0, 0, -1}); }
    Vec3 right() const { return transformVector({1, 0, 0}); }
    Vec3 translation() const { return {m[0][3], m[1][3], m[2][3]}; }
};

// Deterministic value-noise / fbm used by terrain generation and clouds.
inline float hash11(float n) {
    float x = std::sin(n) * 43758.5453123f;
    return x - std::floor(x);
}
inline float hash21(float x, float y) {
    return hash11(x * 127.1f + y * 311.7f);
}
inline float valueNoise2D(float x, float y) {
    float xi = std::floor(x), yi = std::floor(y);
    float xf = x - xi, yf = y - yi;
    float u = xf * xf * (3 - 2 * xf), v = yf * yf * (3 - 2 * yf);
    float a = hash21(xi, yi), b = hash21(xi + 1, yi);
    float c = hash21(xi, yi + 1), d = hash21(xi + 1, yi + 1);
    return lerpf(lerpf(a, b, u), lerpf(c, d, u), v);
}
inline float fbm2D(float x, float y, int octaves = 5, float lacunarity = 2.0f, float gain = 0.5f) {
    float amp = 0.5f, freq = 1.0f, sum = 0, norm = 0;
    for (int i = 0; i < octaves; i++) {
        sum += amp * valueNoise2D(x * freq, y * freq);
        norm += amp;
        freq *= lacunarity;
        amp *= gain;
    }
    return sum / norm;
}

} // namespace aether
