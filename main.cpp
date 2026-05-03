/**
 * @file main.cpp
 * @brief 3D 实时烟花粒子特效模拟器 - 主程序入口
 * 
 * 这是一个高性能的 3D 烟花粒子特效系统，核心特性：
 * - 现代 OpenGL 实例化渲染，支持数万粒子同时流畅运行
 * - 真实物理模拟（重力、空气阻力）
 * - 10 种烟花效果
 * - 鼠标交互（点击屏幕任意位置触发烟花）
 * - 自动发射系统
 * 
 * @author FireworkGL Team
 * @date 2024
 */

// Windows 头文件 - 用于控制台编码设置
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#endif

#include <iostream>
#include <string>
#include <sstream>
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
 */
Random g_random;

// ==================== 应用配置 ====================

struct AppConfig {
    // 窗口配置
    int windowWidth = 1280;
    int windowHeight = 720;
    const char* windowTitle = "FireworkGL - 3D Firework Particle Simulator";
    bool fullscreen = false;
    bool vsync = true;

    // 粒子系统配置
    size_t maxParticles = 15000;       // 减少粒子数，提高稳定性
    size_t maxRockets = 30;

    // 相机配置
    float cameraDistance = 25.0f;
    float cameraFOV = 60.0f;
    float nearPlane = 0.1f;
    float farPlane = 100.0f;

    // 自动发射配置
    float autoLaunchInterval = 2.0f;
    float autoLaunchMinInterval = 1.0f;
    float autoLaunchMaxInterval = 4.0f;
    bool enableAutoLaunch = true;

    // 性能统计
    bool showFPS = true;
};

struct AppState {
    float deltaTime = 0.0f;
    float lastFrameTime = 0.0f;
    float totalTime = 0.0f;

    float timeSinceLastLaunch = 0.0f;
    float nextLaunchInterval = 2.0f;

    bool mouseLeftPressed = false;
    double mouseX = 0.0;
    double mouseY = 0.0;

    int frameCount = 0;
    float fpsTimer = 0.0f;
    float currentFPS = 60.0f;

    bool windowResized = false;
    int newWidth = 0;
    int newHeight = 0;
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

// ==================== 错误日志工具函数 ====================

/**
 * @brief 打印错误信息到控制台
 * @param errorType 错误类型
 * @param message 错误消息
 */
void printError(const char* errorType, const std::string& message) {
    std::cerr << "[ERROR] [" << errorType << "] " << message << std::endl;
}

/**
 * @brief 打印信息到控制台
 * @param message 信息消息
 */
void printInfo(const std::string& message) {
    std::cout << "[INFO] " << message << std::endl;
}

/**
 * @brief 打印警告到控制台
 * @param message 警告消息
 */
void printWarning(const std::string& message) {
    std::cerr << "[WARNING] " << message << std::endl;
}

// ==================== GLFW 错误回调 ====================

/**
 * @brief GLFW 错误回调函数
 * @param errorCode 错误代码
 * @param description 错误描述
 */
void glfwErrorCallback(int errorCode, const char* description) {
    std::ostringstream oss;
    oss << "GLFW Error Code: " << errorCode << " - " << description;
    printError("GLFW", oss.str());
}

// ==================== OpenGL 调试回调（如果可用）====================

#ifdef DEBUG
/**
 * @brief OpenGL 调试消息回调
 */
void APIENTRY glDebugCallback(GLenum source, GLenum type, GLuint id, 
                               GLenum severity, GLsizei length, 
                               const GLchar* message, const void* userParam) {
    // 忽略一些不重要的通知
    if (severity == GL_DEBUG_SEVERITY_NOTIFICATION) {
        return;
    }

    std::ostringstream oss;
    oss << "OpenGL Debug Message: " << message;
    
    if (type == GL_DEBUG_TYPE_ERROR) {
        printError("OpenGL", oss.str());
    } else if (type == GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR) {
        printWarning(oss.str());
    } else {
        printInfo(oss.str());
    }
}
#endif

// ==================== 控制台编码设置 ====================

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif

/**
 * @brief 设置 Windows 控制台编码为 UTF-8
 * @return 是否成功
 */
bool setupConsoleEncoding() {
#ifdef _WIN32
    // 设置控制台输出编码为 UTF-8
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    
    // 尝试启用虚拟终端处理（用于颜色等）
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut != INVALID_HANDLE_VALUE) {
        DWORD dwMode = 0;
        if (GetConsoleMode(hOut, &dwMode)) {
            dwMode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
            SetConsoleMode(hOut, dwMode);
        }
    }
    
