/**
 * @file main.cpp
 * @brief 3D 实时烟花粒子特效模拟器 - 主程序入口
 * 
 * 这是一个高性能的 3D 烟花粒子特效系统，核心特性：
 * - 现代 OpenGL 实例化渲染，支持数万粒子同时流畅运行
 * - 真实物理模拟（重力、空气阻力、碰撞检测）
 * - 10 种烟花效果（球形、菊花、牡丹、垂柳、环形、棕榈、双层、闪烁、金色雨、爆裂）
 * - 鼠标交互（点击屏幕任意位置触发烟花）
 * - 自动发射系统
 * 
 * 性能优化：
 * - 对象池模式：避免频繁内存分配
 * - 实例化渲染：一次绘制调用渲染所有粒子
 * - 数据批处理：一次性上传所有顶点数据
 * - 状态缓存：避免重复的 OpenGL 状态切换
 * 
 * @author FireworkGL Team
 * @date 2024
 */

#include <iostream>
#include <string>
#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include "Math.h"
#include "Random.h"
#include "Particle.h"
#include "Firework.h"
#include "Renderer.h"

// ==================== 全局变量声明 ====================

/**
 * @brief 全局随机数生成器
 * 
 * 在 Random.h 中声明，在此处定义。
 * 用于所有需要随机数的地方，确保随机性和性能。
 */
Random g_random;

// ==================== 应用配置 ====================

/**
 * @brief 应用程序配置结构体
 * 
 * 包含所有可配置的参数，便于调整和扩展。
 */
struct AppConfig {
    // 窗口配置
    int windowWidth = 1280;
    int windowHeight = 720;
    const char* windowTitle = "FireworkGL - 3D 烟花粒子特效模拟器";
    bool fullscreen = false;
    bool vsync = true;

    // 粒子系统配置
    size_t maxParticles = 20000;       // 最大粒子数量
    size_t maxRockets = 50;             // 最大同时发射的烟花数量

    // 相机配置
    float cameraDistance = 20.0f;       // 相机距离
    float cameraFOV = 60.0f;            // 视场角（度）
    float nearPlane = 0.1f;              // 近裁剪面
    float farPlane = 100.0f;             // 远裁剪面

    // 自动发射配置
    float autoLaunchInterval = 1.5f;    // 自动发射间隔（秒）
    float autoLaunchMinInterval = 0.5f;  // 最小间隔
    float autoLaunchMaxInterval = 3.0f;  // 最大间隔
    bool enableAutoLaunch = true;        // 是否启用自动发射

    // 性能统计
    bool showFPS = true;                 // 是否显示 FPS
};

/**
 * @brief 应用程序状态结构体
 * 
 * 跟踪应用程序的运行时状态。
 */
struct AppState {
    // 时间
    float deltaTime = 0.0f;              // 帧时间间隔
    float lastFrameTime = 0.0f;          // 上一帧时间
    float totalTime = 0.0f;              // 总运行时间

    // 自动发射
    float timeSinceLastLaunch = 0.0f;    // 距离上次发射的时间
    float nextLaunchInterval = 1.5f;     // 下次发射间隔

    // 鼠标
    bool mouseLeftPressed = false;       // 鼠标左键是否按下
    double mouseX = 0.0;                 // 鼠标 X 坐标
    double mouseY = 0.0;                 // 鼠标 Y 坐标

    // 性能
    int frameCount = 0;                   // 帧计数
    float fpsTimer = 0.0f;               // FPS 计时器
    float currentFPS = 60.0f;            // 当前 FPS

    // 窗口大小变化
    bool windowResized = false;           // 窗口是否被调整大小
    int newWidth = 0;                     // 新宽度
    int newHeight = 0;                    // 新高度
};

// ==================== 全局状态 ====================

AppConfig g_config;
AppState g_state;
GLFWwindow* g_window = nullptr;
ParticlePool* g_particlePool = nullptr;
FireworkManager* g_fireworkManager = nullptr;
Renderer* g_renderer = nullptr;

// ==================== 函数前向声明 ====================

void launchFireworkAtMouse();
void launchRandomFirework();
void launchFireworkOfType(FireworkType type);
Vector3 screenToWorld(double screenX, double screenY);

// ==================== GLFW 回调函数 ====================

/**
 * @brief 窗口大小变化回调
 * @param window GLFW 窗口
 * @param width 新宽度
 * @param height 新高度
 */
void framebufferSizeCallback(GLFWwindow* window, int width, int height) {
    g_state.windowResized = true;
    g_state.newWidth = width;
    g_state.newHeight = height;
}

/**
 * @brief 鼠标按钮回调
 * @param window GLFW 窗口
 * @param button 按钮编号
 * @param action 动作（按下/释放）
 * @param mods 修饰键
 */
