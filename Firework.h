#ifndef FIREWORK_H
#define FIREWORK_H

#include <vector>
#include <memory>
#include "Particle.h"
#include "Math.h"
#include "Random.h"

/**
 * @brief 烟花类型枚举
 * 
 * 定义不同类型的烟花效果，每种类型有不同的爆炸模式和粒子行为。
 */
enum class FireworkType {
    Standard,           // 标准烟花 - 球形爆炸
    Chrysanthemum,      // 菊花型 - 浓密球形
    Peony,              // 牡丹型 - 大球形，带尾迹
    Willow,             // 垂柳型 - 长下落尾迹
    Ring,               // 环形 - 圆环爆炸
    Palm,               // 棕榈型 - 向上伸展的分支
    Double,             // 双层 - 两次爆炸
    Strobe,             // 闪烁型 - 快速闪烁
    GoldenRain,         // 金色雨 - 金色下落粒子
    Crackle,            // 爆裂型 - 二次小爆炸
};

/**
 * @brief 烟花配置结构体
 * 
 * 用于创建烟花时的参数配置，支持多种烟花效果。
 */
struct FireworkConfig {
    FireworkType type;              // 烟花类型
    Vector3 launchPosition;         // 发射位置
    Vector3 targetPosition;         // 目标爆炸位置
    Color primaryColor;             // 主颜色
    Color secondaryColor;           // 次要颜色
    float launchSpeed;              // 发射速度
    int particleCount;              // 爆炸粒子数量
    float particleSpeed;            // 粒子速度
    float particleLife;             // 粒子生命周期
    float particleSize;             // 粒子大小
    bool hasTrail;                  // 是否有尾迹
    int trailLength;                // 尾迹长度
    float gravity;                  // 重力系数
    float airResistance;            // 空气阻力

    /**
     * @brief 默认构造函数
     */
    FireworkConfig()
        : type(FireworkType::Standard)
        , launchPosition(Vector3(0.0f, -5.0f, 0.0f))
        , targetPosition(Vector3(0.0f, 5.0f, 0.0f))
        , primaryColor(Color(1.0f, 0.2f, 0.2f))
        , secondaryColor(Color(1.0f, 1.0f, 0.2f))
        , launchSpeed(15.0f)
        , particleCount(200)
        , particleSpeed(12.0f)
        , particleLife(2.5f)
        , particleSize(6.0f)
        , hasTrail(true)
        , trailLength(15)
        , gravity(9.8f)
        , airResistance(0.4f)
    {}
};

/**
 * @brief 烟花火箭类
 * 
 * 表示一个正在上升的烟花弹，包含：
 * - 发射位置和目标位置
 * - 上升物理模拟
 * - 到达目标后的爆炸逻辑
 * 
 * 物理模拟说明：
 * 火箭在上升过程中受到：
 * 1. 初始发射速度
 * 2. 重力加速度（向下）
 * 3. 空气阻力
 * 
 * 当火箭达到最高点（速度接近0或超过目标高度）时触发爆炸。
 */
class FireworkRocket {
public:
    /**
     * @brief 火箭状态
     */
    enum class State {
        Launched,       // 已发射，正在上升
        Exploding,      // 正在爆炸
        Done            // 完成
    };

    FireworkRocket()
        : m_state(State::Launched)
        , m_position(Vector3(0.0f, 0.0f, 0.0f))
        , m_velocity(Vector3(0.0f, 0.0f, 0.0f))
        , m_acceleration(Vector3(0.0f, -9.8f, 0.0f))
        , m_life(0.0f)
        , m_maxLife(3.0f)
    {}

