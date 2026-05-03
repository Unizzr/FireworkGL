/**
 * @file main.cpp
 * @brief 3D 实时烟花粒子特效模拟器 - 主程序入口
 * 
 * 安全版本：增强错误检查和日志输出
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
#include <stdexcept>
#include <glad/glad.h>
#include <GLFW/glfw3.h>

// 为可能未定义的 OpenGL 调试枚举提供默认值
#ifndef GL_DEBUG_OUTPUT
#define GL_DEBUG_OUTPUT 0x92E0
#endif

#ifndef GL_DEBUG_OUTPUT_SYNCHRONOUS
#define GL_DEBUG_OUTPUT_SYNCHRONOUS 0x8242
#endif

#ifndef GL_DEBUG_SEVERITY_NOTIFICATION
#define GL_DEBUG_SEVERITY_NOTIFICATION 0x826B
#endif

#ifndef GL_DEBUG_SEVERITY_HIGH
#define GL_DEBUG_SEVERITY_HIGH 0x9146
#endif

#ifndef GL_DEBUG_SEVERITY_MEDIUM
#define GL_DEBUG_SEVERITY_MEDIUM 0x9147
#endif

#ifndef GL_DEBUG_SEVERITY_LOW
#define GL_DEBUG_SEVERITY_LOW 0x9148
#endif

#ifndef GL_CONTEXT_FLAG_DEBUG_BIT
#define GL_CONTEXT_FLAG_DEBUG_BIT 0x00000002
#endif

#ifndef GL_DONT_CARE
#define GL_DONT_CARE 0x1100
#endif

// OpenGL 调试输出函数指针类型
typedef void (APIENTRY *GLDEBUGPROC)(GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei length, const GLchar* message, const void* userParam);
typedef void (APIENTRY *PFNGLDEBUGMESSAGECALLBACKPROC)(GLDEBUGPROC callback, const void* userParam);
typedef void (APIENTRY *PFNGLDEBUGMESSAGECONTROLPROC)(GLenum source, GLenum type, GLenum severity, GLsizei count, const GLuint* ids, GLboolean enabled);
typedef void (APIENTRY *PFNGLENABLEPROC)(GLenum cap);

// 全局函数指针
static PFNGLDEBUGMESSAGECALLBACKPROC glDebugMessageCallback_ptr = nullptr;
static PFNGLDEBUGMESSAGECONTROLPROC glDebugMessageControl_ptr = nullptr;

#include "Math.h"
#include "Random.h"
#include "Particle.h"
#include "Firework.h"
#include "Renderer.h"

// ==================== 全局变量声明 ====================

Random g_random;

// ==================== 应用配置 ====================

struct AppConfig {
    int windowWidth = 1280;
    int windowHeight = 720;
    const char* windowTitle = "FireworkGL - 3D Firework Particle Simulator";
    bool fullscreen = false;
    bool vsync = true;

    size_t maxParticles = 3000;  // 进一步减少粒子数
    size_t maxRockets = 5;

    float cameraDistance = 25.0f;
    float cameraFOV = 60.0f;
    float nearPlane = 0.1f;
    float farPlane = 100.0f;

    float autoLaunchInterval = 5.0f;
    float autoLaunchMinInterval = 4.0f;
    float autoLaunchMaxInterval = 8.0f;
    bool enableAutoLaunch = false;  // 禁用自动发射，简化测试

    bool showFPS = true;
    bool enableDebugLogging = true;
    int logIntervalFrames = 50;  // 更频繁的日志输出
};

struct AppState {
    float deltaTime = 0.0f;
    float lastFrameTime = 0.0f;
    float totalTime = 0.0f;

    float timeSinceLastLaunch = 0.0f;
    float nextLaunchInterval = 2.5f;

    bool mouseLeftPressed = false;
    double mouseX = 0.0;
    double mouseY = 0.0;

    int frameCount = 0;
    int totalFrameCount = 0;
    float fpsTimer = 0.0f;
    float currentFPS = 60.0f;

    bool windowResized = false;
    int newWidth = 0;
    int newHeight = 0;

    bool isRunning = false;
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
void APIENTRY glDebugOutput(GLenum source, GLenum type, GLuint id, GLenum severity, 
                             GLsizei length, const GLchar* message, const void* userParam);

// ==================== 日志工具函数 ====================

void logInfo(const std::string& message) {
    std::cout << "[INFO] " << message << std::endl;
}

void logWarning(const std::string& message) {
    std::cerr << "[WARNING] " << message << std::endl;
}

void logError(const std::string& message) {
    std::cerr << "[ERROR] " << message << std::endl;
}

void logFrameInfo(const std::string& stage) {
    if (g_config.enableDebugLogging) {
        std::ostringstream oss;
        oss << "[Frame " << g_state.totalFrameCount << "] " << stage;
        logInfo(oss.str());
    }
}

// ==================== OpenGL 调试回调 ====================

void APIENTRY glDebugOutput(GLenum source, GLenum type, GLuint id, GLenum severity, 
                             GLsizei length, const GLchar* message, const void* userParam) {
    // 忽略不重要的通知
    if (severity == GL_DEBUG_SEVERITY_NOTIFICATION) {
        return;
    }

    std::ostringstream oss;
    oss << "OpenGL Debug - ";
    
    switch (severity) {
        case GL_DEBUG_SEVERITY_HIGH:
            oss << "[HIGH] ";
            break;
        case GL_DEBUG_SEVERITY_MEDIUM:
            oss << "[MEDIUM] ";
            break;
        case GL_DEBUG_SEVERITY_LOW:
            oss << "[LOW] ";
            break;
        default:
            oss << "[UNKNOWN] ";
    }

    oss << message;

    if (severity == GL_DEBUG_SEVERITY_HIGH) {
        logError(oss.str());
    } else if (severity == GL_DEBUG_SEVERITY_MEDIUM) {
        logWarning(oss.str());
    } else {
        logInfo(oss.str());
    }
}

// ==================== GLFW 错误回调 ====================

void glfwErrorCallback(int errorCode, const char* description) {
    std::ostringstream oss;
    oss << "GLFW Error Code: " << errorCode << " - " << description;
    logError(oss.str());
}

// ==================== 控制台编码设置 ====================

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif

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
    
    logInfo("Console encoding set to UTF-8 (Windows)");
    return true;
#else
    logInfo("Console encoding: system default (assuming UTF-8)");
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
    logInfo(oss.str());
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
                logInfo("Escape key pressed - exiting...");
                glfwSetWindowShouldClose(window, GLFW_TRUE);
                break;
            case GLFW_KEY_SPACE:
                logInfo("Space key pressed - launching random firework");
                launchRandomFirework();
                break;
            case GLFW_KEY_A: {
                g_config.enableAutoLaunch = !g_config.enableAutoLaunch;
                std::ostringstream oss;
                oss << "Auto-launch: " << (g_config.enableAutoLaunch ? "ENABLED" : "DISABLED");
                logInfo(oss.str());
                break;
            }
            case GLFW_KEY_1:
                logInfo("Key 1 pressed - launching Standard firework");
                launchFireworkOfType(FireworkType::Standard);
                break;
            case GLFW_KEY_2:
                logInfo("Key 2 pressed - launching Chrysanthemum firework");
                launchFireworkOfType(FireworkType::Chrysanthemum);
                break;
            case GLFW_KEY_3:
                logInfo("Key 3 pressed - launching Peony firework");
                launchFireworkOfType(FireworkType::Peony);
                break;
            case GLFW_KEY_4:
                logInfo("Key 4 pressed - launching Willow firework");
                launchFireworkOfType(FireworkType::Willow);
                break;
            case GLFW_KEY_5:
                logInfo("Key 5 pressed - launching Ring firework");
                launchFireworkOfType(FireworkType::Ring);
                break;
        }
    }
}

// ==================== 辅助函数 ====================

bool checkOpenGLError(const std::string& context) {
    GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        std::ostringstream oss;
        oss << "OpenGL error at " << context << ": ";
        
        switch (err) {
            case GL_INVALID_ENUM: oss << "GL_INVALID_ENUM"; break;
            case GL_INVALID_VALUE: oss << "GL_INVALID_VALUE"; break;
            case GL_INVALID_OPERATION: oss << "GL_INVALID_OPERATION"; break;
            case GL_OUT_OF_MEMORY: oss << "GL_OUT_OF_MEMORY"; break;
            case GL_INVALID_FRAMEBUFFER_OPERATION: oss << "GL_INVALID_FRAMEBUFFER_OPERATION"; break;
            default: oss << "0x" << std::hex << err;
        }
        
        logError(oss.str());
        return true;
    }
    return false;
}

bool initGLFW() {
    logInfo("Initializing GLFW...");

    glfwSetErrorCallback(glfwErrorCallback);

    if (!glfwInit()) {
        logError("Failed to initialize GLFW");
        return false;
    }

    logInfo("GLFW initialized successfully");

    logInfo("Configuring GLFW window hints...");
    
    // 请求 OpenGL 3.3 Core Profile
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    
    // 请求调试上下文（用于调试输出）
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GL_TRUE);

#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    logInfo("Apple Silicon compatibility enabled");
#endif

    logInfo("Creating GLFW window...");

    if (g_config.fullscreen) {
        GLFWmonitor* monitor = glfwGetPrimaryMonitor();
        if (!monitor) {
            logWarning("Could not get primary monitor - falling back to windowed mode");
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
        logError("Failed to create GLFW window");
        logError("Possible causes:");
        logError("  1. OpenGL 3.3 not supported by your GPU");
        logError("  2. Outdated graphics drivers");
        logError("  3. No GPU available (running in virtual machine?)");
        glfwTerminate();
        return false;
    }

    std::ostringstream oss;
    oss << "Window created: " << g_config.windowWidth << "x" << g_config.windowHeight;
    logInfo(oss.str());

    logInfo("Making OpenGL context current...");
    glfwMakeContextCurrent(g_window);

    logInfo("Loading GLAD OpenGL function pointers...");
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        logError("Failed to initialize GLAD");
        logError("Could not load OpenGL function pointers");
        glfwDestroyWindow(g_window);
        glfwTerminate();
        return false;
    }
    logInfo("GLAD loaded successfully");

    // 动态加载 OpenGL 调试输出函数
    glDebugMessageCallback_ptr = (PFNGLDEBUGMESSAGECALLBACKPROC)glfwGetProcAddress("glDebugMessageCallback");
    glDebugMessageControl_ptr = (PFNGLDEBUGMESSAGECONTROLPROC)glfwGetProcAddress("glDebugMessageControl");

    // 启用 OpenGL 调试输出
    logInfo("Enabling OpenGL debug output...");
    GLint flags = 0;
    glGetIntegerv(GL_CONTEXT_FLAGS, &flags);
    
    if (glDebugMessageCallback_ptr && glDebugMessageControl_ptr && (flags & GL_CONTEXT_FLAG_DEBUG_BIT)) {
        // 获取 glEnable 函数指针（用于调试输出）
        PFNGLENABLEPROC glEnable_ptr = (PFNGLENABLEPROC)glfwGetProcAddress("glEnable");
        if (glEnable_ptr) {
            glEnable_ptr(GL_DEBUG_OUTPUT);
            glEnable_ptr(GL_DEBUG_OUTPUT_SYNCHRONOUS);
        }
        glDebugMessageCallback_ptr(glDebugOutput, nullptr);
        glDebugMessageControl_ptr(GL_DONT_CARE, GL_DONT_CARE, GL_DONT_CARE, 0, nullptr, GL_TRUE);
        logInfo("OpenGL debug output enabled");
    } else {
        logWarning("Debug context or functions not available - skipping debug output");
    }

    logInfo("Checking OpenGL version...");
    const GLubyte* version = glGetString(GL_VERSION);
    const GLubyte* renderer = glGetString(GL_RENDERER);
    const GLubyte* vendor = glGetString(GL_VENDOR);
    const GLubyte* glslVersion = glGetString(GL_SHADING_LANGUAGE_VERSION);

    if (version) {
        std::ostringstream voss;
        voss << "OpenGL Version: " << version;
        logInfo(voss.str());
    }
    if (renderer) {
        std::ostringstream ross;
        ross << "OpenGL Renderer: " << renderer;
        logInfo(ross.str());
    }
    if (vendor) {
        std::ostringstream voss;
        voss << "OpenGL Vendor: " << vendor;
        logInfo(voss.str());
    }
    if (glslVersion) {
        std::ostringstream gloss;
        gloss << "GLSL Version: " << glslVersion;
        logInfo(gloss.str());
    }

    // 检查 OpenGL 3.3 支持
    int majorVersion, minorVersion;
    glGetIntegerv(GL_MAJOR_VERSION, &majorVersion);
    glGetIntegerv(GL_MINOR_VERSION, &minorVersion);
    
    if (majorVersion < 3 || (majorVersion == 3 && minorVersion < 3)) {
        std::ostringstream evoss;
        evoss << "OpenGL 3.3 required, but only " << majorVersion << "." << minorVersion << " available";
        logError(evoss.str());
        return false;
    }

    checkOpenGLError("after version check");

    // 设置回调
    glfwSetFramebufferSizeCallback(g_window, framebufferSizeCallback);
    glfwSetMouseButtonCallback(g_window, mouseButtonCallback);
    glfwSetCursorPosCallback(g_window, cursorPosCallback);
    glfwSetKeyCallback(g_window, keyCallback);

    // 垂直同步
    if (g_config.vsync) {
        glfwSwapInterval(1);
        logInfo("VSync: ENABLED");
    } else {
        glfwSwapInterval(0);
        logInfo("VSync: DISABLED");
    }

    // 设置初始视口
    glViewport(0, 0, g_config.windowWidth, g_config.windowHeight);

    checkOpenGLError("after viewport setup");

    logInfo("GLFW initialization complete!");
    return true;
}

bool initSystems() {
    logInfo("Initializing particle systems...");

    // 创建粒子池
    std::ostringstream poss;
    poss << "Creating particle pool with " << g_config.maxParticles << " particles...";
    logInfo(poss.str());
    
    g_particlePool = new (std::nothrow) ParticlePool(g_config.maxParticles);
    if (!g_particlePool) {
        logError("Failed to allocate particle pool");
        return false;
    }
    logInfo("Particle pool created successfully");

    // 创建烟花管理器
    std::ostringstream foss;
    foss << "Creating firework manager with " << g_config.maxRockets << " max rockets...";
    logInfo(foss.str());
    
    g_fireworkManager = new (std::nothrow) FireworkManager(g_config.maxRockets);
    if (!g_fireworkManager) {
        logError("Failed to allocate firework manager");
        delete g_particlePool;
        g_particlePool = nullptr;
        return false;
    }
    logInfo("Firework manager created successfully");

    // 创建渲染器
    logInfo("Creating renderer...");
    g_renderer = new (std::nothrow) Renderer();
    if (!g_renderer) {
        logError("Failed to allocate renderer");
        delete g_fireworkManager;
        delete g_particlePool;
        g_fireworkManager = nullptr;
        g_particlePool = nullptr;
        return false;
    }

    // 初始化渲染器
    logInfo("Initializing renderer...");
    if (!g_renderer->init(g_config.windowWidth, g_config.windowHeight)) {
        logError("Failed to initialize renderer");
        logError("Possible causes:");
        logError("  1. Shader compilation failed");
        logError("  2. VAO/VBO creation failed");
        delete g_renderer;
        delete g_fireworkManager;
        delete g_particlePool;
        g_renderer = nullptr;
        g_fireworkManager = nullptr;
        g_particlePool = nullptr;
        return false;
    }
    logInfo("Renderer initialized successfully");

    checkOpenGLError("after renderer init");

    logInfo("All systems initialized!");
    return true;
}

void cleanup() {
    logInfo("Cleaning up resources...");

    if (g_renderer) {
        logInfo("Cleaning up renderer...");
        g_renderer->cleanup();
        delete g_renderer;
        g_renderer = nullptr;
        logInfo("Renderer cleaned up");
    }
    
    if (g_fireworkManager) {
        logInfo("Cleaning up firework manager...");
        delete g_fireworkManager;
        g_fireworkManager = nullptr;
        logInfo("Firework manager cleaned up");
    }
    
    if (g_particlePool) {
        logInfo("Cleaning up particle pool...");
        delete g_particlePool;
        g_particlePool = nullptr;
        logInfo("Particle pool cleaned up");
    }
    
    if (g_window) {
        logInfo("Destroying GLFW window...");
        glfwDestroyWindow(g_window);
        g_window = nullptr;
        logInfo("Window destroyed");
    }
    
    logInfo("Terminating GLFW...");
    glfwTerminate();
    
    logInfo("Cleanup complete!");
}

Vector3 screenToWorld(double screenX, double screenY) {
    if (g_config.windowWidth <= 0 || g_config.windowHeight <= 0) {
        return Vector3(0.0f, 0.0f, 0.0f);
    }
    
    float ndcX = (2.0f * static_cast<float>(screenX)) / g_config.windowWidth - 1.0f;
    float ndcY = 1.0f - (2.0f * static_cast<float>(screenY)) / g_config.windowHeight;

    float worldX = ndcX * 8.0f;
    float worldY = ndcY * 6.0f + 2.0f;
    float worldZ = g_random.range(-3.0f, 3.0f);

    return Vector3(worldX, worldY, worldZ);
}

void launchFireworkAtMouse() {
    if (!g_fireworkManager) {
        logWarning("Firework manager is null - cannot launch firework");
        return;
    }

    Vector3 targetPos = screenToWorld(g_state.mouseX, g_state.mouseY);
    
    std::ostringstream oss;
    oss << "Launching firework at screen position (" << g_state.mouseX << ", " << g_state.mouseY << ")";
    logInfo(oss.str());
    
    Vector3 launchPos(
        g_random.range(-5.0f, 5.0f),
        -7.0f,
        g_random.range(-2.0f, 2.0f)
    );

    g_fireworkManager->createRandomFirework(launchPos, targetPos);
}

void launchRandomFirework() {
    if (!g_fireworkManager) {
        logWarning("Firework manager is null - cannot launch firework");
        return;
    }

    Vector3 targetPos(
        g_random.range(-5.0f, 5.0f),
        g_random.range(2.0f, 7.0f),
        g_random.range(-3.0f, 3.0f)
    );

    Vector3 launchPos(
        g_random.range(-5.0f, 5.0f),
        -7.0f,
        g_random.range(-2.0f, 2.0f)
    );

    g_fireworkManager->createRandomFirework(launchPos, targetPos);
}

void launchFireworkOfType(FireworkType type) {
    if (!g_fireworkManager) {
        logWarning("Firework manager is null - cannot launch firework");
        return;
    }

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
        if (g_random.nextFloat() < 0.2f) {
            launchRandomFirework();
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
    g_state.totalFrameCount++;
    g_state.fpsTimer += g_state.deltaTime;

    // 每 100 帧输出一次状态
    if (g_state.totalFrameCount % g_config.logIntervalFrames == 0) {
        std::ostringstream oss;
        oss << "Frame " << g_state.totalFrameCount 
            << " - Active particles: " << (g_particlePool ? g_particlePool->getActiveCount() : 0)
            << ", Active rockets: " << (g_fireworkManager ? g_fireworkManager->getActiveCount() : 0);
        logInfo(oss.str());
    }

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
    if (g_config.windowWidth <= 0) {
        g_config.windowWidth = 1;
    }
    if (g_config.windowHeight <= 0) {
        g_config.windowHeight = 1;
    }
    
    float aspect = static_cast<float>(g_config.windowWidth) / g_config.windowHeight;
    float fovRad = g_config.cameraFOV * 3.1415926535f / 180.0f;

    return Matrix4::perspective(fovRad, aspect, g_config.nearPlane, g_config.farPlane);
}

// ==================== 主程序 ====================

int main(int argc, char* argv[]) {
    // 设置控制台编码（必须首先执行）
    if (!setupConsoleEncoding()) {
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
        logError("Initialization - GLFW initialization failed");
        std::cout << "Press Enter to exit...";
        std::cin.ignore();
        return -1;
    }

    // 初始化粒子系统和渲染器
    if (!initSystems()) {
        logError("Initialization - Systems initialization failed");
        cleanup();
        std::cout << "Press Enter to exit...";
        std::cin.ignore();
        return -1;
    }

    // 初始化时间
    g_state.lastFrameTime = static_cast<float>(glfwGetTime());
    g_state.isRunning = true;

    logInfo("Starting main loop...");
    std::cout << std::endl;

    // 主循环
    try {
        while (!glfwWindowShouldClose(g_window) && g_state.isRunning) {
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
                if (g_config.windowWidth <= 0) g_config.windowWidth = 1;
                if (g_config.windowHeight <= 0) g_config.windowHeight = 1;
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

            // 检查 OpenGL 错误（每一帧都检查）
            if (checkOpenGLError("end of frame")) {
                // 记录但不退出
                logWarning("OpenGL error detected - continuing execution");
            }

            // 交换缓冲区
            glfwSwapBuffers(g_window);

            // 处理事件
            glfwPollEvents();
        }
    } catch (const std::exception& e) {
        std::ostringstream oss;
        oss << "Exception caught in main loop: " << e.what();
        logError(oss.str());
        cleanup();
        return -1;
    } catch (...) {
        logError("Unknown exception caught in main loop");
        cleanup();
        return -1;
    }

    std::cout << std::endl;
    std::ostringstream toss;
    toss << "Program exiting. Total runtime: " << g_state.totalTime << " seconds, Total frames: " << g_state.totalFrameCount;
    logInfo(toss.str());

    // 清理
    cleanup();

    return 0;
}
