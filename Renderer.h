#ifndef RENDERER_H
#define RENDERER_H

#include <string>
#include <vector>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include "Math.h"
#include "Particle.h"

class FireworkRocket;

/**
 * @brief 着色器类
 * 
 * 封装 OpenGL 着色器程序的创建、编译、链接和使用。
 * 支持顶点着色器和片段着色器。
 */
class Shader {
public:
    /**
     * @brief 构造函数
     */
    Shader() : m_program(0) {}

    /**
     * @brief 析构函数，释放着色器程序
     */
    ~Shader() {
        if (m_program != 0) {
            glDeleteProgram(m_program);
        }
    }

    /**
     * @brief 从源代码字符串创建着色器程序
     * @param vertexSource 顶点着色器源码
     * @param fragmentSource 片段着色器源码
     * @return 是否成功
     */
    bool createFromString(const std::string& vertexSource, const std::string& fragmentSource) {
        GLuint vertexShader = compileShader(GL_VERTEX_SHADER, vertexSource);
        if (vertexShader == 0) {
            return false;
        }

        GLuint fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentSource);
        if (fragmentShader == 0) {
            glDeleteShader(vertexShader);
            return false;
        }

        m_program = glCreateProgram();
        glAttachShader(m_program, vertexShader);
        glAttachShader(m_program, fragmentShader);
        glLinkProgram(m_program);

        // 检查链接错误
        GLint success;
        glGetProgramiv(m_program, GL_LINK_STATUS, &success);
        if (!success) {
            GLchar infoLog[512];
            glGetProgramInfoLog(m_program, 512, nullptr, infoLog);
            glDeleteShader(vertexShader);
            glDeleteShader(fragmentShader);
            glDeleteProgram(m_program);
            m_program = 0;
            return false;
        }

        glDeleteShader(vertexShader);
        glDeleteShader(fragmentShader);
        return true;
    }

    /**
     * @brief 使用着色器程序
     */
    void use() const {
        glUseProgram(m_program);
    }

    /**
     * @brief 获取 uniform 变量位置
     * @param name 变量名
     * @return 位置
     */
    GLint getUniformLocation(const char* name) const {
        return glGetUniformLocation(m_program, name);
    }

    /**
     * @brief 设置 Matrix4 类型的 uniform
     * @param name 变量名
     * @param mat 矩阵
     */
    void setMatrix4(const char* name, const Matrix4& mat) const {
        GLint loc = getUniformLocation(name);
        if (loc != -1) {
            glUniformMatrix4fv(loc, 1, GL_FALSE, mat.m);
        }
    }

    /**
     * @brief 设置 Vector3 类型的 uniform
     * @param name 变量名
     * @param vec 向量
     */
    void setVector3(const char* name, const Vector3& vec) const {
        GLint loc = getUniformLocation(name);
        if (loc != -1) {
            glUniform3f(loc, vec.x, vec.y, vec.z);
        }
    }

    /**
     * @brief 设置 Color 类型的 uniform
     * @param name 变量名
     * @param color 颜色
     */
    void setColor(const char* name, const Color& color) const {
        GLint loc = getUniformLocation(name);
        if (loc != -1) {
            glUniform4f(loc, color.r, color.g, color.b, color.a);
        }
    }

    /**
     * @brief 设置 float 类型的 uniform
     * @param name 变量名
     * @param value 值
     */
    void setFloat(const char* name, float value) const {
        GLint loc = getUniformLocation(name);
        if (loc != -1) {
            glUniform1f(loc, value);
        }
    }

    /**
     * @brief 设置 int 类型的 uniform
     * @param name 变量名
     * @param value 值
     */
    void setInt(const char* name, int value) const {
        GLint loc = getUniformLocation(name);
        if (loc != -1) {
            glUniform1i(loc, value);
        }
    }

    /**
     * @brief 获取着色器程序 ID
     * @return 程序 ID
     */
    GLuint getID() const { return m_program; }

    /**
     * @brief 检查着色器是否有效
     * @return 是否有效
     */
    bool isValid() const { return m_program != 0; }

private:
    /**
     * @brief 编译单个着色器
     * @param type 着色器类型
     * @param source 源码
     * @return 着色器 ID，失败返回 0
     */
    GLuint compileShader(GLenum type, const std::string& source) {
        GLuint shader = glCreateShader(type);
        const char* src = source.c_str();
        glShaderSource(shader, 1, &src, nullptr);
        glCompileShader(shader);

        GLint success;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
        if (!success) {
            glDeleteShader(shader);
            return 0;
        }

        return shader;
    }

    GLuint m_program;  // 着色器程序 ID
};