    /**
     * @brief 初始化火箭
     * @param config 烟花配置
     */
    void init(const FireworkConfig& config) {
        m_config = config;
        m_position = config.launchPosition;
        m_state = State::Launched;
        m_life = 0.0f;
        m_acceleration = Vector3(0.0f, -config.gravity, 0.0f);
        
        // 计算发射方向：从发射位置指向目标位置
        Vector3 direction = config.targetPosition - config.launchPosition;
        float distance = direction.length();
        
        if (distance > 0.01f) {
            direction = direction.normalized();
        } else {
            direction = Vector3(0.0f, 1.0f, 0.0f);
        }

        // 设置初始速度
        // 基于目标距离计算需要的初始速度
        // v = sqrt(2 * g * h) 是达到高度 h 所需的垂直速度
        float heightDiff = config.targetPosition.y - config.launchPosition.y + 2.0f;
        // 确保不会对负数开平方
        if (heightDiff < 0.1f) {
            heightDiff = 0.1f;
        }
        float verticalSpeed = std::sqrt(2.0f * config.gravity * heightDiff);
        // 添加一些随机性
        verticalSpeed *= g_random.range(0.9f, 1.1f);
        
        m_velocity = direction * verticalSpeed;
        
        // 调整最大生命周期
        // 安全检查：防止除零
        float safeLaunchSpeed = config.launchSpeed;
        if (safeLaunchSpeed < 0.1f) safeLaunchSpeed = 10.0f;
        m_maxLife = 2.0f + (distance / safeLaunchSpeed) * 1.5f;
    }

    /**
     * @brief 更新火箭状态
     * @param deltaTime 帧时间间隔
     * @param particlePool 粒子池（用于创建发射尾迹粒子）
     * @return 是否还需要更新
     * 
     * 物理更新算法：
     * 1. 应用重力加速度
     * 2. 应用空气阻力
     * 3. 更新位置
     * 4. 检查是否到达爆炸条件
     * 
     * 爆炸条件：
     * - 达到或超过目标高度
     * - 垂直速度变为负数（开始下落）
     * - 超过最大生命周期
     */
    bool update(float deltaTime, ParticlePool& particlePool) {
        if (m_state == State::Done) return false;

        if (m_state == State::Launched) {
            // ========== 物理更新 ==========
            
            // 应用空气阻力
            float resistance = 1.0f - m_config.airResistance * 0.3f * deltaTime;
            if (resistance < 0.0f) resistance = 0.0f;
            m_velocity *= resistance;

            // 应用重力
            m_velocity += m_acceleration * deltaTime;

            // 更新位置
            Vector3 oldPosition = m_position;
            m_position += m_velocity * deltaTime;

            // 更新生命周期
            m_life += deltaTime;

            // ========== 发射尾迹粒子 ==========
            // 在火箭尾部创建小火花粒子
            if (g_random.nextFloat() < 0.5f) {
                ParticleConfig trailConfig;
                trailConfig.position = m_position;
                trailConfig.type = ParticleType::Rocket;
                trailConfig.startColor = Color(1.0f, 0.8f, 0.3f, 1.0f);
                trailConfig.endColor = Color(0.5f, 0.3f, 0.1f, 0.0f);
                trailConfig.size = 3.0f;
                trailConfig.lifeTime = 0.5f;
                trailConfig.speed = 2.0f;
                trailConfig.hasTrail = false;
                trailConfig.gravity = 4.9f;
                trailConfig.airResistance = 1.0f;
                trailConfig.brightness = 1.0f;
                
                // 随机方向，稍微向后
                Vector3 trailDir = g_random.onUnitSphere();
                Vector3 rocketDir = m_velocity.normalized();
                if (trailDir.dot(rocketDir) > 0.0f) {
                    trailDir = trailDir * -1.0f;
                }
                trailConfig.velocity = trailDir * trailConfig.speed;
                
                particlePool.createParticle(trailConfig);
            }

            // ========== 检查爆炸条件 ==========
            
            // 条件1：达到或超过目标高度
            if (m_position.y >= m_config.targetPosition.y) {
                explode(particlePool);
                return true;
            }

            // 条件2：垂直速度变为负数（开始下落）
            if (m_velocity.y < 0.5f && m_position.y > m_config.launchPosition.y + 2.0f) {
                explode(particlePool);
                return true;
            }

            // 条件3：超过最大生命周期
            if (m_life >= m_maxLife) {
                explode(particlePool);
                return true;
            }
        }

        return m_state != State::Done;
    }

