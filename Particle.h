#ifndef PARTICLE_H
#define PARTICLE_H

#include <vector>
#include <queue>
#include "Math.h"
#include "Random.h"

/**
 * @brief 尾迹点结构体
 * 
 * 用于记录粒子运动的历史位置，实现拖影效果。
 * 每个尾迹点包含位置和生命周期剩余量。
 */
struct TrailPoint {
    Vector3 position;      // 尾迹点的位置
    float lifeRatio;       // 生命周期剩余比例 [0, 1]，用于透明度计算

    TrailPoint() : lifeRatio(1.0f) {}
    TrailPoint(const Vector3& pos, float ratio) : position(pos), lifeRatio(ratio) {}
};

/**
 * @brief 粒子类型枚举
 * 
 * 定义不同类型的粒子，用于区分渲染方式和物理行为。
 */
enum class ParticleType {
    Spark,          // 火花粒子 - 烟花爆炸后的主要粒子
    Sparkle,        // 闪烁粒子 - 二次爆炸的小粒子
    Rocket,         // 火箭粒子 - 上升的烟花弹
    Secondary       // 二次爆炸粒子 - 分裂后的粒子
};

/**
 * @brief 粒子配置结构体
 * 
 * 用于创建粒子时的参数配置，支持多种烟花效果。
 * 所有参数都是可配置的，便于扩展不同类型的烟花。
 */
struct ParticleConfig {
    Color startColor;           // 初始颜色
    Color endColor;             // 结束颜色（用于渐变）
    float size;                 // 粒子大小
    float lifeTime;             // 总生命周期（秒）
    float speed;                // 初始速度大小
    Vector3 position;           // 初始位置
    Vector3 velocity;           // 初始速度（如果提供，则忽略 speed）
    ParticleType type;          // 粒子类型
    bool hasTrail;              // 是否有尾迹
    int trailLength;            // 尾迹长度（点数量）
    float gravity;              // 重力影响系数
    float airResistance;        // 空气阻力系数
    float brightness;           // 初始亮度（用于发光效果）

    /**
     * @brief 默认构造函数，设置合理的默认值
     */
    ParticleConfig()
        : startColor(Color(1.0f, 1.0f, 1.0f, 1.0f))
        , endColor(Color(0.5f, 0.5f, 1.0f, 0.0f))
        , size(5.0f)
        , lifeTime(2.0f)
        , speed(10.0f)
        , position(Vector3(0.0f, 0.0f, 0.0f))
        , velocity(Vector3(0.0f, 0.0f, 0.0f))
        , type(ParticleType::Spark)
        , hasTrail(true)
        , trailLength(10)
        , gravity(9.8f)
        , airResistance(0.5f)
        , brightness(1.5f)
    {}
};

/**
 * @brief 粒子结构体
 * 
 * 粒子系统的核心数据结构。每个粒子包含：
 * - 物理状态：位置、速度、加速度
 * - 视觉状态：颜色、大小、亮度
 * - 生命周期：已存活时间、总寿命
 * - 尾迹系统：历史位置记录
 * 
 * 粒子的生命周期管理：
 * 1. 初始化时设置各种参数
 * 2. 每帧更新物理和视觉状态
 * 3. 当已存活时间超过总寿命时，标记为死亡
 */
struct Particle {
    Vector3 position;           // 当前位置
    Vector3 velocity;           // 当前速度
    Vector3 acceleration;       // 加速度（用于重力、风等外力）
    
    Color currentColor;         // 当前颜色
    Color startColor;           // 起始颜色
    Color endColor;             // 结束颜色
    
    float size;                 // 当前大小
    float startSize;            // 起始大小
    float endSize;              // 结束大小
    
    float life;                 // 已存活时间（秒）
    float lifeTime;             // 总生命周期（秒）
    float lifeRatio;            // 生命周期比例 [0, 1]，0=刚出生，1=死亡
    
    float brightness;           // 亮度（用于发光效果）
    
    ParticleType type;          // 粒子类型
    bool isAlive;               // 是否存活
    bool hasTrail;              // 是否有尾迹
    
    std::vector<TrailPoint> trail;  // 尾迹点列表
    int maxTrailLength;         // 最大尾迹长度
    
    float gravity;              // 重力影响系数
    float airResistance;        // 空气阻力系数

    /**
     * @brief 默认构造函数
     */
    Particle()
        : position(Vector3(0.0f, 0.0f, 0.0f))
        , velocity(Vector3(0.0f, 0.0f, 0.0f))
        , acceleration(Vector3(0.0f, 0.0f, 0.0f))
        , currentColor(Color(1.0f, 1.0f, 1.0f, 1.0f))
        , startColor(Color(1.0f, 1.0f, 1.0f, 1.0f))
        , endColor(Color(0.5f, 0.5f, 1.0f, 0.0f))
        , size(5.0f)
        , startSize(5.0f)
        , endSize(2.0f)
        , life(0.0f)
        , lifeTime(2.0f)
        , lifeRatio(0.0f)
        , brightness(1.0f)
        , type(ParticleType::Spark)
        , isAlive(false)
        , hasTrail(true)
        , maxTrailLength(10)
        , gravity(9.8f)
        , airResistance(0.5f)
    {}