/**
 * @brief 粒子实例化数据
 * 
 * 用于实例化渲染的每个粒子的属性。
 * 这些数据会被上传到 GPU，作为实例化属性。
 */
struct ParticleInstanceData {
    Vector3 position;      // 粒子位置
    Color color;           // 粒子颜色
    float size;            // 粒子大小
    float brightness;      // 亮度（用于发光）
};

/**
 * @brief 尾迹线段数据
 * 
 * 用于渲染粒子尾迹的线段。
 */
struct TrailSegmentData {
    Vector3 startPos;      // 起点
    Vector3 endPos;        // 终点
    Color startColor;      // 起点颜色
    Color endColor;        // 终点颜色
};

/**
 * @brief 渲染器类
 * 
 * 高性能粒子渲染系统，使用：
 * - 实例化渲染（Instanced Rendering）：一次绘制多个粒子
 * - VAO/VBO：高效顶点数据管理
 * - 混合模式：实现发光和透明效果
 * - 点精灵：用点渲染圆形粒子
 * 
 * 性能优化策略：
 * 1. 实例化渲染：减少绘制调用次数
 * 2. 数据批处理：一次性上传所有实例数据
 * 3. 状态缓存：避免重复的 OpenGL 状态切换
 * 4. 深度测试禁用：粒子不需要精确的深度排序
 */
class Renderer {
public:
    Renderer()
        : m_particleVAO(0), m_particleVBO(0), m_particleInstanceVBO(0)
        , m_trailVAO(0), m_trailVBO(0)
        , m_maxInstances(20000)
        , m_screenWidth(800), m_screenHeight(600)
    {}

    ~Renderer() {
        cleanup();
    }

    /**
     * @brief 初始化渲染器
     * @param width 屏幕宽度
     * @param height 屏幕高度
     * @return 是否成功
     */
    bool init(int width, int height) {
        m_screenWidth = width;
        m_screenHeight = height;

        // 设置 OpenGL 状态
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);  // 加法混合，实现发光效果
        glEnable(GL_PROGRAM_POINT_SIZE);     // 允许在着色器中设置点大小
        glDisable(GL_DEPTH_TEST);            // 粒子不需要深度测试
        glEnable(GL_TEXTURE_2D);

        // 创建着色器
        if (!createShaders()) {
            return false;
        }

        // 创建粒子渲染的 VAO/VBO
        if (!createParticleBuffers()) {
            return false;
        }

        // 创建尾迹渲染的 VAO/VBO
        if (!createTrailBuffers()) {
            return false;
        }