    /**
     * @brief 触发爆炸
     * @param particlePool 粒子池，用于创建爆炸粒子
     * 
     * 爆炸算法：
     * 根据烟花类型创建不同的粒子分布模式：
     * 
     * 1. Standard - 标准球形爆炸
     *    - 粒子在球面上均匀分布
     *    - 速度大小有随机变化
     * 
     * 2. Chrysanthemum - 菊花型
     *    - 更多粒子，更密集
     *    - 速度稍慢，停留时间更长
     * 
     * 3. Peony - 牡丹型
     *    - 大球形，带明显尾迹
     *    - 粒子较大，颜色更丰富
     * 
     * 4. Willow - 垂柳型
     *    - 粒子初始向上，然后受重力下落
     *    - 长尾迹，模拟柳枝效果
     * 
     * 5. Ring - 环形
     *    - 粒子在水平面上形成圆环
     *    - 向上速度分量很小
     * 
     * 6. Palm - 棕榈型
     *    - 粒子向上伸展，形成棕榈树枝形状
     *    - 初始向上速度大，水平速度小
     * 
     * 7. Double - 双层
     *    - 先内爆，后外爆
     *    - 或相反顺序
     * 
     * 8. Strobe - 闪烁型
     *    - 粒子快速闪烁（生命周期短，多批次）
     * 
     * 9. GoldenRain - 金色雨
     *    - 金色粒子，受重力影响大
     *    - 长尾迹，模拟下雨效果
     * 
     * 10. Crackle - 爆裂型
     *     - 主爆炸后，部分粒子二次分裂
     *     - 模拟爆炸声效果
     */
    void explode(ParticlePool& particlePool) {
        m_state = State::Exploding;
        
        // 根据烟花类型执行不同的爆炸逻辑
        switch (m_config.type) {
            case FireworkType::Standard:
                explodeStandard(particlePool);
                break;
            case FireworkType::Chrysanthemum:
                explodeChrysanthemum(particlePool);
                break;
            case FireworkType::Peony:
                explodePeony(particlePool);
                break;
            case FireworkType::Willow:
                explodeWillow(particlePool);
                break;
            case FireworkType::Ring:
                explodeRing(particlePool);
                break;
            case FireworkType::Palm:
                explodePalm(particlePool);
                break;
            case FireworkType::Double:
                explodeDouble(particlePool);
                break;
            case FireworkType::Strobe:
                explodeStrobe(particlePool);
                break;
            case FireworkType::GoldenRain:
                explodeGoldenRain(particlePool);
                break;
            case FireworkType::Crackle:
                explodeCrackle(particlePool);
                break;
        }
        
        m_state = State::Done;
    }

    /**
     * @brief 获取当前位置
     * @return 火箭位置
     */
    Vector3 getPosition() const { return m_position; }

    /**
     * @brief 获取当前状态
     * @return 火箭状态
     */
    State getState() const { return m_state; }

private:
    // ========== 各种爆炸类型的实现 ==========

    /**
     * @brief 标准球形爆炸
     * 
     * 算法：
     * 1. 在单位球面上生成随机方向
     * 2. 速度大小有 ±20% 的随机变化
     * 3. 颜色在主色和辅色之间插值
     * 4. 所有粒子从同一点发射
     */
    void explodeStandard(ParticlePool& particlePool) {
        int count = m_config.particleCount;
        
        for (int i = 0; i < count; ++i) {
            ParticleConfig config;
            config.position = m_position;
            config.type = ParticleType::Spark;
            config.hasTrail = m_config.hasTrail;
            config.trailLength = m_config.trailLength;
            config.gravity = m_config.gravity;
            config.airResistance = m_config.airResistance;
            
            // 随机方向（球面）
            Vector3 direction = g_random.onUnitSphere();
            float speedVariation = g_random.range(0.8f, 1.2f);
            config.velocity = direction * m_config.particleSpeed * speedVariation;
            
            // 颜色插值
            float colorT = g_random.nextFloat();
            config.startColor = Color::lerp(m_config.primaryColor, m_config.secondaryColor, colorT);
            config.endColor = config.startColor * 0.3f;
            config.endColor.a = 0.0f;
            
            // 大小随机变化
            config.size = m_config.particleSize * g_random.range(0.8f, 1.2f);
            config.lifeTime = m_config.particleLife * g_random.range(0.9f, 1.1f);
            config.brightness = 1.5f;
            
            particlePool.createParticle(config);
        }
    }