    /**
     * @brief 初始化粒子
     * @param config 粒子配置
     * 
     * 根据配置参数初始化粒子的所有属性。
     * 如果配置中提供了速度向量，则直接使用；
     * 否则，在球面上随机方向，使用速度大小。
     */
    void init(const ParticleConfig& config) {
        position = config.position;
        startColor = config.startColor;
        endColor = config.endColor;
        currentColor = startColor;
        startSize = config.size;
        endSize = config.size * 0.3f;  // 结束时缩小到 30%
        size = startSize;
        lifeTime = config.lifeTime;
        life = 0.0f;
        lifeRatio = 0.0f;
        brightness = config.brightness;
        type = config.type;
        isAlive = true;
        hasTrail = config.hasTrail;
        maxTrailLength = config.trailLength;
        gravity = config.gravity;
        airResistance = config.airResistance;
        acceleration = Vector3(0.0f, -gravity, 0.0f);  // 重力向下

        // 设置速度
        if (config.velocity.lengthSquared() > 0.01f) {
            velocity = config.velocity;
        } else {
            // 在单位球面上随机方向
            velocity = g_random.onUnitSphere() * config.speed;
        }

        // 初始化尾迹
        if (hasTrail) {
            trail.clear();
            trail.reserve(maxTrailLength);
        }
    }

    /**
     * @brief 更新粒子状态
     * @param deltaTime 帧时间间隔（秒）
     * 
     * 物理更新算法：
     * 1. 应用空气阻力（速度衰减）
     * 2. 应用重力加速度
     * 3. 更新位置：v = v0 + a*t, p = p0 + v*t
     * 4. 更新尾迹（如果启用）
     * 5. 更新生命周期比例
     * 6. 颜色和大小插值
     * 
     * @return 是否还存活
     */
    bool update(float deltaTime) {
        if (!isAlive) return false;

        // ========== 物理更新 ==========
        
        // 应用空气阻力：v = v * (1 - r * dt)
        // 阻力与速度成正比，这是简化的流体阻力模型
        float resistance = 1.0f - airResistance * deltaTime;
        if (resistance < 0.0f) resistance = 0.0f;
        velocity *= resistance;

        // 应用加速度（主要是重力）
        // v = v0 + a * dt
        velocity += acceleration * deltaTime;

        // 更新位置
        // p = p0 + v * dt
        position += velocity * deltaTime;

        // ========== 尾迹更新 ==========
        if (hasTrail && maxTrailLength > 0) {
            // 添加新的尾迹点
            trail.emplace_back(position, 1.0f);

            // 如果超过最大长度，移除最旧的点
            while (trail.size() > static_cast<size_t>(maxTrailLength)) {
                trail.erase(trail.begin());
            }

            // 更新尾迹点的生命周期比例
            // 越旧的点，lifeRatio 越小，透明度越低
            int count = static_cast<int>(trail.size());
            for (int i = 0; i < count; ++i) {
                // 线性衰减：最新的点 1.0，最旧的点 0.1
                trail[i].lifeRatio = (i + 1) / static_cast<float>(count);
            }
        }

        // ========== 生命周期更新 ==========
        life += deltaTime;
        lifeRatio = life / lifeTime;

        // 检查是否死亡
        if (lifeRatio >= 1.0f) {
            isAlive = false;
            return false;
        }

        // ========== 视觉属性更新 ==========
        
        // 颜色插值：从 startColor 过渡到 endColor
        // 使用平滑插值：t^2 让后期变化更快
        float colorT = lifeRatio * lifeRatio;
        currentColor = Color::lerp(startColor, endColor, colorT);

        // 大小插值：从 startSize 过渡到 endSize
        // 线性插值
        size = startSize + (endSize - startSize) * lifeRatio;

        // 亮度衰减：随生命周期指数衰减
        // 这样粒子在爆炸初期最亮，然后快速衰减
        float brightnessT = 1.0f - lifeRatio;
        brightness = brightnessT * brightnessT;

        return true;
    }

    /**
     * @brief 重置粒子状态
     * 
     * 用于对象池重用粒子时，清空旧状态。
     */
    void reset() {
        isAlive = false;
        life = 0.0f;
        lifeRatio = 0.0f;
        trail.clear();
    }