        return true;
    }

    /**
     * @brief 设置视口大小
     * @param width 宽度
     * @param height 高度
     */
    void setViewport(int width, int height) {
        m_screenWidth = width;
        m_screenHeight = height;
        glViewport(0, 0, width, height);
    }

    /**
     * @brief 清除屏幕
     * @param color 清除颜色
     */
    void clear(const Color& color = Color(0.02f, 0.02f, 0.05f, 1.0f)) {
        glClearColor(color.r, color.g, color.b, color.a);
        glClear(GL_COLOR_BUFFER_BIT);
    }

    /**
     * @brief 渲染粒子
     * @param particles 粒子列表
     * @param viewMatrix 视图矩阵
     * @param projMatrix 投影矩阵
     */
    void renderParticles(const std::vector<Particle*>& particles, 
                          const Matrix4& viewMatrix, 
                          const Matrix4& projMatrix) {
        if (particles.empty()) return;

        // 准备实例数据
        std::vector<ParticleInstanceData> instanceData;
        instanceData.reserve(particles.size());

        for (const Particle* particle : particles) {
            if (!particle->isAlive) continue;

            ParticleInstanceData data;
            data.position = particle->position;
            data.color = particle->currentColor;
            data.size = particle->size;
            data.brightness = particle->brightness;
            instanceData.push_back(data);
        }

        if (instanceData.empty()) return;

        // 使用粒子着色器
        m_particleShader.use();
        m_particleShader.setMatrix4("viewMatrix", viewMatrix);
        m_particleShader.setMatrix4("projMatrix", projMatrix);
        m_particleShader.setInt("screenWidth", m_screenWidth);
        m_particleShader.setInt("screenHeight", m_screenHeight);

        // 绑定 VAO
        glBindVertexArray(m_particleVAO);

        // 更新实例数据
        glBindBuffer(GL_ARRAY_BUFFER, m_particleInstanceVBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, 
                        instanceData.size() * sizeof(ParticleInstanceData), 
                        instanceData.data());

        // 实例化绘制
        glDrawArraysInstanced(GL_POINTS, 0, 1, static_cast<GLsizei>(instanceData.size()));

        glBindVertexArray(0);
    }

    /**
     * @brief 渲染尾迹
     * @param particles 粒子列表
     * @param viewMatrix 视图矩阵
     * @param projMatrix 投影矩阵
     */
    void renderTrails(const std::vector<Particle*>& particles,
                       const Matrix4& viewMatrix,
                       const Matrix4& projMatrix) {
        std::vector<TrailSegmentData> segments;
        segments.reserve(particles.size() * 10);  // 预估

        for (const Particle* particle : particles) {
            if (!particle->isAlive || !particle->hasTrail) continue;
            if (particle->trail.size() < 2) continue;

            // 为尾迹创建线段
            for (size_t i = 0; i < particle->trail.size() - 1; ++i) {
                TrailSegmentData seg;
                seg.startPos = particle->trail[i].position;
                seg.endPos = particle->trail[i + 1].position;

                // 计算颜色（随尾迹点衰减）
                float startRatio = particle->trail[i].lifeRatio;
                float endRatio = particle->trail[i + 1].lifeRatio;

                seg.startColor = particle->currentColor;
                seg.startColor.a *= startRatio * 0.6f;

                seg.endColor = particle->currentColor;
                seg.endColor.a *= endRatio * 0.6f;

                segments.push_back(seg);
            }
        }

        if (segments.empty()) return;

        // 使用尾迹着色器
        m_trailShader.use();
        m_trailShader.setMatrix4("viewMatrix", viewMatrix);
        m_trailShader.setMatrix4("projMatrix", projMatrix);

        // 准备顶点数据（每个线段 2 个顶点）
        std::vector<float> vertices;
        vertices.reserve(segments.size() * 14);  // 每个顶点: pos(3) + color(4) = 7, 每线段 2 顶点

        for (const auto& seg : segments) {
            // 起点
            vertices.push_back(seg.startPos.x);
            vertices.push_back(seg.startPos.y);
            vertices.push_back(seg.startPos.z);
            vertices.push_back(seg.startColor.r);
            vertices.push_back(seg.startColor.g);
            vertices.push_back(seg.startColor.b);
            vertices.push_back(seg.startColor.a);

            // 终点
            vertices.push_back(seg.endPos.x);
            vertices.push_back(seg.endPos.y);
            vertices.push_back(seg.endPos.z);
            vertices.push_back(seg.endColor.r);
            vertices.push_back(seg.endColor.g);
            vertices.push_back(seg.endColor.b);
            vertices.push_back(seg.endColor.a);
        }

        // 绑定 VAO
        glBindVertexArray(m_trailVAO);

        // 更新顶点数据
        glBindBuffer(GL_ARRAY_BUFFER, m_trailVBO);
        // 如果数据量超过缓冲区大小，重新分配
        if (vertices.size() * sizeof(float) > m_trailBufferSize) {
            m_trailBufferSize = vertices.size() * sizeof(float) * 2;  // 预留空间
            glBufferData(GL_ARRAY_BUFFER, m_trailBufferSize, vertices.data(), GL_DYNAMIC_DRAW);
        } else {
            glBufferSubData(GL_ARRAY_BUFFER, 0, vertices.size() * sizeof(float), vertices.data());
        }

        // 绘制线段
        glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(segments.size() * 2));

        glBindVertexArray(0);
    }

    /**
     * @brief 渲染火箭
     * @param rockets 火箭列表
     * @param viewMatrix 视图矩阵
     * @param projMatrix 投影矩阵
     */
    void renderRockets(const std::vector<FireworkRocket>& rockets,
                        const Matrix4& viewMatrix,
                        const Matrix4& projMatrix) {
        if (rockets.empty()) return;

        // 准备实例数据
        std::vector<ParticleInstanceData> instanceData;
        instanceData.reserve(rockets.size());

        for (const auto& rocket : rockets) {
            if (rocket.getState() != FireworkRocket::State::Launched) continue;

            ParticleInstanceData data;
            data.position = rocket.getPosition();
            data.color = Color(1.0f, 0.9f, 0.5f, 1.0f);
            data.size = 10.0f;
            data.brightness = 2.0f;
            instanceData.push_back(data);
        }

        if (instanceData.empty()) return;

        // 复用粒子着色器
        m_particleShader.use();
        m_particleShader.setMatrix4("viewMatrix", viewMatrix);
        m_particleShader.setMatrix4("projMatrix", projMatrix);
        m_particleShader.setInt("screenWidth", m_screenWidth);
        m_particleShader.setInt("screenHeight", m_screenHeight);

        glBindVertexArray(m_particleVAO);
        glBindBuffer(GL_ARRAY_BUFFER, m_particleInstanceVBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, 
                        instanceData.size() * sizeof(ParticleInstanceData), 
                        instanceData.data());
        glDrawArraysInstanced(GL_POINTS, 0, 1, static_cast<GLsizei>(instanceData.size()));
        glBindVertexArray(0);
    }

    /**
     * @brief 清理资源
     */
    void cleanup() {
        if (m_particleVAO != 0) {
            glDeleteVertexArrays(1, &m_particleVAO);
            m_particleVAO = 0;
        }
        if (m_particleVBO != 0) {
            glDeleteBuffers(1, &m_particleVBO);
            m_particleVBO = 0;
        }
        if (m_particleInstanceVBO != 0) {
            glDeleteBuffers(1, &m_particleInstanceVBO);
            m_particleInstanceVBO = 0;
        }
        if (m_trailVAO != 0) {
            glDeleteVertexArrays(1, &m_trailVAO);
            m_trailVAO = 0;
        }
        if (m_trailVBO != 0) {
            glDeleteBuffers(1, &m_trailVBO);
            m_trailVBO = 0;
        }
    }