    /**
     * @brief 菊花型爆炸
     * 
     * 特点：
     * - 更多粒子（1.5倍）
     * - 更密集的分布
     * - 稍慢的速度，更长的生命周期
     * - 模拟菊花绽放的效果
     */
    void explodeChrysanthemum(ParticlePool& particlePool) {
        int count = static_cast<int>(m_config.particleCount * 1.5f);
        
        for (int i = 0; i < count; ++i) {
            ParticleConfig config;
            config.position = m_position;
            config.type = ParticleType::Spark;
            config.hasTrail = true;
            config.trailLength = static_cast<int>(m_config.trailLength * 0.8f);
            config.gravity = m_config.gravity * 0.7f;  // 较小重力，停留更久
            config.airResistance = m_config.airResistance * 0.8f;
            
            Vector3 direction = g_random.onUnitSphere();
            float speedVariation = g_random.range(0.7f, 1.1f);
            config.velocity = direction * m_config.particleSpeed * 0.85f * speedVariation;
            
            float colorT = g_random.nextFloat();
            config.startColor = Color::lerp(m_config.primaryColor, m_config.secondaryColor, colorT);
            config.endColor = config.startColor * 0.2f;
            config.endColor.a = 0.0f;
            
            config.size = m_config.particleSize * g_random.range(0.7f, 1.0f);
            config.lifeTime = m_config.particleLife * 1.3f;  // 更长寿命
            config.brightness = 1.8f;
            
            particlePool.createParticle(config);
        }
    }

    /**
     * @brief 牡丹型爆炸
     * 
     * 特点：
     * - 大粒子
     * - 明显的尾迹
     * - 颜色丰富，多色混合
     * - 模拟牡丹花瓣
     */
    void explodePeony(ParticlePool& particlePool) {
        int count = static_cast<int>(m_config.particleCount * 1.2f);
        
        for (int i = 0; i < count; ++i) {
            ParticleConfig config;
            config.position = m_position;
            config.type = ParticleType::Spark;
            config.hasTrail = true;
            config.trailLength = static_cast<int>(m_config.trailLength * 1.5f);  // 长尾迹
            config.gravity = m_config.gravity;
            config.airResistance = m_config.airResistance * 0.7f;
            
            Vector3 direction = g_random.onUnitSphere();
            // 稍微偏向半球上方
            if (direction.y < -0.3f) {
                direction.y *= 0.5f;
                direction = direction.normalized();
            }
            
            float speedVariation = g_random.range(0.6f, 1.3f);
            config.velocity = direction * m_config.particleSpeed * speedVariation;
            
            // 多色混合
            float hue = g_random.range(0.0f, 1.0f);
            Color baseColor = Color::fromHSV(hue, 1.0f, 1.0f);
            config.startColor = Color::lerp(m_config.primaryColor, baseColor, 0.5f);
            config.endColor = config.startColor * 0.15f;
            config.endColor.a = 0.0f;
            
            config.size = m_config.particleSize * g_random.range(0.9f, 1.3f);  // 大粒子
            config.lifeTime = m_config.particleLife * 1.5f;
            config.brightness = 2.0f;  // 更亮
            
            particlePool.createParticle(config);
        }
    }

    /**
     * @brief 垂柳型爆炸
     * 
     * 特点：
     * - 粒子初始向上，然后下落
     * - 非常长的尾迹
     * - 重力影响大
     * - 模拟垂柳枝条
     */
    void explodeWillow(ParticlePool& particlePool) {
        int count = m_config.particleCount;
        
        for (int i = 0; i < count; ++i) {
            ParticleConfig config;
            config.position = m_position;
            config.type = ParticleType::Spark;
            config.hasTrail = true;
            config.trailLength = static_cast<int>(m_config.trailLength * 2.0f);  // 极长尾迹
            config.gravity = m_config.gravity * 1.5f;  // 大重力
            config.airResistance = m_config.airResistance * 0.3f;  // 小阻力，下落更快
            
            // 在上半球随机方向
            Vector3 direction = g_random.onHemisphere(Vector3(0.0f, 1.0f, 0.0f));
            // 水平分量稍大
            direction.x *= 1.3f;
            direction.z *= 1.3f;
            direction = direction.normalized();
            
            float speedVariation = g_random.range(0.8f, 1.2f);
            config.velocity = direction * m_config.particleSpeed * 0.9f * speedVariation;
            
            // 白色/金色
            float colorT = g_random.nextFloat();
            config.startColor = Color::lerp(
                Color(1.0f, 0.95f, 0.8f),
                Color(0.9f, 0.85f, 0.6f),
                colorT
            );
            config.endColor = config.startColor * 0.1f;
            config.endColor.a = 0.0f;
            
            config.size = m_config.particleSize * g_random.range(0.6f, 0.9f);
            config.lifeTime = m_config.particleLife * 2.0f;  // 长寿命
            config.brightness = 1.2f;
            
            particlePool.createParticle(config);
        }
    }

