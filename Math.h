#ifndef MATH_H
#define MATH_H

#include <cmath>
#include <algorithm>

/**
 * @brief 3D向量类，用于表示位置、速度、加速度等物理量
 * 
 * 该类封装了3D空间中的基本向量运算，包括：
 * - 基本代数运算（加、减、数乘）
 * - 几何运算（点积、叉积、归一化）
 * - 物理相关运算（长度计算、距离计算）
 * 
 * 所有运算都通过运算符重载实现，使用直观且高效。
 */
struct Vector3 {
    float x, y, z;

    /**
     * @brief 默认构造函数，初始化为零向量
     */
    Vector3() : x(0.0f), y(0.0f), z(0.0f) {}

    /**
     * @brief 带参数的构造函数
     * @param x X分量
     * @param y Y分量
     * @param z Z分量
     */
    Vector3(float x, float y, float z) : x(x), y(y), z(z) {}

    /**
     * @brief 向量加法
     * @param other 另一个向量
     * @return 相加后的新向量
     */
    Vector3 operator+(const Vector3& other) const {
        return Vector3(x + other.x, y + other.y, z + other.z);
    }

    /**
     * @brief 向量减法
     * @param other 另一个向量
     * @return 相减后的新向量
     */
    Vector3 operator-(const Vector3& other) const {
        return Vector3(x - other.x, y - other.y, z - other.z);
    }

    /**
     * @brief 向量数乘
     * @param scalar 标量值
     * @return 缩放后的新向量
     */
    Vector3 operator*(float scalar) const {
        return Vector3(x * scalar, y * scalar, z * scalar);
    }

    /**
     * @brief 向量除法
     * @param scalar 标量值
     * @return 缩放后的新向量
     */
    Vector3 operator/(float scalar) const {
        if (std::fabs(scalar) > 1e-6f) {
            return Vector3(x / scalar, y / scalar, z / scalar);
        }
        return Vector3(0.0f, 0.0f, 0.0f);
    }

    /**
     * @brief 向量加法赋值
     * @param other 另一个向量
     * @return 自身引用
     */
    Vector3& operator+=(const Vector3& other) {
        x += other.x;
        y += other.y;
        z += other.z;
        return *this;
    }

    /**
     * @brief 向量减法赋值
     * @param other 另一个向量
     * @return 自身引用
     */
    Vector3& operator-=(const Vector3& other) {
        x -= other.x;
        y -= other.y;
        z -= other.z;
        return *this;
    }

    /**
     * @brief 向量数乘赋值
     * @param scalar 标量值
     * @return 自身引用
     */
    Vector3& operator*=(float scalar) {
        x *= scalar;
        y *= scalar;
        z *= scalar;
        return *this;
    }

    /**
     * @brief 计算向量长度（模）
     * @return 向量的长度
     */
    float length() const {
        return std::sqrt(x * x + y * y + z * z);
    }

    /**
     * @brief 计算向量长度的平方
     * @return 向量长度的平方，避免开方运算，更高效
     */
    float lengthSquared() const {
        return x * x + y * y + z * z;
    }

    /**
     * @brief 归一化向量（转为单位向量）
     * @return 归一化后的新向量
     */
    Vector3 normalized() const {
        float len = length();
        if (len > 1e-6f) {
            return *this / len;
        }
        return Vector3(0.0f, 0.0f, 0.0f);
    }

    /**
     * @brief 点积运算
     * @param other 另一个向量
     * @return 点积结果
     */
    float dot(const Vector3& other) const {
        return x * other.x + y * other.y + z * other.z;
    }

    /**
     * @brief 叉积运算
     * @param other 另一个向量
     * @return 叉积结果
     */
    Vector3 cross(const Vector3& other) const {
        return Vector3(
            y * other.z - z * other.y,
            z * other.x - x * other.z,
            x * other.y - y * other.x
        );
    }

    /**
     * @brief 计算两个向量之间的距离
     * @param a 第一个向量
     * @param b 第二个向量
     * @return 距离
     */
    static float distance(const Vector3& a, const Vector3& b) {
        return (a - b).length();
    }

    /**
     * @brief 线性插值
     * @param a 起始向量
     * @param b 结束向量
     * @param t 插值参数 [0, 1]
     * @return 插值后的向量
     */
    static Vector3 lerp(const Vector3& a, const Vector3& b, float t) {
        return Vector3(
            a.x + (b.x - a.x) * t,
            a.y + (b.y - a.y) * t,
            a.z + (b.z - a.z) * t
        );
    }
};