    std::cout << "[INFO] Console encoding set to UTF-8 (Windows)" << std::endl;
    return true;
#else
    // 非 Windows 系统通常默认 UTF-8
    std::cout << "[INFO] Console encoding: system default (assuming UTF-8)" << std::endl;
    return true;
#endif
}

// ==================== GLFW 回调函数 ====================

void framebufferSizeCallback(GLFWwindow* window, int width, int height) {
    g_state.windowResized = true;
    g_state.newWidth = width;
    g_state.newHeight = height;
    
    std::ostringstream oss;
    oss << "Window resized to: " << width << "x" << height;
    printInfo(oss.str());
}

void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods) {
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        if (action == GLFW_PRESS) {
            g_state.mouseLeftPressed = true;
            glfwGetCursorPos(window, &g_state.mouseX, &g_state.mouseY);
            launchFireworkAtMouse();
        } else if (action == GLFW_RELEASE) {
            g_state.mouseLeftPressed = false;
        }
    }
}

void cursorPosCallback(GLFWwindow* window, double xpos, double ypos) {
    g_state.mouseX = xpos;
    g_state.mouseY = ypos;
}

void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if (action == GLFW_PRESS) {
        switch (key) {
            case GLFW_KEY_ESCAPE:
                printInfo("Escape key pressed - exiting...");
                glfwSetWindowShouldClose(window, GLFW_TRUE);
                break;
            case GLFW_KEY_SPACE:
                printInfo("Space key pressed - launching random firework");
                launchRandomFirework();
                break;
            case GLFW_KEY_A: {
                g_config.enableAutoLaunch = !g_config.enableAutoLaunch;
                std::ostringstream oss;
                oss << "Auto-launch: " << (g_config.enableAutoLaunch ? "ENABLED" : "DISABLED");
                printInfo(oss.str());
                break;
            }
            case GLFW_KEY_1:
                printInfo("Key 1 pressed - launching Standard firework");
                launchFireworkOfType(FireworkType::Standard);
                break;
            case GLFW_KEY_2:
                printInfo("Key 2 pressed - launching Chrysanthemum firework");
                launchFireworkOfType(FireworkType::Chrysanthemum);
                break;
            case GLFW_KEY_3:
                printInfo("Key 3 pressed - launching Peony firework");
                launchFireworkOfType(FireworkType::Peony);
                break;
            case GLFW_KEY_4:
                printInfo("Key 4 pressed - launching Willow firework");
                launchFireworkOfType(FireworkType::Willow);
                break;
            case GLFW_KEY_5:
                printInfo("Key 5 pressed - launching Ring firework");
                launchFireworkOfType(FireworkType::Ring);
                break;
        }
    }
}

// ==================== 辅助函数 ====================

/**
 * @brief 初始化 GLFW
 * @return 是否成功
 */
bool initGLFW() {
    printInfo("Initializing GLFW...");

    // 设置错误回调
    glfwSetErrorCallback(glfwErrorCallback);

    if (!glfwInit()) {
        printError("GLFW", "Failed to initialize GLFW");
        return false;
    }

    printInfo("GLFW initialized successfully");

    // 配置 GLFW 窗口属性
    printInfo("Configuring GLFW window hints...");
    
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    printInfo("Apple Silicon compatibility enabled");
#endif

#ifdef DEBUG
    // 调试模式：请求调试上下文
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GL_TRUE);
    printInfo("Debug context requested");
