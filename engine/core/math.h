// Small vector and matrix math. Right-handed, +Y up, column vectors: p' = M * p, so A * B applies B first.
// The game's models look along -Z.
#pragma once
#include <algorithm>
#include <climits>
#include <cmath>

namespace fl {

// For a number from a file: a cast of a value outside the range of int is undefined. NaN is 0, the rest stops at
// the ends.
inline int to_int(double value) {
    if (std::isnan(value)) return 0;
    return static_cast<int>(std::clamp(value, static_cast<double>(INT_MIN), static_cast<double>(INT_MAX)));
}

struct Vec3 {
    float x = 0, y = 0, z = 0;
};

inline Vec3 operator+(Vec3 a, Vec3 b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline Vec3 operator-(Vec3 a, Vec3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline Vec3 operator*(Vec3 a, float s) {
    return {a.x * s, a.y * s, a.z * s};
}
inline float dot(Vec3 a, Vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float length(Vec3 a) {
    return std::sqrt(dot(a, a));
}
inline Vec3 normalize(Vec3 a) {
    const float len = length(a);
    return len > 0 ? a * (1.0f / len) : a;
}

struct Mat4 {
    float m[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
};

inline Mat4 operator*(const Mat4& a, const Mat4& b) {
    Mat4 r;
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j] + a.m[i][3] * b.m[3][j];
    return r;
}

inline Vec3 transform_point(const Mat4& t, Vec3 p) {
    return {t.m[0][0] * p.x + t.m[0][1] * p.y + t.m[0][2] * p.z + t.m[0][3],
            t.m[1][0] * p.x + t.m[1][1] * p.y + t.m[1][2] * p.z + t.m[1][3],
            t.m[2][0] * p.x + t.m[2][1] * p.y + t.m[2][2] * p.z + t.m[2][3]};
}

// What a renderer multiplies a vertex with. In double: the world's distances cancel between view and world, and summed
// in float that leaves small far geometry a pixel beside where Direct3D 9 puts it, differently with every compiler.
inline Mat4 clip_matrix(const Mat4& projection, const Mat4& view, const Mat4& world) {
    double eye[4][4] = {};
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            for (int k = 0; k < 4; ++k) eye[i][j] += static_cast<double>(projection.m[i][k]) * view.m[k][j];
    Mat4 r;
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) {
            double sum = 0;
            for (int k = 0; k < 4; ++k) sum += eye[i][k] * world.m[k][j];
            r.m[i][j] = static_cast<float>(sum);
        }
    return r;
}

// For directions such as normals. Model transforms are rotation plus translation, so no inverse transpose is needed.
inline Vec3 transform_direction(const Mat4& t, Vec3 d) {
    return {t.m[0][0] * d.x + t.m[0][1] * d.y + t.m[0][2] * d.z, t.m[1][0] * d.x + t.m[1][1] * d.y + t.m[1][2] * d.z,
            t.m[2][0] * d.x + t.m[2][1] * d.y + t.m[2][2] * d.z};
}

// The other way round: the direction as it was before the turn (the transpose of a pure rotation).
inline Vec3 unturn_direction(const Mat4& t, Vec3 d) {
    return {t.m[0][0] * d.x + t.m[1][0] * d.y + t.m[2][0] * d.z, t.m[0][1] * d.x + t.m[1][1] * d.y + t.m[2][1] * d.z,
            t.m[0][2] * d.x + t.m[1][2] * d.y + t.m[2][2] * d.z};
}

inline Mat4 translation(Vec3 v) {
    Mat4 r;
    r.m[0][3] = v.x;
    r.m[1][3] = v.y;
    r.m[2][3] = v.z;
    return r;
}

inline Mat4 rotation_y(float angle) {
    Mat4 r;
    r.m[0][0] = r.m[2][2] = std::cos(angle);
    r.m[0][2] = std::sin(angle);
    r.m[2][0] = -std::sin(angle);
    return r;
}

inline Mat4 rotation_x(float angle) {
    Mat4 m;
    m.m[1][1] = m.m[2][2] = std::cos(angle);
    m.m[2][1] = std::sin(angle);
    m.m[1][2] = -std::sin(angle);
    return m;
}

inline Mat4 rotation_z(float angle) {
    Mat4 m;
    m.m[0][0] = m.m[1][1] = std::cos(angle);
    m.m[1][0] = std::sin(angle);
    m.m[0][1] = -std::sin(angle);
    return m;
}
inline Mat4 look_at(Vec3 eye, Vec3 target, Vec3 up) {
    const Vec3 back = normalize(eye - target);
    const Vec3 right = normalize(cross(up, back));
    const Vec3 top = cross(back, right);
    const Vec3 rows[3] = {right, top, back};
    Mat4 r;
    for (int i = 0; i < 3; ++i) {
        r.m[i][0] = rows[i].x;
        r.m[i][1] = rows[i].y;
        r.m[i][2] = rows[i].z;
        r.m[i][3] = -dot(rows[i], eye);
    }
    return r;
}

// The turn that points the nose (-Z) along `direction`, upright as far as that goes.
inline Mat4 heading(Vec3 direction) {
    const Vec3 nose = normalize(direction);
    const Vec3 up = std::fabs(nose.y) > 0.99f ? Vec3{1, 0, 0} : Vec3{0, 1, 0};
    const Vec3 right = normalize(cross(nose, up));
    const Vec3 columns[3] = {right, cross(right, nose), nose * -1.0f};
    Mat4 turn;
    for (int i = 0; i < 3; ++i) {
        turn.m[0][i] = columns[i].x;
        turn.m[1][i] = columns[i].y;
        turn.m[2][i] = columns[i].z;
    }
    return turn;
}

// The turn a quaternion stands for.
inline Mat4 from_quaternion(float w, float x, float y, float z) {
    const float size = w * w + x * x + y * y + z * z;
    const float two = size > 0 ? 2 / size : 0;
    Mat4 r;
    r.m[0][0] = 1 - two * (y * y + z * z);
    r.m[0][1] = two * (x * y - z * w);
    r.m[0][2] = two * (x * z + y * w);
    r.m[1][0] = two * (x * y + z * w);
    r.m[1][1] = 1 - two * (x * x + z * z);
    r.m[1][2] = two * (y * z - x * w);
    r.m[2][0] = two * (x * z - y * w);
    r.m[2][1] = two * (y * z + x * w);
    r.m[2][2] = 1 - two * (x * x + y * y);
    return r;
}

// Undoes a turn and a shift, for example a camera's place into its view.
inline Mat4 inverse_rigid(const Mat4& t) {
    Mat4 r;
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) r.m[i][j] = t.m[j][i];
        r.m[i][3] = -(t.m[0][i] * t.m[0][3] + t.m[1][i] * t.m[1][3] + t.m[2][i] * t.m[2][3]);
    }
    return r;
}

// Clip space as Direct3D has it: -w..w in x and y, 0..w in z; w is the distance in front of the camera.
inline Mat4 perspective(float fov_y, float aspect, float near_plane, float far_plane) {
    const float y = 1.0f / std::tan(fov_y / 2.0f);
    Mat4 r;
    r.m[0][0] = y / aspect;
    r.m[1][1] = y;
    r.m[2][2] = far_plane / (near_plane - far_plane);
    r.m[2][3] = near_plane * far_plane / (near_plane - far_plane);
    r.m[3][2] = -1;
    r.m[3][3] = 0;
    return r;
}

}  // namespace fl