void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods) {
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        if (action == GLFW_PRESS) {
            g_state.mouseLeftPressed = true;
            // 获取鼠标位置
            glfwGetCursorPos(window, &g_state.mouseX, &g_state.mouseY);
            
            // 触发烟花
            launchFireworkAtMouse();
        } else if (action == GLFW_RELEASE) {
            g_state.mouseLeftPressed = false;
        }
    }
}

/**
 * @brief 光标位置回调
 * @param window GLFW 窗口
 * @param xpos X 坐标
 * @param ypos Y 坐标
 */
void cursorPosCallback(GLFWwindow* window, double xpos, double ypos) {
    g_state.mouseX = xpos;
    g_state.mouseY = ypos;
}

/**
 * @brief 键盘回调
 * @param window GLFW 窗口
 * @param key 按键编号
 * @param scancode 扫描码
 * @param action 动作
 * @param mods 修饰键
 */
void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if (action == GLFW_PRESS) {
        switch (key) {
            case GLFW_KEY_ESCAPE:
                glfwSetWindowShouldClose(window, GLFW_TRUE);
                break;
            case GLFW_KEY_SPACE:
                // 空格键手动发射一个随机烟花
                launchRandomFirework();
                break;
            case GLFW_KEY_A:
                // 切换自动发射
                g_config.enableAutoLaunch = !g_config.enableAutoLaunch;
                std::cout << "自动发射: " << (g_config.enableAutoLaunch ? "开启" : "关闭") << std::endl;
                break;
            case GLFW_KEY_F:
                // 切换 FPS 显示
                g_config.showFPS = !g_config.showFPS;
                break;
            case GLFW_KEY_1:
                // 发射标准烟花
                launchFireworkOfType(FireworkType::Standard);
                break;
            case GLFW_KEY_2:
                launchFireworkOfType(FireworkType::Chrysanthemum);
                break;
            case GLFW_KEY_3:
                launchFireworkOfType(FireworkType::Peony);
                break;
            case GLFW_KEY_4:
                launchFireworkOfType(FireworkType::Willow);
                break;
            case GLFW_KEY_5:
                launchFireworkOfType(FireworkType::Ring);
                break;
        }
    }
}

// ==================== 辅助函数 ====================

/**
 * @brief 初始化 GLFW 和 OpenGL
 * @return 是否成功
 */
bool initGLFW() {
    if (!glfwInit()) {
        std::cerr << "错误：无法初始化 GLFW" << std::endl;
        return false;
    }

    // 配置 GLFW
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    // 创建窗口
    if (g_config.fullscreen) {
        GLFWmonitor* monitor = glfwGetPrimaryMonitor();
        const GLFWvidmode* mode = glfwGetVideoMode(monitor);
        g_config.windowWidth = mode->width;
        g_config.windowHeight = mode->height;
        g_window = glfwCreateWindow(g_config.windowWidth, g_config.windowHeight, 
                                     g_config.windowTitle, monitor, nullptr);
    } else {
        g_window = glfwCreateWindow(g_config.windowWidth, g_config.windowHeight, 
                                     g_config.windowTitle, nullptr, nullptr);
    }

    if (!g_window) {
        std::cerr << "错误：无法创建 GLFW 窗口" << std::endl;
        glfwTerminate();
        return false;
    }

    glfwMakeContextCurrent(g_window);

    // 加载 GLAD
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "错误：无法初始化 GLAD" << std::endl;
        return false;
    }

    // 设置回调
    glfwSetFramebufferSizeCallback(g_window, framebufferSizeCallback);
    glfwSetMouseButtonCallback(g_window, mouseButtonCallback);
    glfwSetCursorPosCallback(g_window, cursorPosCallback);
    glfwSetKeyCallback(g_window, keyCallback);

    // 垂直同步
    if (g_config.vsync) {
        glfwSwapInterval(1);
    } else {
        glfwSwapInterval(0);
    }

    // 输出 OpenGL 信息
    std::cout << "OpenGL 版本: " << glGetString(GL_VERSION) << std::endl;
    std::cout << "渲染器: " << glGetString(GL_RENDERER) << std::endl;
    std::cout << "窗口大小: " << g_config.windowWidth << "x" << g_config.windowHeight << std::endl;

    return true;
}

/**
 * @brief 初始化粒子系统和渲染器
 * @return 是否成功
 */