    /**
     * @brief 环形爆炸
     * 
     * 特点：
     * - 粒子在水平面上形成圆环
     * - 向上速度分量很小
     * - 模拟环形效果
     */
    void explodeRing(ParticlePool& particlePool) {
        int count = m_config.particleCount;
        
        for (int i = 0; i < count; ++i) {
            ParticleConfig config;
            config.position = m_position;
            config.type = ParticleType::Spark;
            config.hasTrail = m_config.hasTrail;
            config.trailLength = m_config.trailLength;
            config.gravity = m_config.gravity * 0.5f;
            config.airResistance = m_config.airResistance * 0.5f;
            
            // 计算水平角度
            float angle = (i * 2.0f * 3.14159f) / count + g_random.range(-0.05f, 0.05f);
            Vector3 direction;
            direction.x = std::cos(angle);
            direction.y = g_random.range(-0.1f, 0.3f);  // 小的垂直分量
            direction.z = std::sin(angle);
            
            // 添加一些随机性
            direction.x += g_random.range(-0.1f, 0.1f);
            direction.z += g_random.range(-0.1f, 0.1f);
            direction = direction.normalized();
            
            float speedVariation = g_random.range(0.9f, 1.1f);
            config.velocity = direction * m_config.particleSpeed * speedVariation;
            
            float colorT = g_random.nextFloat();
            config.startColor = Color::lerp(m_config.primaryColor, m_config.secondaryColor, colorT);
            config.endColor = config.startColor * 0.25f;
            config.endColor.a = 0.0f;
            
            config.size = m_config.particleSize * g_random.range(0.8f, 1.1f);
            config.lifeTime = m_config.particleLife * 1.2f;
            config.brightness = 1.5f;
            
            particlePool.createParticle(config);
        }
    }

    /**
     * @brief 棕榈型爆炸
     * 
     * 特点：
     * - 粒子向上伸展
     * - 形成棕榈树枝形状
     * - 初始向上速度大
     */
    void explodePalm(ParticlePool& particlePool) {
        int count = static_cast<int>(m_config.particleCount * 0.8f);
        int branches = 5;  // 5个主分支
        
        for (int b = 0; b < branches; ++b) {
            float branchAngle = (b * 2.0f * 3.14159f) / branches;
            
            for (int i = 0; i < count / branches; ++i) {
                ParticleConfig config;
                config.position = m_position;
                config.type = ParticleType::Spark;
                config.hasTrail = true;
                config.trailLength = static_cast<int>(m_config.trailLength * 1.3f);
                config.gravity = m_config.gravity * 0.8f;
                config.airResistance = m_config.airResistance * 0.4f;
                
                // 每个分支的方向
                float horizontalSpread = g_random.range(0.0f, 0.3f);
                float verticalBias = g_random.range(0.6f, 1.0f);
                
                Vector3 direction;
                direction.x = std::cos(branchAngle) * horizontalSpread;
                direction.y = verticalBias;
                direction.z = std::sin(branchAngle) * horizontalSpread;
                direction = direction.normalized();
                
                float speedVariation = g_random.range(0.85f, 1.15f);
                config.velocity = direction * m_config.particleSpeed * 1.2f * speedVariation;
                
                float colorT = g_random.nextFloat();
                config.startColor = Color::lerp(m_config.primaryColor, m_config.secondaryColor, colorT);
                config.endColor = config.startColor * 0.2f;
                config.endColor.a = 0.0f;
                
                config.size = m_config.particleSize * g_random.range(0.7f, 1.0f);
                config.lifeTime = m_config.particleLife * 1.4f;
                config.brightness = 1.6f;
                
                particlePool.createParticle(config);
            }
        }
    }