private:
    /**
     * @brief 创建着色器
     * @return 是否成功
     */
    bool createShaders() {
        // 粒子着色器 - 顶点着色器源码
        const char* particleVS = R"(
            #version 330 core
            
            layout(location = 0) in vec3 aPosition;
            layout(location = 1) in vec3 aInstancePos;
            layout(location = 2) in vec4 aInstanceColor;
            layout(location = 3) in float aInstanceSize;
            layout(location = 4) in float aInstanceBrightness;
            
            uniform mat4 viewMatrix;
            uniform mat4 projMatrix;
            uniform int screenWidth;
            uniform int screenHeight;
            
            out vec4 vColor;
            out float vBrightness;
            out vec2 vCenter;
            
            void main() {
                vec4 worldPos = vec4(aInstancePos, 1.0);
                vec4 viewPos = viewMatrix * worldPos;
                vec4 clipPos = projMatrix * viewPos;
                
                gl_Position = clipPos;
                
                // 计算点大小（基于距离衰减）
                float dist = -viewPos.z;
                float pointSize = aInstanceSize * 100.0 / max(dist, 0.1);
                gl_PointSize = clamp(pointSize, 1.0, 100.0);
                
                // 传递颜色，应用亮度
                vColor = aInstanceColor;
                vColor.rgb *= aInstanceBrightness;
                vBrightness = aInstanceBrightness;
            }
        )";

        // 粒子着色器 - 片段着色器源码
        const char* particleFS = R"(
            #version 330 core
            
            in vec4 vColor;
            in float vBrightness;
            
            out vec4 fragColor;
            
            void main() {
                // 计算到中心的距离，创建圆形粒子
                vec2 coord = gl_PointCoord * 2.0 - 1.0;
                float dist = dot(coord, coord);
                
                if (dist > 1.0) {
                    discard;  // 丢弃圆形外的像素
                }
                
                // 计算平滑边缘
                float alpha = 1.0 - smoothstep(0.8, 1.0, dist);
                
                // 中心更亮（发光效果）
                float centerGlow = 1.0 - smoothstep(0.0, 0.5, dist);
                vec3 finalColor = vColor.rgb * (1.0 + centerGlow * vBrightness);
                
                fragColor = vec4(finalColor, vColor.a * alpha);
            }
        )";

        // 尾迹着色器 - 顶点着色器源码
        const char* trailVS = R"(
            #version 330 core
            
            layout(location = 0) in vec3 aPosition;
            layout(location = 1) in vec4 aColor;
            
            uniform mat4 viewMatrix;
            uniform mat4 projMatrix;
            
            out vec4 vColor;
            
            void main() {
                vec4 worldPos = vec4(aPosition, 1.0);
                gl_Position = projMatrix * viewMatrix * worldPos;
                vColor = aColor;
            }
        )";

        // 尾迹着色器 - 片段着色器源码
        const char* trailFS = R"(
            #version 330 core
            
            in vec4 vColor;
            
            out vec4 fragColor;
            
            void main() {
                fragColor = vColor;
            }
        )";

        if (!m_particleShader.createFromString(particleVS, particleFS)) {
            return false;
        }

        if (!m_trailShader.createFromString(trailVS, trailFS)) {
            return false;
        }

        return true;
    }

    /**
     * @brief 创建粒子渲染的缓冲区
     * @return 是否成功
     */
    bool createParticleBuffers() {
        // 创建 VAO
        glGenVertexArrays(1, &m_particleVAO);
        glBindVertexArray(m_particleVAO);

        // 创建基础顶点 VBO（单个点，用于实例化渲染）
        float point[] = { 0.0f, 0.0f, 0.0f };
        glGenBuffers(1, &m_particleVBO);
        glBindBuffer(GL_ARRAY_BUFFER, m_particleVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(point), point, GL_STATIC_DRAW);

        // 位置属性
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);

        // 创建实例化属性 VBO
        glGenBuffers(1, &m_particleInstanceVBO);
        glBindBuffer(GL_ARRAY_BUFFER, m_particleInstanceVBO);
        glBufferData(GL_ARRAY_BUFFER, 
                     m_maxInstances * sizeof(ParticleInstanceData), 
                     nullptr, 
                     GL_DYNAMIC_DRAW);

        // 实例位置属性
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ParticleInstanceData), 
                              (void*)offsetof(ParticleInstanceData, position));
        glEnableVertexAttribArray(1);
        glVertexAttribDivisor(1, 1);  // 每个实例更新一次

        // 实例颜色属性
        glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(ParticleInstanceData), 
                              (void*)offsetof(ParticleInstanceData, color));
        glEnableVertexAttribArray(2);
        glVertexAttribDivisor(2, 1);

        // 实例大小属性
        glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(ParticleInstanceData), 
                              (void*)offsetof(ParticleInstanceData, size));
        glEnableVertexAttribArray(3);
        glVertexAttribDivisor(3, 1);

        // 实例亮度属性
        glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(ParticleInstanceData), 
                              (void*)offsetof(ParticleInstanceData, brightness));
        glEnableVertexAttribArray(4);
        glVertexAttribDivisor(4, 1);

        glBindVertexArray(0);
        return true;
    }

    /**
     * @brief 创建尾迹渲染的缓冲区
     * @return 是否成功
     */
    bool createTrailBuffers() {
        glGenVertexArrays(1, &m_trailVAO);
        glBindVertexArray(m_trailVAO);

        glGenBuffers(1, &m_trailVBO);
        glBindBuffer(GL_ARRAY_BUFFER, m_trailVBO);
        
        // 初始分配 10000 个线段的空间（每个线段 2 顶点，每顶点 7 floats）
        m_trailBufferSize = 10000 * 2 * 7 * sizeof(float);
        glBufferData(GL_ARRAY_BUFFER, m_trailBufferSize, nullptr, GL_DYNAMIC_DRAW);

        // 位置属性
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 7 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);

        // 颜色属性
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 7 * sizeof(float), 
                              (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);

        glBindVertexArray(0);
        return true;
    }

    Shader m_particleShader;    // 粒子着色器
    Shader m_trailShader;       // 尾迹着色器

    GLuint m_particleVAO;       // 粒子 VAO
    GLuint m_particleVBO;       // 粒子顶点 VBO（单个点）
    GLuint m_particleInstanceVBO; // 粒子实例化数据 VBO

    GLuint m_trailVAO;          // 尾迹 VAO
    GLuint m_trailVBO;          // 尾迹顶点 VBO
    size_t m_trailBufferSize;   // 尾迹缓冲区大小

    size_t m_maxInstances;      // 最大实例数量
    int m_screenWidth;          // 屏幕宽度
    int m_screenHeight;         // 屏幕高度
};

#endif // RENDERER_H