#endif

    // 创建窗口
    printInfo("Creating GLFW window...");

    if (g_config.fullscreen) {
        GLFWmonitor* monitor = glfwGetPrimaryMonitor();
        if (!monitor) {
            printWarning("Could not get primary monitor - falling back to windowed mode");
        } else {
            const GLFWvidmode* mode = glfwGetVideoMode(monitor);
            g_config.windowWidth = mode->width;
            g_config.windowHeight = mode->height;
            g_window = glfwCreateWindow(g_config.windowWidth, g_config.windowHeight, 
                                         g_config.windowTitle, monitor, nullptr);
        }
    } else {
        g_window = glfwCreateWindow(g_config.windowWidth, g_config.windowHeight, 
                                     g_config.windowTitle, nullptr, nullptr);
    }

    if (!g_window) {
        printError("GLFW", "Failed to create GLFW window");
        printError("GLFW", "Possible causes:");
        printError("GLFW", "  1. OpenGL 3.3 not supported by your GPU");
        printError("GLFW", "  2. Outdated graphics drivers");
        printError("GLFW", "  3. No GPU available (running in virtual machine?)");
        glfwTerminate();
        return false;
    }

    std::ostringstream oss;
    oss << "Window created: " << g_config.windowWidth << "x" << g_config.windowHeight;
    printInfo(oss.str());

    // 使上下文当前
    printInfo("Making OpenGL context current...");
    glfwMakeContextCurrent(g_window);

    // 加载 GLAD
    printInfo("Loading GLAD OpenGL function pointers...");
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        printError("GLAD", "Failed to initialize GLAD");
        printError("GLAD", "Could not load OpenGL function pointers");
        glfwDestroyWindow(g_window);
        glfwTerminate();
        return false;
    }
    printInfo("GLAD loaded successfully");

    // 检查 OpenGL 版本
    printInfo("Checking OpenGL version...");
    const GLubyte* version = glGetString(GL_VERSION);
    const GLubyte* renderer = glGetString(GL_RENDERER);
    const GLubyte* vendor = glGetString(GL_VENDOR);
    const GLubyte* glslVersion = glGetString(GL_SHADING_LANGUAGE_VERSION);

    if (version) {
        std::ostringstream voss;
        voss << "OpenGL Version: " << version;
        printInfo(voss.str());
    }
    if (renderer) {
        std::ostringstream ross;
        ross << "OpenGL Renderer: " << renderer;
        printInfo(ross.str());
    }
    if (vendor) {
        std::ostringstream voss;
        voss << "OpenGL Vendor: " << vendor;
        printInfo(voss.str());
    }
    if (glslVersion) {
        std::ostringstream gloss;
        gloss << "GLSL Version: " << glslVersion;
        printInfo(gloss.str());
    }

    // 检查 OpenGL 3.3 支持
    int majorVersion, minorVersion;
    glGetIntegerv(GL_MAJOR_VERSION, &majorVersion);
    glGetIntegerv(GL_MINOR_VERSION, &minorVersion);
    
    if (majorVersion < 3 || (majorVersion == 3 && minorVersion < 3)) {
        std::ostringstream evoss;
        evoss << "OpenGL 3.3 required, but only " << majorVersion << "." << minorVersion << " available";
        printError("OpenGL", evoss.str());
        return false;
    }

#ifdef DEBUG
    // 启用 OpenGL 调试输出（如果可用）
    GLint flags;
    glGetIntegerv(GL_CONTEXT_FLAGS, &flags);
    if (flags & GL_CONTEXT_FLAG_DEBUG_BIT) {
        printInfo("Enabling OpenGL debug output...");
        glEnable(GL_DEBUG_OUTPUT);
        glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
        glDebugMessageCallback(glDebugCallback, nullptr);
        glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DONT_CARE, 0, nullptr, GL_TRUE);
    } else {
        printWarning("Debug context not available - skipping debug output");
    }