bool initSystems() {
    // 创建粒子池
    g_particlePool = new ParticlePool(g_config.maxParticles);
    if (!g_particlePool) {
        std::cerr << "错误：无法创建粒子池" << std::endl;
        return false;
    }

    // 创建烟花管理器
    g_fireworkManager = new FireworkManager(g_config.maxRockets);
    if (!g_fireworkManager) {
        std::cerr << "错误：无法创建烟花管理器" << std::endl;
        return false;
    }

    // 创建渲染器
    g_renderer = new Renderer();
    if (!g_renderer) {
        std::cerr << "错误：无法创建渲染器" << std::endl;
        return false;
    }

    if (!g_renderer->init(g_config.windowWidth, g_config.windowHeight)) {
        std::cerr << "错误：无法初始化渲染器" << std::endl;
        return false;
    }

    return true;
}

/**
 * @brief 清理资源
 */
void cleanup() {
    if (g_renderer) {
        g_renderer->cleanup();
        delete g_renderer;
        g_renderer = nullptr;
    }
    if (g_fireworkManager) {
        delete g_fireworkManager;
        g_fireworkManager = nullptr;
    }
    if (g_particlePool) {
        delete g_particlePool;
        g_particlePool = nullptr;
    }
    if (g_window) {
        glfwDestroyWindow(g_window);
        g_window = nullptr;
    }
    glfwTerminate();
}

/**
 * @brief 将屏幕坐标转换为世界坐标
 * @param screenX 屏幕 X 坐标
 * @param screenY 屏幕 Y 坐标
 * @return 世界坐标（在近裁剪面上）
 */
Vector3 screenToWorld(double screenX, double screenY) {
    // 标准化设备坐标
    float ndcX = (2.0f * screenX) / g_config.windowWidth - 1.0f;
    float ndcY = 1.0f - (2.0f * screenY) / g_config.windowHeight;

    // 对于烟花，我们在一个虚拟的 3D 空间中
    // 简单的映射：屏幕中心对应世界原点，X/Y 范围 [-8, 8]
    float worldX = ndcX * 8.0f;
    float worldY = ndcY * 6.0f + 2.0f;  // 稍微偏上
    float worldZ = g_random.range(-5.0f, 5.0f);  // 随机深度

    return Vector3(worldX, worldY, worldZ);
}

/**
 * @brief 在鼠标位置发射烟花
 */
void launchFireworkAtMouse() {
    if (!g_fireworkManager) return;

    Vector3 targetPos = screenToWorld(g_state.mouseX, g_state.mouseY);
    
    // 发射位置从屏幕下方随机位置
    Vector3 launchPos(
        g_random.range(-6.0f, 6.0f),
        -8.0f,
        g_random.range(-3.0f, 3.0f)
    );

    g_fireworkManager->createRandomFirework(launchPos, targetPos);
}

/**
 * @brief 发射随机烟花
 */
void launchRandomFirework() {
    if (!g_fireworkManager) return;

    // 随机目标位置
    Vector3 targetPos(
        g_random.range(-6.0f, 6.0f),
        g_random.range(2.0f, 8.0f),
        g_random.range(-5.0f, 5.0f)
    );

    // 随机发射位置
    Vector3 launchPos(
        g_random.range(-6.0f, 6.0f),
        -8.0f,
        g_random.range(-3.0f, 3.0f)
    );

    g_fireworkManager->createRandomFirework(launchPos, targetPos);
}

/**
 * @brief 发射指定类型的烟花
 * @param type 烟花类型
 */
void launchFireworkOfType(FireworkType type) {
    if (!g_fireworkManager) return;

    FireworkConfig config;
    config.type = type;
    
    // 随机目标位置
    config.targetPosition = Vector3(
        g_random.range(-4.0f, 4.0f),
        g_random.range(3.0f, 7.0f),
        g_random.range(-3.0f, 3.0f)
    );

    // 发射位置
    config.launchPosition = Vector3(
        g_random.range(-4.0f, 4.0f),
        -8.0f,
        g_random.range(-2.0f, 2.0f)
    );

    // 随机颜色
    config.primaryColor = g_random.fireworkColor();
    config.secondaryColor = g_random.fireworkColor();

    g_fireworkManager->createFirework(config);
}

/**
 * @brief 更新自动发射逻辑
 */
void updateAutoLaunch() {
    if (!g_config.enableAutoLaunch) return;

    g_state.timeSinceLastLaunch += g_state.deltaTime;

    if (g_state.timeSinceLastLaunch >= g_state.nextLaunchInterval) {
        launchRandomFirework();
        
        // 偶尔发射多个
        if (g_random.nextFloat() < 0.3f) {
            launchRandomFirework();
            if (g_random.nextFloat() < 0.5f) {
                launchRandomFirework();
            }
        }

        g_state.timeSinceLastLaunch = 0.0f;
        g_state.nextLaunchInterval = g_random.range(
            g_config.autoLaunchMinInterval,
            g_config.autoLaunchMaxInterval
        );
    }
}

/**
 * @brief 更新 FPS 计数
 */
