// Small float vector and quaternion helpers, the same maths as Apple's simd
// functions used by the Swift player, so both skin a body the same way.
#pragma once

#include <algorithm>
#include <cmath>

struct Vec3 {
  float x = 0, y = 0, z = 0;
  Vec3() = default;
  constexpr Vec3(float x, float y, float z) : x(x), y(y), z(z) {}
  Vec3 operator+(Vec3 o) const { return {x + o.x, y + o.y, z + o.z}; }
  Vec3 operator-(Vec3 o) const { return {x - o.x, y - o.y, z - o.z}; }
  Vec3 operator-() const { return {-x, -y, -z}; }
  Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
  Vec3 operator/(float s) const { return {x / s, y / s, z / s}; }
  Vec3 &operator+=(Vec3 o) { x += o.x; y += o.y; z += o.z; return *this; }
  bool operator==(Vec3 o) const { return x == o.x && y == o.y && z == o.z; }
  bool operator!=(Vec3 o) const { return !(*this == o); }
  float operator[](int i) const { return i == 0 ? x : i == 1 ? y : z; }
};
inline Vec3 operator*(float s, Vec3 v) { return v * s; }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float lengthSquared(Vec3 v) { return dot(v, v); }
inline float length(Vec3 v) { return std::sqrt(dot(v, v)); }
inline Vec3 normalize(Vec3 v) { return v / length(v); }
inline float distance(Vec3 a, Vec3 b) { return length(a - b); }
inline Vec3 abs3(Vec3 v) { return {std::fabs(v.x), std::fabs(v.y), std::fabs(v.z)}; }

struct Vec4 {
  float x = 0, y = 0, z = 0, w = 0;
  Vec4() = default;
  constexpr Vec4(float x, float y, float z, float w) : x(x), y(y), z(z), w(w) {}
  Vec4(Vec3 v, float w) : x(v.x), y(v.y), z(v.z), w(w) {}
  Vec4 operator+(Vec4 o) const { return {x + o.x, y + o.y, z + o.z, w + o.w}; }
  Vec4 operator-(Vec4 o) const { return {x - o.x, y - o.y, z - o.z, w - o.w}; }
  Vec4 operator*(float s) const { return {x * s, y * s, z * s, w * s}; }
  Vec4 operator/(float s) const { return {x / s, y / s, z / s, w / s}; }
  Vec4 &operator+=(Vec4 o) { x += o.x; y += o.y; z += o.z; w += o.w; return *this; }
  Vec3 xyz() const { return {x, y, z}; }
};
inline float dot(Vec4 a, Vec4 b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
inline float length(Vec4 v) { return std::sqrt(dot(v, v)); }

// A 3x3 matrix stored as rows; it acts on column vectors.
struct Mat3 {
  Vec3 r[3];
  Vec3 operator*(Vec3 v) const { return {dot(r[0], v), dot(r[1], v), dot(r[2], v)}; }
  static Mat3 rows(Vec3 a, Vec3 b, Vec3 c) { return {{a, b, c}}; }
  static Mat3 columns(Vec3 a, Vec3 b, Vec3 c) {
    return {{Vec3(a.x, b.x, c.x), Vec3(a.y, b.y, c.y), Vec3(a.z, b.z, c.z)}};
  }
};

// Imaginary part first, like simd_quatf.vector.
struct Quat {
  Vec3 v;
  float r = 1;
  Quat() = default;
  Quat(Vec3 imag, float real) : v(imag), r(real) {}
  static Quat fromVector(Vec4 q) { return {q.xyz(), q.w}; }
  Vec4 vector() const { return {v, r}; }
  Quat conjugate() const { return {-v, r}; }
  Quat operator*(const Quat &b) const {
    return {b.v * r + v * b.r + cross(v, b.v), r * b.r - dot(v, b.v)};
  }
  Vec3 act(Vec3 p) const {
    Vec3 t = cross(v, p) * 2.0f;
    return p + t * r + cross(v, t);
  }
  Quat normalized() const {
    float l = std::sqrt(dot(v, v) + r * r);
    return {v / l, r / l};
  }
  Mat3 matrix() const {
    float x = v.x, y = v.y, z = v.z;
    return Mat3::rows({1 - 2 * (y * y + z * z), 2 * (x * y - z * r), 2 * (x * z + y * r)},
                      {2 * (x * y + z * r), 1 - 2 * (x * x + z * z), 2 * (y * z - x * r)},
                      {2 * (x * z - y * r), 2 * (y * z + x * r), 1 - 2 * (x * x + y * y)});
  }
  static Quat fromMatrix(const Mat3 &m) {
    const float m00 = m.r[0].x, m01 = m.r[0].y, m02 = m.r[0].z;
    const float m10 = m.r[1].x, m11 = m.r[1].y, m12 = m.r[1].z;
    const float m20 = m.r[2].x, m21 = m.r[2].y, m22 = m.r[2].z;
    const float trace = m00 + m11 + m22;
    if (trace >= 0) {
      float s = std::sqrt(trace + 1) * 2;
      return {{(m21 - m12) / s, (m02 - m20) / s, (m10 - m01) / s}, 0.25f * s};
    }
    if (m00 > m11 && m00 > m22) {
      float s = std::sqrt(1 + m00 - m11 - m22) * 2;
      return {{0.25f * s, (m01 + m10) / s, (m02 + m20) / s}, (m21 - m12) / s};
    }
    if (m11 > m22) {
      float s = std::sqrt(1 + m11 - m00 - m22) * 2;
      return {{(m01 + m10) / s, 0.25f * s, (m12 + m21) / s}, (m02 - m20) / s};
    }
    float s = std::sqrt(1 + m22 - m00 - m11) * 2;
    return {{(m02 + m20) / s, (m12 + m21) / s, 0.25f * s}, (m10 - m01) / s};
  }
  // Shortest arc, like simd_slerp.
  static Quat slerp(Quat a, Quat b, float t) {
    float c = dot(a.vector(), b.vector());
    if (c < 0) { b = {-b.v, -b.r}; c = -c; }
    float wa, wb;
    if (c > 0.9995f) {
      wa = 1 - t;
      wb = t;
    } else {
      float angle = std::acos(std::min(1.0f, c));
      float s = std::sin(angle);
      wa = std::sin((1 - t) * angle) / s;
      wb = std::sin(t * angle) / s;
    }
    Quat q{a.v * wa + b.v * wb, a.r * wa + b.r * wb};
    return c > 0.9995f ? q.normalized() : q;
  }
  // The rotation that takes unit vector a to unit vector b.
  static Quat fromTo(Vec3 a, Vec3 b) {
    float c = dot(a, b);
    if (c < -0.999999f) {
      Vec3 axis = cross(Vec3(1, 0, 0), a);
      if (lengthSquared(axis) < 1e-6f) axis = cross(Vec3(0, 1, 0), a);
      return {normalize(axis), 0};
    }
    return Quat(cross(a, b), 1 + c).normalized();
  }
};