/**
 * @brief RGBA颜色结构体
 * 
 * 用于表示粒子的颜色，包括透明度。
 * 支持颜色的基本运算和插值。
 */
struct Color {
    float r, g, b, a;

    /**
     * @brief 默认构造函数，初始化为黑色完全透明
     */
    Color() : r(0.0f), g(0.0f), b(0.0f), a(0.0f) {}

    /**
     * @brief 带参数的构造函数
     * @param r 红色分量 [0, 1]
     * @param g 绿色分量 [0, 1]
     * @param b 蓝色分量 [0, 1]
     * @param a 透明度 [0, 1]，默认 1.0
     */
    Color(float r, float g, float b, float a = 1.0f) : r(r), g(g), b(b), a(a) {}

    /**
     * @brief 颜色乘法（用于衰减或混合）
     * @param scalar 标量值
     * @return 缩放后的颜色
     */
    Color operator*(float scalar) const {
        return Color(
            std::clamp(r * scalar, 0.0f, 1.0f),
            std::clamp(g * scalar, 0.0f, 1.0f),
            std::clamp(b * scalar, 0.0f, 1.0f),
            std::clamp(a * scalar, 0.0f, 1.0f)
        );
    }

    /**
     * @brief 颜色乘法赋值
     * @param scalar 标量值
     * @return 自身引用
     */
    Color& operator*=(float scalar) {
        r = std::clamp(r * scalar, 0.0f, 1.0f);
        g = std::clamp(g * scalar, 0.0f, 1.0f);
        b = std::clamp(b * scalar, 0.0f, 1.0f);
        a = std::clamp(a * scalar, 0.0f, 1.0f);
        return *this;
    }

    /**
     * @brief 颜色加法
     * @param other 另一个颜色
     * @return 相加后的颜色
     */
    Color operator+(const Color& other) const {
        return Color(
            std::clamp(r + other.r, 0.0f, 1.0f),
            std::clamp(g + other.g, 0.0f, 1.0f),
            std::clamp(b + other.b, 0.0f, 1.0f),
            std::clamp(a + other.a, 0.0f, 1.0f)
        );
    }

    /**
     * @brief 线性插值颜色
     * @param a 起始颜色
     * @param b 结束颜色
     * @param t 插值参数 [0, 1]
     * @return 插值后的颜色
     */
    static Color lerp(const Color& a, const Color& b, float t) {
        return Color(
            a.r + (b.r - a.r) * t,
            a.g + (b.g - a.g) * t,
            a.b + (b.b - a.b) * t,
            a.a + (b.a - a.a) * t
        );
    }

    /**
     * @brief 将 HSV 颜色空间转换为 RGB
     * @param h 色相 [0, 1]
     * @param s 饱和度 [0, 1]
     * @param v 明度 [0, 1]
     * @param a 透明度
     * @return RGB颜色
     */
    static Color fromHSV(float h, float s, float v, float a = 1.0f) {
        h = std::fmod(h, 1.0f);
        if (h < 0) h += 1.0f;
        
        int i = static_cast<int>(h * 6.0f);
        float f = h * 6.0f - i;
        float p = v * (1.0f - s);
        float q = v * (1.0f - f * s);
        float t = v * (1.0f - (1.0f - f) * s);

        switch (i % 6) {
            case 0: return Color(v, t, p, a);
            case 1: return Color(q, v, p, a);
            case 2: return Color(p, v, t, a);
            case 3: return Color(p, q, v, a);
            case 4: return Color(t, p, v, a);
            case 5: return Color(v, p, q, a);
            default: return Color(v, t, p, a);
        }
    }
};

/**
 * @brief 4x4 矩阵类
 * 
 * 用于 3D 变换，包括投影矩阵、视图矩阵等。
 * 采用列主序存储，与 OpenGL 兼容。
 */
struct Matrix4 {
    float m[16];

    /**
     * @brief 默认构造函数，创建单位矩阵
     */
    Matrix4() {
        for (int i = 0; i < 16; ++i) {
            m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
        }
    }