#endif

    // 设置回调
    glfwSetFramebufferSizeCallback(g_window, framebufferSizeCallback);
    glfwSetMouseButtonCallback(g_window, mouseButtonCallback);
    glfwSetCursorPosCallback(g_window, cursorPosCallback);
    glfwSetKeyCallback(g_window, keyCallback);

    // 垂直同步
    if (g_config.vsync) {
        glfwSwapInterval(1);
        printInfo("VSync: ENABLED");
    } else {
        glfwSwapInterval(0);
        printInfo("VSync: DISABLED");
    }

    // 设置初始视口
    glViewport(0, 0, g_config.windowWidth, g_config.windowHeight);

    printInfo("GLFW initialization complete!");
    return true;
}

/**
 * @brief 初始化粒子系统和渲染器
 * @return 是否成功
 */
bool initSystems() {
    printInfo("Initializing particle systems...");

    // 创建粒子池
    std::ostringstream poss;
    poss << "Creating particle pool with " << g_config.maxParticles << " particles...";
    printInfo(poss.str());
    
    g_particlePool = new (std::nothrow) ParticlePool(g_config.maxParticles);
    if (!g_particlePool) {
        printError("Memory", "Failed to allocate particle pool");
        return false;
    }
    printInfo("Particle pool created successfully");

    // 创建烟花管理器
    std::ostringstream foss;
    foss << "Creating firework manager with " << g_config.maxRockets << " max rockets...";
    printInfo(foss.str());
    
    g_fireworkManager = new (std::nothrow) FireworkManager(g_config.maxRockets);
    if (!g_fireworkManager) {
        printError("Memory", "Failed to allocate firework manager");
        delete g_particlePool;
        g_particlePool = nullptr;
        return false;
    }
    printInfo("Firework manager created successfully");

    // 创建渲染器
    printInfo("Creating renderer...");
    g_renderer = new (std::nothrow) Renderer();
    if (!g_renderer) {
        printError("Memory", "Failed to allocate renderer");
        delete g_fireworkManager;
        delete g_particlePool;
        g_fireworkManager = nullptr;
        g_particlePool = nullptr;
        return false;
    }

    // 初始化渲染器
    printInfo("Initializing renderer...");
    if (!g_renderer->init(g_config.windowWidth, g_config.windowHeight)) {
        printError("Renderer", "Failed to initialize renderer");
        printError("Renderer", "Possible causes:");
        printError("Renderer", "  1. Shader compilation failed");
        printError("Renderer", "  2. VAO/VBO creation failed");
        delete g_renderer;
        delete g_fireworkManager;
        delete g_particlePool;
        g_renderer = nullptr;
        g_fireworkManager = nullptr;
        g_particlePool = nullptr;
        return false;
    }
    printInfo("Renderer initialized successfully");

    printInfo("All systems initialized!");
    return true;
}

/**
 * @brief 清理所有资源
 */
void cleanup() {
    printInfo("Cleaning up resources...");

    if (g_renderer) {
        printInfo("Cleaning up renderer...");
        g_renderer->cleanup();
        delete g_renderer;
        g_renderer = nullptr;
        printInfo("Renderer cleaned up");
    }
    
    if (g_fireworkManager) {
        printInfo("Cleaning up firework manager...");
        delete g_fireworkManager;
        g_fireworkManager = nullptr;
        printInfo("Firework manager cleaned up");
    }
    
    if (g_particlePool) {
        printInfo("Cleaning up particle pool...");
        delete g_particlePool;
        g_particlePool = nullptr;
        printInfo("Particle pool cleaned up");
    }
    
    if (g_window) {
        printInfo("Destroying GLFW window...");
        glfwDestroyWindow(g_window);
        g_window = nullptr;
        printInfo("Window destroyed");
    }
    
    printInfo("Terminating GLFW...");
    glfwTerminate();
    
    printInfo("Cleanup complete!");
}