    /**
     * @brief 双层爆炸
     * 
     * 特点：
     * - 两次爆炸
     * - 先内爆（小范围），后外爆（大范围）
     */
    void explodeDouble(ParticlePool& particlePool) {
        int innerCount = static_cast<int>(m_config.particleCount * 0.4f);
        int outerCount = static_cast<int>(m_config.particleCount * 0.6f);
        
        // 内爆 - 速度较慢，颜色较浅
        for (int i = 0; i < innerCount; ++i) {
            ParticleConfig config;
            config.position = m_position;
            config.type = ParticleType::Spark;
            config.hasTrail = true;
            config.trailLength = m_config.trailLength;
            config.gravity = m_config.gravity;
            config.airResistance = m_config.airResistance;
            
            Vector3 direction = g_random.onUnitSphere();
            float speedVariation = g_random.range(0.5f, 0.8f);  // 较慢
            config.velocity = direction * m_config.particleSpeed * 0.6f * speedVariation;
            
            config.startColor = m_config.secondaryColor;
            config.endColor = config.startColor * 0.3f;
            config.endColor.a = 0.0f;
            
            config.size = m_config.particleSize * 0.8f;
            config.lifeTime = m_config.particleLife * 1.3f;
            config.brightness = 1.3f;
            
            particlePool.createParticle(config);
        }
        
        // 外爆 - 速度较快，颜色较深
        for (int i = 0; i < outerCount; ++i) {
            ParticleConfig config;
            config.position = m_position;
            config.type = ParticleType::Spark;
            config.hasTrail = true;
            config.trailLength = static_cast<int>(m_config.trailLength * 1.2f);
            config.gravity = m_config.gravity * 0.8f;
            config.airResistance = m_config.airResistance * 0.6f;
            
            Vector3 direction = g_random.onUnitSphere();
            float speedVariation = g_random.range(0.9f, 1.3f);  // 较快
            config.velocity = direction * m_config.particleSpeed * 1.3f * speedVariation;
            
            config.startColor = m_config.primaryColor;
            config.endColor = config.startColor * 0.2f;
            config.endColor.a = 0.0f;
            
            config.size = m_config.particleSize * g_random.range(0.9f, 1.2f);
            config.lifeTime = m_config.particleLife * 1.1f;
            config.brightness = 1.7f;
            
            particlePool.createParticle(config);
        }
    }

    /**
     * @brief 闪烁型爆炸
     * 
     * 特点：
     * - 多批次粒子
     * - 每批次生命周期短
     * - 模拟闪烁效果
     */
    void explodeStrobe(ParticlePool& particlePool) {
        int batches = 5;  // 5个闪烁批次
        int perBatch = m_config.particleCount / batches;
        
        for (int batch = 0; batch < batches; ++batch) {
            float batchDelay = batch * 0.05f;  // 批次间隔
            
            // 注意：这里简化处理，一次性创建所有批次
            // 实际闪烁效果通过不同的生命周期和亮度实现
            
            for (int i = 0; i < perBatch; ++i) {
                ParticleConfig config;
                config.position = m_position;
                config.type = ParticleType::Sparkle;
                config.hasTrail = false;  // 闪烁粒子不需要尾迹
                config.gravity = m_config.gravity * 0.3f;
                config.airResistance = m_config.airResistance * 0.8f;
                
                Vector3 direction = g_random.onUnitSphere();
                float speedVariation = g_random.range(0.7f, 1.3f);
                config.velocity = direction * m_config.particleSpeed * speedVariation;
                
                // 高亮度，快速闪烁
                float hue = g_random.range(0.0f, 1.0f);
                config.startColor = Color::fromHSV(hue, 1.0f, 1.0f);
                config.endColor = config.startColor * 0.0f;
                config.endColor.a = 0.0f;
                
                config.size = m_config.particleSize * g_random.range(0.8f, 1.2f);
                config.lifeTime = m_config.particleLife * 0.3f * (1.0f + batch * 0.2f);  // 不同批次不同寿命
                config.brightness = 2.5f;  // 非常亮
                
                particlePool.createParticle(config);
            }
        }
    }