    /**
     * @brief 创建透视投影矩阵
     * @param fov 视场角（弧度）
     * @param aspect 宽高比
     * @param nearPlane 近裁剪面
     * @param farPlane 远裁剪面
     * @return 透视投影矩阵
     */
    static Matrix4 perspective(float fov, float aspect, float nearPlane, float farPlane) {
        Matrix4 mat;
        
        // 安全检查
        if (aspect <= 0.0f) aspect = 1.0f;
        if (nearPlane <= 0.0f) nearPlane = 0.1f;
        if (farPlane <= nearPlane + 0.1f) farPlane = nearPlane + 100.0f;
        if (fov <= 0.0f || fov >= 3.14159f) fov = 1.0f;
        
        float tanHalfFov = std::tan(fov / 2.0f);
        if (tanHalfFov <= 0.0f) tanHalfFov = 0.1f;
        
        mat.m[0] = 1.0f / (aspect * tanHalfFov);
        mat.m[5] = 1.0f / tanHalfFov;
        mat.m[10] = -(farPlane + nearPlane) / (farPlane - nearPlane);
        mat.m[11] = -1.0f;
        mat.m[14] = -(2.0f * farPlane * nearPlane) / (farPlane - nearPlane);
        mat.m[15] = 0.0f;
        return mat;
    }

    /**
     * @brief 创建正交投影矩阵
     * @param left 左边界
     * @param right 右边界
     * @param bottom 下边界
     * @param top 上边界
     * @param nearPlane 近裁剪面
     * @param farPlane 远裁剪面
     * @return 正交投影矩阵
     */
    static Matrix4 ortho(float left, float right, float bottom, float top, float nearPlane, float farPlane) {
        Matrix4 mat;
        
        // 安全检查
        if (std::fabs(right - left) < 0.001f) {
            right = left + 1.0f;
        }
        if (std::fabs(top - bottom) < 0.001f) {
            top = bottom + 1.0f;
        }
        if (std::fabs(farPlane - nearPlane) < 0.001f) {
            farPlane = nearPlane + 1.0f;
        }
        
        mat.m[0] = 2.0f / (right - left);
        mat.m[5] = 2.0f / (top - bottom);
        mat.m[10] = -2.0f / (farPlane - nearPlane);
        mat.m[12] = -(right + left) / (right - left);
        mat.m[13] = -(top + bottom) / (top - bottom);
        mat.m[14] = -(farPlane + nearPlane) / (farPlane - nearPlane);
        return mat;
    }

    /**
     * @brief 创建观察矩阵（相机视角）
     * @param eye 相机位置
     * @param target 观察目标点
     * @param up 上方向向量
     * @return 观察矩阵
     */
    static Matrix4 lookAt(const Vector3& eye, const Vector3& target, const Vector3& up) {
        Vector3 f = (target - eye).normalized();
        
        // 安全检查：如果前方向量为零，使用默认方向
        if (f.lengthSquared() < 0.001f) {
            f = Vector3(0.0f, 0.0f, -1.0f);
        }
        
        Vector3 s = f.cross(up).normalized();
        
        // 安全检查：如果右方向量为零，重新计算
        if (s.lengthSquared() < 0.001f) {
            // 使用备用上方向
            Vector3 altUp;
            if (std::fabs(up.y) < 0.9f) {
                altUp = Vector3(0.0f, 1.0f, 0.0f);
            } else {
                altUp = Vector3(0.0f, 0.0f, 1.0f);
            }
            s = f.cross(altUp).normalized();
        }
        
        Vector3 u = s.cross(f);

        Matrix4 mat;
        mat.m[0] = s.x;
        mat.m[4] = s.y;
        mat.m[8] = s.z;
        mat.m[1] = u.x;
        mat.m[5] = u.y;
        mat.m[9] = u.z;
        mat.m[2] = -f.x;
        mat.m[6] = -f.y;
        mat.m[10] = -f.z;
        mat.m[12] = -s.dot(eye);
        mat.m[13] = -u.dot(eye);
        mat.m[14] = f.dot(eye);
        return mat;
    }

    /**
     * @brief 创建平移矩阵
     * @param translation 平移向量
     * @return 平移矩阵
     */
    static Matrix4 translate(const Vector3& translation) {
        Matrix4 mat;
        mat.m[12] = translation.x;
        mat.m[13] = translation.y;
        mat.m[14] = translation.z;
        return mat;
    }

    /**
     * @brief 创建缩放矩阵
     * @param scale 缩放向量
     * @return 缩放矩阵
     */
    static Matrix4 scale(const Vector3& scale) {
        Matrix4 mat;
        mat.m[0] = scale.x;
        mat.m[5] = scale.y;
        mat.m[10] = scale.z;
        return mat;
    }
};

#endif // MATH_H