    /**
     * @brief 检查是否可以分裂（产生二次爆炸）
     * @return 是否可以分裂
     * 
     * 某些类型的烟花会在主爆炸后产生二次分裂效果。
     * 例如：垂柳烟花、金色瀑布烟花等。
     */
    bool canSplit() const {
        if (type != ParticleType::Spark) return false;
        // 在生命周期中期到后期之间可能分裂
        return lifeRatio > 0.3f && lifeRatio < 0.7f && g_random.nextFloat() < 0.05f;
    }

    /**
     * @brief 获取尾迹点的颜色
     * @param index 尾迹点索引
     * @return 尾迹点的颜色（含透明度）
     */
    Color getTrailColor(size_t index) const {
        if (index >= trail.size()) return Color(0, 0, 0, 0);
        
        const TrailPoint& point = trail[index];
        Color trailColor = currentColor;
        // 尾迹点的透明度由其生命周期比例决定
        trailColor.a *= point.lifeRatio * 0.6f;
        return trailColor;
    }
};

/**
 * @brief 粒子池类
 * 
 * 高性能粒子管理系统，采用对象池模式避免频繁的内存分配。
 * 
 * 设计原理：
 * 1. 预先分配一定数量的粒子对象
 * 2. 使用链表或索引追踪空闲和活跃粒子
 * 3. 创建新粒子时，从空闲池取出；粒子死亡时，放回空闲池
 * 4. 避免了 new/delete 的频繁调用，提高性能
 * 
 * 这对于拥有大量粒子（数千甚至数万个）的系统至关重要。
 */
class ParticlePool {
public:
    /**
     * @brief 构造函数
     * @param maxParticles 最大粒子数量
     */
    ParticlePool(size_t maxParticles = 10000)
        : m_maxParticles(maxParticles)
    {
        // 预分配粒子池
        m_particles.resize(maxParticles);
        // 所有粒子初始时都在空闲列表中
        for (size_t i = 0; i < maxParticles; ++i) {
            m_freeIndices.push(i);
        }
    }

    /**
     * @brief 创建新粒子
     * @param config 粒子配置
     * @return 粒子指针，如果池已满则返回 nullptr
     */
    Particle* createParticle(const ParticleConfig& config) {
        if (m_freeIndices.empty()) {
            return nullptr;  // 粒子池已满
        }

        // 从空闲列表取出一个索引
        size_t index = m_freeIndices.front();
        m_freeIndices.pop();

        // 初始化粒子
        Particle& particle = m_particles[index];
        particle.init(config);

        // 加入活跃列表
        m_activeIndices.push_back(index);

        return &particle;
    }

    /**
     * @brief 更新所有活跃粒子
     * @param deltaTime 帧时间间隔
     * 
     * 这是性能关键路径。每次更新：
     * 1. 遍历所有活跃粒子
     * 2. 调用 update() 方法
     * 3. 标记死亡粒子，之后回收
     */
    void update(float deltaTime) {
        // 收集死亡粒子的索引
        std::vector<size_t> deadIndices;

        // 遍历活跃粒子
        for (auto it = m_activeIndices.begin(); it != m_activeIndices.end();) {
            size_t index = *it;
            Particle& particle = m_particles[index];

            if (particle.isAlive) {
                bool stillAlive = particle.update(deltaTime);
                if (!stillAlive) {
                    deadIndices.push_back(index);
                    it = m_activeIndices.erase(it);
                } else {
                    ++it;
                }
            } else {
                deadIndices.push_back(index);
                it = m_activeIndices.erase(it);
            }
        }

        // 回收死亡粒子
        for (size_t index : deadIndices) {
            m_particles[index].reset();
            m_freeIndices.push(index);
        }
    }

    /**
     * @brief 获取所有活跃粒子
     * @return 活跃粒子列表
     */
    std::vector<Particle*> getActiveParticles() {
        std::vector<Particle*> active;
        active.reserve(m_activeIndices.size());
        for (size_t index : m_activeIndices) {
            active.push_back(&m_particles[index]);
        }
        return active;
    }

    /**
     * @brief 获取活跃粒子数量
     * @return 活跃粒子数量
     */
    size_t getActiveCount() const {
        return m_activeIndices.size();
    }

    /**
     * @brief 获取最大粒子数量
     * @return 最大粒子数量
     */
    size_t getMaxCount() const {
        return m_maxParticles;
    }

    /**
     * @brief 清空所有粒子
     */
    void clear() {
        // 所有活跃粒子放回空闲列表
        for (size_t index : m_activeIndices) {
            m_particles[index].reset();
            m_freeIndices.push(index);
        }
        m_activeIndices.clear();
    }

private:
    size_t m_maxParticles;              // 最大粒子数量
    std::vector<Particle> m_particles;  // 粒子对象池
    std::queue<size_t> m_freeIndices;   // 空闲粒子索引队列
    std::vector<size_t> m_activeIndices; // 活跃粒子索引列表
};

#endif // PARTICLE_H