    /**
     * @brief 金色雨爆炸
     * 
     * 特点：
     * - 金色粒子
     * - 受重力影响大
     * - 长尾迹，模拟下雨效果
     */
    void explodeGoldenRain(ParticlePool& particlePool) {
        int count = static_cast<int>(m_config.particleCount * 1.3f);
        
        for (int i = 0; i < count; ++i) {
            ParticleConfig config;
            config.position = m_position;
            config.type = ParticleType::Spark;
            config.hasTrail = true;
            config.trailLength = static_cast<int>(m_config.trailLength * 1.8f);
            config.gravity = m_config.gravity * 2.0f;  // 大重力
            config.airResistance = m_config.airResistance * 0.2f;  // 小阻力
            
            // 初始速度有一定随机性
            Vector3 direction = g_random.onUnitSphere();
            // 稍微偏向下方
            direction.y *= 0.7f;
            direction = direction.normalized();
            
            float speedVariation = g_random.range(0.7f, 1.1f);
            config.velocity = direction * m_config.particleSpeed * 0.8f * speedVariation;
            
            // 金色系
            float goldT = g_random.nextFloat();
            config.startColor = Color::lerp(
                Color(1.0f, 0.9f, 0.5f),
                Color(0.95f, 0.8f, 0.3f),
                goldT
            );
            config.endColor = Color(0.3f, 0.2f, 0.05f, 0.0f);
            
            config.size = m_config.particleSize * g_random.range(0.6f, 0.9f);
            config.lifeTime = m_config.particleLife * 1.8f;  // 长寿命
            config.brightness = 1.3f;
            
            particlePool.createParticle(config);
        }
    }

    /**
     * @brief 爆裂型爆炸
     * 
     * 特点：
     * - 主爆炸后，部分粒子二次分裂
     * - 模拟爆裂声效果
     */
    void explodeCrackle(ParticlePool& particlePool) {
        int mainCount = m_config.particleCount;
        
        for (int i = 0; i < mainCount; ++i) {
            ParticleConfig config;
            config.position = m_position;
            config.type = ParticleType::Spark;
            config.hasTrail = m_config.hasTrail;
            config.trailLength = m_config.trailLength;
            config.gravity = m_config.gravity;
            config.airResistance = m_config.airResistance;
            
            Vector3 direction = g_random.onUnitSphere();
            float speedVariation = g_random.range(0.8f, 1.2f);
            config.velocity = direction * m_config.particleSpeed * speedVariation;
            
            float colorT = g_random.nextFloat();
            config.startColor = Color::lerp(m_config.primaryColor, m_config.secondaryColor, colorT);
            config.endColor = config.startColor * 0.25f;
            config.endColor.a = 0.0f;
            
            config.size = m_config.particleSize * g_random.range(0.8f, 1.1f);
            config.lifeTime = m_config.particleLife;
            config.brightness = 1.5f;
            
            particlePool.createParticle(config);
            
            // 20% 的粒子会分裂
            if (g_random.nextFloat() < 0.2f) {
                // 创建分裂配置（由粒子系统在更新时处理）
                // 这里简化处理，直接创建小的闪烁粒子
                int subParticles = g_random.range(3, 8);
                for (int j = 0; j < subParticles; ++j) {
                    ParticleConfig subConfig;
                    subConfig.position = m_position;
                    subConfig.type = ParticleType::Sparkle;
                    subConfig.hasTrail = false;
                    subConfig.gravity = m_config.gravity * 0.5f;
                    subConfig.airResistance = m_config.airResistance * 1.5f;
                    
                    Vector3 subDir = g_random.onUnitSphere();
                    subConfig.velocity = subDir * m_config.particleSpeed * 0.4f;
                    
                    subConfig.startColor = Color(1.0f, 1.0f, 0.8f);
                    subConfig.endColor = Color(0.5f, 0.3f, 0.0f, 0.0f);
                    subConfig.size = 2.0f;
                    subConfig.lifeTime = 0.3f;
                    subConfig.brightness = 2.0f;
                    
                    particlePool.createParticle(subConfig);
                }
            }
        }
    }