Vector3 screenToWorld(double screenX, double screenY) {
    float ndcX = (2.0f * static_cast<float>(screenX)) / g_config.windowWidth - 1.0f;
    float ndcY = 1.0f - (2.0f * static_cast<float>(screenY)) / g_config.windowHeight;

    float worldX = ndcX * 8.0f;
    float worldY = ndcY * 6.0f + 2.0f;
    float worldZ = g_random.range(-4.0f, 4.0f);

    return Vector3(worldX, worldY, worldZ);
}

void launchFireworkAtMouse() {
    if (!g_fireworkManager) return;

    Vector3 targetPos = screenToWorld(g_state.mouseX, g_state.mouseY);
    
    std::ostringstream oss;
    oss << "Launching firework at screen position (" << g_state.mouseX << ", " << g_state.mouseY << ")";
    printInfo(oss.str());
    
    Vector3 launchPos(
        g_random.range(-5.0f, 5.0f),
        -7.0f,
        g_random.range(-2.0f, 2.0f)
    );

    g_fireworkManager->createRandomFirework(launchPos, targetPos);
}

void launchRandomFirework() {
    if (!g_fireworkManager) return;

    Vector3 targetPos(
        g_random.range(-5.0f, 5.0f),
        g_random.range(2.0f, 7.0f),
        g_random.range(-4.0f, 4.0f)
    );

    Vector3 launchPos(
        g_random.range(-5.0f, 5.0f),
        -7.0f,
        g_random.range(-2.0f, 2.0f)
    );

    g_fireworkManager->createRandomFirework(launchPos, targetPos);
}

void launchFireworkOfType(FireworkType type) {
    if (!g_fireworkManager) return;

    FireworkConfig config;
    config.type = type;
    
    config.targetPosition = Vector3(
        g_random.range(-3.0f, 3.0f),
        g_random.range(3.0f, 6.0f),
        g_random.range(-2.0f, 2.0f)
    );

    config.launchPosition = Vector3(
        g_random.range(-3.0f, 3.0f),
        -7.0f,
        g_random.range(-1.0f, 1.0f)
    );

    config.primaryColor = g_random.fireworkColor();
    config.secondaryColor = g_random.fireworkColor();

    g_fireworkManager->createFirework(config);
}