void updateFPS() {
    g_state.frameCount++;
    g_state.fpsTimer += g_state.deltaTime;

    if (g_state.fpsTimer >= 1.0f) {
        g_state.currentFPS = static_cast<float>(g_state.frameCount) / g_state.fpsTimer;
        g_state.frameCount = 0;
        g_state.fpsTimer = 0.0f;

        if (g_config.showFPS) {
            std::string title = std::string(g_config.windowTitle) + 
                               " | FPS: " + std::to_string(static_cast<int>(g_state.currentFPS)) +
                               " | 粒子: " + std::to_string(g_particlePool->getActiveCount());
            glfwSetWindowTitle(g_window, title.c_str());
        }
    }
}

/**
 * @brief 计算视图矩阵
 * @return 视图矩阵
 */
Matrix4 calculateViewMatrix() {
    // 简单的相机：固定位置，看向原点
    Vector3 eye(0.0f, 2.0f, g_config.cameraDistance);
    Vector3 target(0.0f, 0.0f, 0.0f);
    Vector3 up(0.0f, 1.0f, 0.0f);

    return Matrix4::lookAt(eye, target, up);
}

/**
 * @brief 计算投影矩阵
 * @return 投影矩阵
 */
Matrix4 calculateProjectionMatrix() {
    float aspect = static_cast<float>(g_config.windowWidth) / g_config.windowHeight;
    float fovRad = g_config.cameraFOV * 3.14159f / 180.0f;

    return Matrix4::perspective(fovRad, aspect, g_config.nearPlane, g_config.farPlane);
}

// ==================== 主程序 ====================

int main(int argc, char* argv[]) {
    std::cout << "========================================" << std::endl;
    std::cout << "  FireworkGL - 3D 烟花粒子特效模拟器" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;
    std::cout << "控制说明：" << std::endl;
    std::cout << "  - 鼠标左键点击：在点击位置发射烟花" << std::endl;
    std::cout << "  - 空格键：发射随机烟花" << std::endl;
    std::cout << "  - A 键：切换自动发射" << std::endl;
    std::cout << "  - 1-5 键：发射不同类型烟花" << std::endl;
    std::cout << "  - ESC 键：退出程序" << std::endl;
    std::cout << std::endl;

    // 初始化 GLFW
    if (!initGLFW()) {
        cleanup();
        return -1;
    }

    // 初始化粒子系统和渲染器
    if (!initSystems()) {
        cleanup();
        return -1;
    }

    // 初始化时间
    g_state.lastFrameTime = static_cast<float>(glfwGetTime());

    // 主循环
    while (!glfwWindowShouldClose(g_window)) {
        // 计算帧时间
        float currentTime = static_cast<float>(glfwGetTime());
        g_state.deltaTime = currentTime - g_state.lastFrameTime;
        g_state.lastFrameTime = currentTime;
        g_state.totalTime += g_state.deltaTime;

        // 限制最大帧时间（防止调试暂停时的异常）
        if (g_state.deltaTime > 0.1f) {
            g_state.deltaTime = 0.1f;
        }

        // 处理窗口大小变化
        if (g_state.windowResized) {
            g_config.windowWidth = g_state.newWidth;
            g_config.windowHeight = g_state.newHeight;
            g_renderer->setViewport(g_config.windowWidth, g_config.windowHeight);
            g_state.windowResized = false;
        }

        // 更新自动发射
        updateAutoLaunch();

        // 更新烟花管理器
        g_fireworkManager->update(g_state.deltaTime, *g_particlePool);

        // 更新粒子系统
        g_particlePool->update(g_state.deltaTime);

        // 更新 FPS
        updateFPS();

        // 计算相机矩阵
        Matrix4 viewMatrix = calculateViewMatrix();
        Matrix4 projMatrix = calculateProjectionMatrix();

        // 渲染
        g_renderer->clear(Color(0.02f, 0.02f, 0.05f, 1.0f));

        // 获取活跃粒子
        std::vector<Particle*> activeParticles = g_particlePool->getActiveParticles();

        // 先渲染尾迹（在粒子后面）
        g_renderer->renderTrails(activeParticles, viewMatrix, projMatrix);

        // 再渲染粒子
        g_renderer->renderParticles(activeParticles, viewMatrix, projMatrix);

        // 渲染火箭
        const std::vector<FireworkRocket>& rockets = g_fireworkManager->getRockets();
        g_renderer->renderRockets(rockets, viewMatrix, projMatrix);

        // 交换缓冲区
        glfwSwapBuffers(g_window);

        // 处理事件
        glfwPollEvents();
    }

    std::cout << std::endl;
    std::cout << "程序退出，运行时间: " << g_state.totalTime << " 秒" << std::endl;

    // 清理
    cleanup();

    return 0;
}