    State m_state;                    // 火箭状态
    Vector3 m_position;               // 当前位置
    Vector3 m_velocity;               // 当前速度
    Vector3 m_acceleration;           // 加速度
    FireworkConfig m_config;          // 配置
    float m_life;                     // 已存活时间
    float m_maxLife;                  // 最大生命周期
};

/**
 * @brief 烟花管理器类
 * 
 * 管理所有活动的烟花火箭，包括：
 * - 创建新烟花
 * - 更新所有烟花
 * - 自动发射烟花
 */
class FireworkManager {
public:
    FireworkManager(size_t maxRockets = 50)
        : m_maxRockets(maxRockets)
    {}

    /**
     * @brief 创建新烟花
     * @param config 烟花配置
     * @return 是否成功创建
     */
    bool createFirework(const FireworkConfig& config) {
        if (m_rockets.size() >= m_maxRockets) {
            return false;
        }
        
        FireworkRocket rocket;
        rocket.init(config);
        m_rockets.push_back(rocket);
        return true;
    }

    /**
     * @brief 创建随机烟花
     * @param launchPos 发射位置
     * @param targetPos 目标位置
     * @return 是否成功创建
     */
    bool createRandomFirework(const Vector3& launchPos, const Vector3& targetPos) {
        FireworkConfig config;
        config.launchPosition = launchPos;
        config.targetPosition = targetPos;
        
        // 随机选择烟花类型
        int typeIndex = g_random.range(0, 9);
        switch (typeIndex) {
            case 0: config.type = FireworkType::Standard; break;
            case 1: config.type = FireworkType::Chrysanthemum; break;
            case 2: config.type = FireworkType::Peony; break;
            case 3: config.type = FireworkType::Willow; break;
            case 4: config.type = FireworkType::Ring; break;
            case 5: config.type = FireworkType::Palm; break;
            case 6: config.type = FireworkType::Double; break;
            case 7: config.type = FireworkType::Strobe; break;
            case 8: config.type = FireworkType::GoldenRain; break;
            case 9: config.type = FireworkType::Crackle; break;
        }
        
        // 随机颜色
        config.primaryColor = g_random.fireworkColor();
        config.secondaryColor = g_random.fireworkColor();
        
        // 根据类型调整参数
        switch (config.type) {
            case FireworkType::Willow:
            case FireworkType::GoldenRain:
                config.particleCount = 150;
                config.particleSpeed = 10.0f;
                config.particleLife = 3.5f;
                break;
            case FireworkType::Strobe:
                config.particleCount = 300;
                config.particleSpeed = 14.0f;
                config.particleLife = 1.5f;
                break;
            case FireworkType::Chrysanthemum:
            case FireworkType::Peony:
                config.particleCount = 250;
                config.particleSpeed = 11.0f;
                config.particleLife = 3.0f;
                break;
            default:
                config.particleCount = 200;
                config.particleSpeed = 12.0f;
                config.particleLife = 2.5f;
        }
        
        return createFirework(config);
    }

    /**
     * @brief 更新所有烟花
     * @param deltaTime 帧时间间隔
     * @param particlePool 粒子池
     */
    void update(float deltaTime, ParticlePool& particlePool) {
        // 更新所有火箭，并移除已完成的
        for (auto it = m_rockets.begin(); it != m_rockets.end();) {
            bool stillActive = it->update(deltaTime, particlePool);
            if (!stillActive && it->getState() == FireworkRocket::State::Done) {
                it = m_rockets.erase(it);
            } else {
                ++it;
            }
        }
    }

    /**
     * @brief 获取所有活跃火箭
     * @return 火箭列表
     */
    const std::vector<FireworkRocket>& getRockets() const {
        return m_rockets;
    }

    /**
     * @brief 获取活跃火箭数量
     * @return 数量
     */
    size_t getActiveCount() const {
        return m_rockets.size();
    }

    /**
     * @brief 清空所有烟花
     */
    void clear() {
        m_rockets.clear();
    }

private:
    size_t m_maxRockets;                    // 最大火箭数量
    std::vector<FireworkRocket> m_rockets;  // 活跃火箭列表
};

#endif // FIREWORK_H