void updateAutoLaunch() {
    if (!g_config.enableAutoLaunch) return;

    g_state.timeSinceLastLaunch += g_state.deltaTime;

    if (g_state.timeSinceLastLaunch >= g_state.nextLaunchInterval) {
        launchRandomFirework();
        
        // 偶尔发射多个
        if (g_random.nextFloat() < 0.25f) {
            launchRandomFirework();
            if (g_random.nextFloat() < 0.4f) {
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

void updateFPS() {
    g_state.frameCount++;
    g_state.fpsTimer += g_state.deltaTime;

    if (g_state.fpsTimer >= 1.0f) {
        g_state.currentFPS = static_cast<float>(g_state.frameCount) / g_state.fpsTimer;
        g_state.frameCount = 0;
        g_state.fpsTimer = 0.0f;

        if (g_config.showFPS && g_window) {
            std::ostringstream oss;
            oss << g_config.windowTitle << " | FPS: " << static_cast<int>(g_state.currentFPS);
            if (g_particlePool) {
                oss << " | Particles: " << g_particlePool->getActiveCount();
            }
            glfwSetWindowTitle(g_window, oss.str().c_str());
        }
    }
}

Matrix4 calculateViewMatrix() {
    Vector3 eye(0.0f, 1.0f, g_config.cameraDistance);
    Vector3 target(0.0f, 0.0f, 0.0f);
    Vector3 up(0.0f, 1.0f, 0.0f);

    return Matrix4::lookAt(eye, target, up);
}

Matrix4 calculateProjectionMatrix() {
    float aspect = static_cast<float>(g_config.windowWidth) / g_config.windowHeight;
    float fovRad = g_config.cameraFOV * 3.1415926535f / 180.0f;

    return Matrix4::perspective(fovRad, aspect, g_config.nearPlane, g_config.farPlane);
}

// ==================== 主程序 ====================

int main(int argc, char* argv[]) {
    // 设置控制台编码（必须首先执行）
    if (!setupConsoleEncoding()) {
        // 即使失败也要继续，只是可能有乱码
        std::cerr << "[WARNING] Failed to set console encoding" << std::endl;
    }

    // 打印欢迎信息
    std::cout << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "  FireworkGL - 3D Firework Simulator" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;
    std::cout << "Controls:" << std::endl;
    std::cout << "  - Left Click: Launch firework at cursor" << std::endl;
    std::cout << "  - Space: Launch random firework" << std::endl;
    std::cout << "  - A: Toggle auto-launch" << std::endl;
    std::cout << "  - 1-5: Launch specific firework types" << std::endl;
    std::cout << "  - ESC: Exit program" << std::endl;
    std::cout << std::endl;

    // 初始化 GLFW
    if (!initGLFW()) {
        printError("Initialization", "GLFW initialization failed");
        std::cout << "Press Enter to exit...";
        std::cin.ignore();
        return -1;
    }

    // 初始化粒子系统和渲染器
    if (!initSystems()) {
        printError("Initialization", "Systems initialization failed");
        cleanup();
        std::cout << "Press Enter to exit...";
        std::cin.ignore();
        return -1;
    }

    // 初始化时间
    g_state.lastFrameTime = static_cast<float>(glfwGetTime());

    printInfo("Starting main loop...");
    std::cout << std::endl;

    // 主循环
    try {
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
                if (g_renderer) {
                    g_renderer->setViewport(g_config.windowWidth, g_config.windowHeight);
                }
                g_state.windowResized = false;
            }

            // 更新自动发射
            updateAutoLaunch();

            // 更新烟花管理器
            if (g_fireworkManager && g_particlePool) {
                g_fireworkManager->update(g_state.deltaTime, *g_particlePool);
            }

            // 更新粒子系统
            if (g_particlePool) {
                g_particlePool->update(g_state.deltaTime);
            }

            // 更新 FPS
            updateFPS();

            // 计算相机矩阵
            Matrix4 viewMatrix = calculateViewMatrix();
            Matrix4 projMatrix = calculateProjectionMatrix();

            // 渲染
            if (g_renderer) {
                g_renderer->clear(Color(0.03f, 0.03f, 0.08f, 1.0f));

                std::vector<Particle*> activeParticles;
                if (g_particlePool) {
                    activeParticles = g_particlePool->getActiveParticles();
                }

                // 先渲染尾迹
                g_renderer->renderTrails(activeParticles, viewMatrix, projMatrix);

                // 再渲染粒子
                g_renderer->renderParticles(activeParticles, viewMatrix, projMatrix);

                // 渲染火箭
                if (g_fireworkManager) {
                    const std::vector<FireworkRocket>& rockets = g_fireworkManager->getRockets();
                    g_renderer->renderRockets(rockets, viewMatrix, projMatrix);
                }
            }

            // 检查 OpenGL 错误
#ifdef DEBUG
            GLenum glError = glGetError();
            if (glError != GL_NO_ERROR) {
                std::ostringstream oss;
                oss << "OpenGL error: 0x" << std::hex << glError;
                printError("OpenGL", oss.str());
            }
#endif

            // 交换缓冲区
            glfwSwapBuffers(g_window);

            // 处理事件
            glfwPollEvents();
        }
    } catch (const std::exception& e) {
        std::ostringstream oss;
        oss << "Exception caught in main loop: " << e.what();
        printError("Exception", oss.str());
        cleanup();
        return -1;
    } catch (...) {
        printError("Exception", "Unknown exception caught in main loop");
        cleanup();
        return -1;
    }

    std::cout << std::endl;
    std::ostringstream toss;
    toss << "Program exiting. Total runtime: " << g_state.totalTime << " seconds";
    printInfo(toss.str());

    // 清理
    cleanup();

    return 0;
}
