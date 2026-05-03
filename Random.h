#ifndef RANDOM_H
#define RANDOM_H

#include <random>
#include <chrono>
#include "Math.h"

/**
 * @brief 随机数生成器类
 * 
 * 提供各种分布的随机数生成，包括：
 * - 均匀分布（整数、浮点数）
 * - 正态分布
 * - 球坐标系随机点
 * - 随机颜色
 * 
 * 所有随机数使用高性能的梅森旋转算法（MT19937）生成，
 * 并在构造时使用系统时间或固定种子初始化。
 */
class Random {
public:
    /**
     * @brief 构造函数
     * @param seed 随机种子，使用默认值时使用系统时间
     */
    Random(unsigned int seed = 0) {
        if (seed == 0) {
            // 使用高分辨率时钟作为随机种子
            auto now = std::chrono::high_resolution_clock::now();
            auto duration = now.time_since_epoch();
            seed = static_cast<unsigned int>(
                std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count()
            );
        }
        m_generator.seed(seed);
    }

    /**
     * @brief 生成 [0, 1] 范围内的随机浮点数
     * @return 随机浮点数
     */
    float nextFloat() {
        return m_distributionFloat(m_generator);
    }

    /**
     * @brief 生成 [min, max] 范围内的随机浮点数
     * @param min 最小值
     * @param max 最大值
     * @return 随机浮点数
     */
    float range(float min, float max) {
        std::uniform_real_distribution<float> dist(min, max);
        return dist(m_generator);
    }

    /**
     * @brief 生成 [min, max] 范围内的随机整数
     * @param min 最小值
     * @param max 最大值（含）
     * @return 随机整数
     */
    int range(int min, int max) {
        std::uniform_int_distribution<int> dist(min, max);
        return dist(m_generator);
    }

    /**
     * @brief 生成均值为 0 的正态分布随机数
     * @param sigma 标准差
     * @return 正态分布随机数
     */
    float normal(float sigma = 1.0f) {
        std::normal_distribution<float> dist(0.0f, sigma);
        return dist(m_generator);
    }

    /**
     * @brief 生成单位球面上的随机点（均匀分布）
     * @return 单位球面上的随机单位向量
     * 
     * 算法说明：
     * 1. 首先生成单位立方体中的随机点
     * 2. 剔除长度大于 1 的点（拒绝采样）
     * 3. 归一化得到球面上的点
     * 
     * 这种方法确保在球面上均匀分布，而不是在各维度独立分布。
     */
    Vector3 onUnitSphere() {
        Vector3 v;
        float lengthSq;
        do {
            v.x = range(-1.0f, 1.0f);
            v.y = range(-1.0f, 1.0f);
            v.z = range(-1.0f, 1.0f);
            lengthSq = v.lengthSquared();
        } while (lengthSq > 1.0f || lengthSq < 0.01f);
        
        return v.normalized();
    }

    /**
     * @brief 生成半球上的随机点（沿给定方向）
     * @param direction 半球朝向
     * @return 半球上的随机单位向量
     * 
     * 用于烟花爆炸时向上发射的粒子。
     */
    Vector3 onHemisphere(const Vector3& direction) {
        Vector3 point = onUnitSphere();
        // 如果点在相反半球，反转它
        if (point.dot(direction) < 0.0f) {
            point = point * -1.0f;
        }
        return point;
    }

    /**
     * @brief 生成指定半径范围内的随机点
     * @param radius 最大半径
     * @return 球体内的随机点
     */
    Vector3 insideUnitSphere(float radius = 1.0f) {
        return onUnitSphere() * nextFloat() * radius;
    }

    /**
     * @brief 生成随机颜色
     * @param alpha 透明度
     * @return 随机 RGB 颜色
     */
    Color color(float alpha = 1.0f) {
        return Color(nextFloat(), nextFloat(), nextFloat(), alpha);
    }

    /**
     * @brief 生成指定色相范围内的随机颜色
     * @param hueStart 起始色相 [0, 1]
     * @param hueEnd 结束色相 [0, 1]
     * @param saturation 饱和度 [0, 1]
     * @param value 明度 [0, 1]
     * @param alpha 透明度
     * @return HSV 转换后的颜色
     */
    Color colorHueRange(float hueStart, float hueEnd, float saturation = 1.0f, float value = 1.0f, float alpha = 1.0f) {
        float hue = range(hueStart, hueEnd);
        return Color::fromHSV(hue, saturation, value, alpha);
    }

    /**
     * @brief 从预设的烟花颜色中随机选择
     * @return 烟花颜色
     * 
     * 包括：红色、橙色、黄色、绿色、蓝色、紫色、青色、品红、金色、银色
     */
    Color fireworkColor() {
        int type = range(0, 9);
        switch (type) {
            case 0: return Color(1.0f, 0.2f, 0.2f);  // 红色
            case 1: return Color(1.0f, 0.6f, 0.2f);  // 橙色
            case 2: return Color(1.0f, 1.0f, 0.2f);  // 黄色
            case 3: return Color(0.2f, 1.0f, 0.2f);  // 绿色
            case 4: return Color(0.2f, 0.6f, 1.0f);  // 蓝色
            case 5: return Color(0.8f, 0.2f, 1.0f);  // 紫色
            case 6: return Color(0.2f, 1.0f, 1.0f);  // 青色
            case 7: return Color(1.0f, 0.2f, 0.8f);  // 品红
            case 8: return Color(1.0f, 0.8f, 0.3f);  // 金色
            case 9: return Color(0.9f, 0.9f, 1.0f);  // 银色
            default: return Color(1.0f, 1.0f, 1.0f); // 白色
        }
    }

private:
    std::mt19937 m_generator;                              // 梅森旋转算法随机数生成器
    std::uniform_real_distribution<float> m_distributionFloat{0.0f, 1.0f};  // 默认浮点分布
};

/**
 * @brief 全局随机数生成器实例
 * 
 * 方便在代码各处直接使用，避免重复创建 Random 对象。
 */
extern Random g_random;

#endif // RANDOM_H
