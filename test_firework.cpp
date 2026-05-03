#include "test_framework.h"
#include "Math.h"
#include "Random.h"
#include "Particle.h"
#include "Firework.h"
#include "Renderer.h"
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <thread>
#include <atomic>

Random g_random;

TEST_CATEGORY(初始化流程测试)

TEST(GLFW窗口创建测试) {
    std::cout << "    测试 GLFW 初始化和窗口创建..." << std::endl;
    
    if (!glfwInit()) {
        TEST_ASSERT(false, "GLFW 初始化失败");
    }
    
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    
    GLFWwindow* window = glfwCreateWindow(800, 600, "Test Window", nullptr, nullptr);
    TEST_ASSERT(window != nullptr, "窗口创建失败");
    
    glfwMakeContextCurrent(window);
    
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        glfwDestroyWindow(window);
        glfwTerminate();
        TEST_ASSERT(false, "GLAD 加载失败");
    }
    
    int major, minor;
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_MINOR_VERSION, &minor);
    
    TEST_ASSERT(major >= 3, "OpenGL 主版本号过低");
    TEST_ASSERT(!(major == 3 && minor < 3), "OpenGL 次版本号过低");
    
    glfwDestroyWindow(window);
    glfwTerminate();
    
    return true;
}

TEST(着色器编译链接测试) {
    std::cout << "    测试着色器编译和链接..." << std::endl;
    
    if (!glfwInit()) {
        TEST_ASSERT(false, "GLFW 初始化失败");
    }
    
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    
    GLFWwindow* window = glfwCreateWindow(800, 600, "Test", nullptr, nullptr);
    TEST_ASSERT(window != nullptr, "窗口创建失败");
    glfwMakeContextCurrent(window);
    
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        glfwDestroyWindow(window);
        glfwTerminate();
        TEST_ASSERT(false, "GLAD 加载失败");
    }
    
    const char* vsSource = R"(
        #version 330 core
        layout(location = 0) in vec3 aPos;
        void main() { gl_Position = vec4(aPos, 1.0); }
    )";
    
    const char* fsSource = R"(
        #version 330 core
        out vec4 FragColor;
        void main() { FragColor = vec4(1.0); }
    )";
    
    GLuint vertexShader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertexShader, 1, &vsSource, nullptr);
    glCompileShader(vertexShader);
    
    GLint success;
    glGetShaderiv(vertexShader, GL_COMPILE_STATUS, &success);
    TEST_ASSERT(success, "顶点着色器编译失败");
    
    GLuint fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragmentShader, 1, &fsSource, nullptr);
    glCompileShader(fragmentShader);
    
    glGetShaderiv(fragmentShader, GL_COMPILE_STATUS, &success);
    TEST_ASSERT(success, "片段着色器编译失败");
    
    GLuint program = glCreateProgram();
    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glLinkProgram(program);
    
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    TEST_ASSERT(success, "着色器程序链接失败");
    
    GLint uniformLoc = glGetUniformLocation(program, "testUniform");
    TEST_ASSERT(uniformLoc == -1, "不存在的 uniform 应该返回 -1");
    
    glDeleteProgram(program);
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);
    
    GLenum err = glGetError();
    TEST_ASSERT(err == GL_NO_ERROR, "测试结束时存在 OpenGL 错误");
    
    glfwDestroyWindow(window);
    glfwTerminate();
    
    return true;
}

TEST(粒子池初始化测试) {
    std::cout << "    测试粒子池初始化和内存管理..." << std::endl;
    
    const size_t testSize = 1000;
    
    printMemoryInfo("创建粒子池前");
    ParticlePool pool(testSize);
    printMemoryInfo("创建粒子池后");
    
    TEST_ASSERT_EQUAL(testSize, pool.getMaxCount(), "最大粒子数不匹配");
    TEST_ASSERT_EQUAL(0, pool.getActiveCount(), "初始活跃粒子数应为 0");
    
    auto activeParticles = pool.getActiveParticles();
    TEST_ASSERT(activeParticles.empty(), "活跃粒子列表初始应为空");
    
    ParticleConfig config;
    config.position = Vector3(0, 0, 0);
    config.lifeTime = 2.0f;
    
    for (size_t i = 0; i < testSize; ++i) {
        Particle* p = pool.createParticle(config);
        TEST_ASSERT(p != nullptr, "创建粒子失败");
        TEST_ASSERT(p->isAlive, "粒子应该标记为存活");
    }
    
    TEST_ASSERT_EQUAL(testSize, pool.getActiveCount(), "所有粒子应被激活");
    
    Particle* overflow = pool.createParticle(config);
    TEST_ASSERT(overflow == nullptr, "池满时应返回 nullptr");
    
    pool.update(0.1f);
    TEST_ASSERT_EQUAL(testSize, pool.getActiveCount(), "短时间更新后粒子仍应存活");
    
    pool.update(3.0f);
    TEST_ASSERT_EQUAL(0, pool.getActiveCount(), "生命周期结束后粒子应被回收");
    
    pool.clear();
    TEST_ASSERT_EQUAL(0, pool.getActiveCount(), "清空后活跃粒子数应为 0");
    
    printMemoryInfo("测试结束");
    
    return true;
}

TEST(VAO_VBO初始化测试) {
    std::cout << "    测试 VAO/VBO 缓冲区初始化..." << std::endl;
    
    if (!glfwInit()) {
        TEST_ASSERT(false, "GLFW 初始化失败");
    }
    
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    
    GLFWwindow* window = glfwCreateWindow(800, 600, "Test", nullptr, nullptr);
    TEST_ASSERT(window != nullptr, "窗口创建失败");
    glfwMakeContextCurrent(window);
    
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        glfwDestroyWindow(window);
        glfwTerminate();
        TEST_ASSERT(false, "GLAD 加载失败");
    }
    
    GLuint VAO, VBO;
    
    glGenVertexArrays(1, &VAO);
    TEST_ASSERT(VAO != 0, "VAO 创建失败");
    
    glBindVertexArray(VAO);
    
    float vertices[] = {
        -0.5f, -0.5f, 0.0f,
         0.5f, -0.5f, 0.0f,
         0.0f,  0.5f, 0.0f
    };
    
    glGenBuffers(1, &VBO);
    TEST_ASSERT(VBO != 0, "VBO 创建失败");
    
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    
    GLint bufferSize;
    glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &bufferSize);
    TEST_ASSERT_EQUAL(static_cast<GLint>(sizeof(vertices)), bufferSize, "缓冲区大小不匹配");
    
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    
    GLenum err = glGetError();
    TEST_ASSERT(err == GL_NO_ERROR, "缓冲区设置时存在 OpenGL 错误");
    
    glDeleteBuffers(1, &VBO);
    glDeleteVertexArrays(1, &VAO);
    
    err = glGetError();
    TEST_ASSERT(err == GL_NO_ERROR, "删除缓冲区后存在 OpenGL 错误");
    
    glfwDestroyWindow(window);
    glfwTerminate();
    
    return true;
}

TEST_CATEGORY(主循环与渲染测试)

TEST(主循环基本运行测试) {
    std::cout << "    测试主循环基本运行..." << std::endl;
    
    if (!glfwInit()) {
        TEST_ASSERT(false, "GLFW 初始化失败");
    }
    
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    
    GLFWwindow* window = glfwCreateWindow(800, 600, "Test Loop", nullptr, nullptr);
    TEST_ASSERT(window != nullptr, "窗口创建失败");
    glfwMakeContextCurrent(window);
    
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        glfwDestroyWindow(window);
        glfwTerminate();
        TEST_ASSERT(false, "GLAD 加载失败");
    }
    
    int frameCount = 0;
    const int targetFrames = 100;
    double lastTime = glfwGetTime();
    
    while (frameCount < targetFrames && !glfwWindowShouldClose(window)) {
        glClearColor(0.1f, 0.1f, 0.2f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        
        GLenum err = glGetError();
        TEST_ASSERT(err == GL_NO_ERROR, "渲染时存在 OpenGL 错误");
        
        glfwSwapBuffers(window);
        glfwPollEvents();
        
        frameCount++;
    }
    
    double currentTime = glfwGetTime();
    double elapsed = currentTime - lastTime;
    double fps = static_cast<double>(frameCount) / elapsed;
    
    std::cout << "      运行 " << frameCount << " 帧，耗时 " << std::fixed << std::setprecision(3) 
              << elapsed << " 秒，FPS: " << fps << std::endl;
    
    TEST_ASSERT(frameCount == targetFrames, "未能完成所有帧");
    TEST_ASSERT(fps > 10.0, "帧率过低（可能存在性能问题）");
    
    glfwDestroyWindow(window);
    glfwTerminate();
    
    return true;
}

TEST(OpenGL渲染调用测试) {
    std::cout << "    测试 OpenGL 渲染调用无错误..." << std::endl;
    
    if (!glfwInit()) {
        TEST_ASSERT(false, "GLFW 初始化失败");
    }
    
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    
    GLFWwindow* window = glfwCreateWindow(800, 600, "Test Render", nullptr, nullptr);
    TEST_ASSERT(window != nullptr, "窗口创建失败");
    glfwMakeContextCurrent(window);
    
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        glfwDestroyWindow(window);
        glfwTerminate();
        TEST_ASSERT(false, "GLAD 加载失败");
    }
    
    GLenum err = glGetError();
    TEST_ASSERT(err == GL_NO_ERROR, "上下文创建后存在错误");
    
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glEnable(GL_PROGRAM_POINT_SIZE);
    glDisable(GL_DEPTH_TEST);
    
    err = glGetError();
    TEST_ASSERT(err == GL_NO_ERROR, "状态设置后存在错误");
    
    glViewport(0, 0, 800, 600);
    err = glGetError();
    TEST_ASSERT(err == GL_NO_ERROR, "视口设置后存在错误");
    
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    err = glGetError();
    TEST_ASSERT(err == GL_NO_ERROR, "清除帧缓冲后存在错误");
    
    const char* vsSource = R"(
        #version 330 core
        layout(location = 0) in vec3 aPos;
        void main() { gl_Position = vec4(aPos, 1.0); }
    )";
    
    const char* fsSource = R"(
        #version 330 core
        out vec4 FragColor;
        void main() { FragColor = vec4(1.0, 0.5, 0.2, 1.0); }
    )";
    
    GLuint vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vsSource, nullptr);
    glCompileShader(vs);
    
    GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fsSource, nullptr);
    glCompileShader(fs);
    
    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);
    
    err = glGetError();
    TEST_ASSERT(err == GL_NO_ERROR, "着色器创建后存在错误");
    
    glUseProgram(program);
    err = glGetError();
    TEST_ASSERT(err == GL_NO_ERROR, "使用着色器后存在错误");
    
    float vertices[] = {
        -0.5f, -0.5f, 0.0f,
         0.5f, -0.5f, 0.0f,
         0.0f,  0.5f, 0.0f
    };
    
    GLuint VAO, VBO;
    glGenVertexArrays(1, &VAO);
    glBindVertexArray(VAO);
    
    glGenBuffers(1, &VBO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    
    err = glGetError();
    TEST_ASSERT(err == GL_NO_ERROR, "VAO 设置后存在错误");
    
    glDrawArrays(GL_TRIANGLES, 0, 3);
    err = glGetError();
    TEST_ASSERT(err == GL_NO_ERROR, "绘制调用后存在错误");
    
    glDeleteBuffers(1, &VBO);
    glDeleteVertexArrays(1, &VAO);
    glDeleteProgram(program);
    glDeleteShader(vs);
    glDeleteShader(fs);
    
    err = glGetError();
    TEST_ASSERT(err == GL_NO_ERROR, "清理资源后存在错误");
    
    glfwDestroyWindow(window);
    glfwTerminate();
    
    return true;
}

TEST(混合模式测试) {
    std::cout << "    测试 OpenGL 混合模式设置..." << std::endl;
    
    if (!glfwInit()) {
        TEST_ASSERT(false, "GLFW 初始化失败");
    }
    
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    
    GLFWwindow* window = glfwCreateWindow(800, 600, "Test Blend", nullptr, nullptr);
    TEST_ASSERT(window != nullptr, "窗口创建失败");
    glfwMakeContextCurrent(window);
    
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        glfwDestroyWindow(window);
        glfwTerminate();
        TEST_ASSERT(false, "GLAD 加载失败");
    }
    
    glEnable(GL_BLEND);
    GLboolean isBlendEnabled;
    glGetBooleanv(GL_BLEND, &isBlendEnabled);
    TEST_ASSERT(isBlendEnabled == GL_TRUE, "混合未启用");
    
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    
    GLint sfactor, dfactor;
    glGetIntegerv(GL_BLEND_SRC_RGB, &sfactor);
    glGetIntegerv(GL_BLEND_DST_RGB, &dfactor);
    
    TEST_ASSERT_EQUAL(GL_SRC_ALPHA, sfactor, "源混合因子错误");
    TEST_ASSERT_EQUAL(GL_ONE, dfactor, "目标混合因子错误");
    
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glGetIntegerv(GL_BLEND_SRC_RGB, &sfactor);
    glGetIntegerv(GL_BLEND_DST_RGB, &dfactor);
    TEST_ASSERT_EQUAL(GL_ONE, sfactor, "源混合因子切换错误");
    TEST_ASSERT_EQUAL(GL_ONE_MINUS_SRC_ALPHA, dfactor, "目标混合因子切换错误");
    
    glDisable(GL_BLEND);
    glGetBooleanv(GL_BLEND, &isBlendEnabled);
    TEST_ASSERT(isBlendEnabled == GL_FALSE, "混合未正确禁用");
    
    GLenum err = glGetError();
    TEST_ASSERT(err == GL_NO_ERROR, "混合模式测试后存在错误");
    
    glfwDestroyWindow(window);
    glfwTerminate();
    
    return true;
}

TEST_CATEGORY(烟花系统功能测试)

TEST(粒子物理更新测试) {
    std::cout << "    测试粒子物理更新逻辑..." << std::endl;
    
    Particle particle;
    
    ParticleConfig config;
    config.position = Vector3(0.0f, 0.0f, 0.0f);
    config.velocity = Vector3(0.0f, 10.0f, 0.0f);
    config.gravity = 9.8f;
    config.airResistance = 0.0f;
    config.lifeTime = 5.0f;
    config.hasTrail = false;
    
    particle.init(config);
    
    TEST_ASSERT(particle.isAlive, "粒子初始化后应存活");
    TEST_ASSERT_EQUAL(0.0f, particle.life, "初始生命周期应为 0");
    
    const float dt = 0.1f;
    Vector3 prevPos = particle.position;
    Vector3 prevVel = particle.velocity;
    
    particle.update(dt);
    
    TEST_ASSERT(particle.velocity.y < prevVel.y, "重力应使垂直速度减小");
    TEST_ASSERT(particle.position.y > prevPos.y, "初始向上速度应使位置上升");
    TEST_ASSERT_EQUAL(dt, particle.life, "生命周期应增加 dt");
    
    particle.velocity = Vector3(10.0f, 0.0f, 0.0f);
    particle.airResistance = 1.0f;
    prevVel = particle.velocity;
    particle.update(dt);
    
    TEST_ASSERT(particle.velocity.x < prevVel.x, "空气阻力应使速度减小");
    
    particle.life = 4.9f;
    particle.update(0.2f);
    TEST_ASSERT(!particle.isAlive, "生命周期结束后粒子应死亡");
    
    return true;
}

TEST(粒子颜色渐变测试) {
    std::cout << "    测试粒子颜色渐变逻辑..." << std::endl;
    
    Particle particle;
    
    Color startColor(1.0f, 0.0f, 0.0f, 1.0f);
    Color endColor(0.0f, 0.0f, 1.0f, 0.0f);
    
    ParticleConfig config;
    config.startColor = startColor;
    config.endColor = endColor;
    config.lifeTime = 2.0f;
    config.hasTrail = false;
    config.position = Vector3(0, 0, 0);
    
    particle.init(config);
    
    TEST_ASSERT(particle.currentColor.r > 0.9f, "初始红色分量应接近 1.0");
    TEST_ASSERT(particle.currentColor.b < 0.1f, "初始蓝色分量应接近 0.0");
    TEST_ASSERT(particle.currentColor.a > 0.9f, "初始透明度应接近 1.0");
    
    particle.life = 1.0f;
    particle.lifeRatio = 0.5f;
    
    particle.currentColor = Color::lerp(startColor, endColor, particle.lifeRatio * particle.lifeRatio);
    
    TEST_ASSERT(particle.currentColor.r < 1.0f, "红色分量应减小");
    TEST_ASSERT(particle.currentColor.b > 0.0f, "蓝色分量应增加");
    
    particle.life = 2.0f;
    particle.lifeRatio = 1.0f;
    particle.currentColor = Color::lerp(startColor, endColor, 1.0f);
    
    TEST_ASSERT(particle.currentColor.r < 0.1f, "结束时红色分量应接近 0.0");
    TEST_ASSERT(particle.currentColor.b > 0.9f, "结束时蓝色分量应接近 1.0");
    TEST_ASSERT(particle.currentColor.a < 0.1f, "结束时透明度应接近 0.0");
    
    return true;
}

TEST(粒子尾迹测试) {
    std::cout << "    测试粒子尾迹系统..." << std::endl;
    
    Particle particle;
    
    ParticleConfig config;
    config.position = Vector3(0.0f, 0.0f, 0.0f);
    config.velocity = Vector3(1.0f, 0.0f, 0.0f);
    config.hasTrail = true;
    config.trailLength = 5;
    config.lifeTime = 10.0f;
    
    particle.init(config);
    
    TEST_ASSERT_EQUAL(0, static_cast<int>(particle.trail.size()), "初始尾迹应为空");
    
    for (int i = 0; i < 10; ++i) {
        particle.update(0.1f);
    }
    
    TEST_ASSERT(particle.trail.size() > 0, "更新后尾迹不应为空");
    TEST_ASSERT(particle.trail.size() <= 5, "尾迹长度不应超过最大值");
    
    if (particle.trail.size() >= 2) {
        TEST_ASSERT(particle.trail[0].lifeRatio < particle.trail[1].lifeRatio, 
                    "较早的尾迹点生命周期比例应较小");
    }
    
    for (const auto& point : particle.trail) {
        TEST_ASSERT(point.lifeRatio >= 0.0f && point.lifeRatio <= 1.0f, 
                    "生命周期比例应在 [0, 1] 范围内");
    }
    
    return true;
}

TEST(烟花火箭升空测试) {
    std::cout << "    测试烟花火箭升空物理..." << std::endl;
    
    FireworkRocket rocket;
    ParticlePool pool(100);
    
    FireworkConfig config;
    config.launchPosition = Vector3(0.0f, -5.0f, 0.0f);
    config.targetPosition = Vector3(0.0f, 5.0f, 0.0f);
    config.gravity = 9.8f;
    config.airResistance = 0.1f;
    config.type = FireworkType::Standard;
    
    rocket.init(config);
    
    TEST_ASSERT(rocket.getState() == FireworkRocket::State::Launched, 
                "火箭初始状态应为 Launched");
    
    Vector3 initialPos = rocket.getPosition();
    TEST_ASSERT(initialPos.y < 0.0f, "初始位置应在下方");
    
    const float dt = 0.05f;
    int frameCount = 0;
    bool exploded = false;
    
    while (frameCount < 200 && !exploded) {
        bool active = rocket.update(dt, pool);
        frameCount++;
        
        if (rocket.getState() == FireworkRocket::State::Done) {
            exploded = true;
            break;
        }
    }
    
    TEST_ASSERT(exploded, "火箭应该已经爆炸");
    TEST_ASSERT(frameCount > 10, "爆炸不应发生在太少帧后");
    
    std::cout << "      火箭在 " << frameCount << " 帧后爆炸" << std::endl;
    
    return true;
}

TEST(烟花类型爆炸测试) {
    std::cout << "    测试各种烟花类型爆炸..." << std::endl;
    
    std::vector<FireworkType> types = {
        FireworkType::Standard,
        FireworkType::Chrysanthemum,
        FireworkType::Peony,
        FireworkType::Willow,
        FireworkType::Ring,
        FireworkType::Palm,
        FireworkType::Double,
        FireworkType::Strobe,
        FireworkType::GoldenRain,
        FireworkType::Crackle
    };
    
    for (auto type : types) {
        FireworkRocket rocket;
        ParticlePool pool(1000);
        
        FireworkConfig config;
        config.launchPosition = Vector3(0.0f, 0.0f, 0.0f);
        config.targetPosition = Vector3(0.0f, 1.0f, 0.0f);
        config.type = type;
        config.particleCount = 50;
        config.gravity = 9.8f;
        config.airResistance = 0.1f;
        
        rocket.init(config);
        
        size_t initialParticles = pool.getActiveCount();
        
        while (rocket.getState() != FireworkRocket::State::Done) {
            rocket.update(0.1f, pool);
        }
        
        size_t afterParticles = pool.getActiveCount();
        
        std::cout << "      类型 " << static_cast<int>(type) << ": " 
                  << (afterParticles - initialParticles) << " 粒子创建" << std::endl;
        
        TEST_ASSERT(afterParticles > initialParticles, "爆炸后应创建粒子");
    }
    
    return true;
}

TEST(烟花管理器测试) {
    std::cout << "    测试烟花管理器..." << std::endl;
    
    const size_t maxRockets = 5;
    FireworkManager manager(maxRockets);
    ParticlePool pool(1000);
    
    TEST_ASSERT_EQUAL(0, manager.getActiveCount(), "初始活跃火箭数应为 0");
    
    for (size_t i = 0; i < maxRockets; ++i) {
        FireworkConfig config;
        config.launchPosition = Vector3(static_cast<float>(i), -5.0f, 0.0f);
        config.targetPosition = Vector3(static_cast<float>(i), 5.0f, 0.0f);
        
        bool success = manager.createFirework(config);
        TEST_ASSERT(success, "创建火箭失败");
    }
    
    TEST_ASSERT_EQUAL(maxRockets, manager.getActiveCount(), "所有火箭应被创建");
    
    FireworkConfig overflowConfig;
    bool overflow = manager.createFirework(overflowConfig);
    TEST_ASSERT(!overflow, "超出最大值时应返回 false");
    
    for (int frame = 0; frame < 100; ++frame) {
        manager.update(0.1f, pool);
    }
    
    const auto& rockets = manager.getRockets();
    for (const auto& rocket : rockets) {
        TEST_ASSERT(rocket.getState() == FireworkRocket::State::Done, 
                    "长时间更新后所有火箭应完成");
    }
    
    manager.clear();
    TEST_ASSERT_EQUAL(0, manager.getActiveCount(), "清空后活跃火箭数应为 0");
    
    return true;
}

TEST(随机发射逻辑测试) {
    std::cout << "    测试随机发射逻辑..." << std::endl;
    
    FireworkManager manager(10);
    
    std::vector<Vector3> positions;
    
    for (int i = 0; i < 10; ++i) {
        Vector3 launchPos(
            g_random.range(-5.0f, 5.0f),
            -7.0f,
            g_random.range(-2.0f, 2.0f)
        );
        
        Vector3 targetPos(
            g_random.range(-5.0f, 5.0f),
            g_random.range(2.0f, 7.0f),
            g_random.range(-3.0f, 3.0f)
        );
        
        manager.createRandomFirework(launchPos, targetPos);
        positions.push_back(targetPos);
    }
    
    TEST_ASSERT_EQUAL(10, manager.getActiveCount(), "应创建 10 个随机烟花");
    
    bool hasVariationX = false;
    bool hasVariationY = false;
    bool hasVariationZ = false;
    
    for (size_t i = 1; i < positions.size(); ++i) {
        if (std::abs(positions[i].x - positions[i-1].x) > 0.1f) hasVariationX = true;
        if (std::abs(positions[i].y - positions[i-1].y) > 0.1f) hasVariationY = true;
        if (std::abs(positions[i].z - positions[i-1].z) > 0.1f) hasVariationZ = true;
    }
    
    TEST_ASSERT(hasVariationX, "X 坐标应有变化");
    TEST_ASSERT(hasVariationY, "Y 坐标应有变化");
    TEST_ASSERT(hasVariationZ, "Z 坐标应有变化");
    
    return true;
}

TEST_CATEGORY(性能与高并发测试)

TEST(大量粒子渲染测试) {
    std::cout << "    测试大量粒子（1000+）渲染性能..." << std::endl;
    
    if (!glfwInit()) {
        TEST_ASSERT(false, "GLFW 初始化失败");
    }
    
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    
    GLFWwindow* window = glfwCreateWindow(1280, 720, "Performance Test", nullptr, nullptr);
    TEST_ASSERT(window != nullptr, "窗口创建失败");
    glfwMakeContextCurrent(window);
    glfwSwapInterval(0);
    
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        glfwDestroyWindow(window);
        glfwTerminate();
        TEST_ASSERT(false, "GLAD 加载失败");
    }
    
    const size_t particleCount = 2000;
    ParticlePool pool(particleCount);
    
    for (size_t i = 0; i < particleCount; ++i) {
        ParticleConfig config;
        config.position = Vector3(
            g_random.range(-5.0f, 5.0f),
            g_random.range(-5.0f, 5.0f),
            g_random.range(-5.0f, 5.0f)
        );
        config.velocity = g_random.onUnitSphere() * 2.0f;
        config.lifeTime = 10.0f;
        config.hasTrail = true;
        config.trailLength = 10;
        pool.createParticle(config);
    }
    
    TEST_ASSERT_EQUAL(particleCount, pool.getActiveCount(), "应创建所有粒子");
    
    printMemoryInfo("粒子创建后");
    
    Renderer renderer;
    TEST_ASSERT(renderer.init(1280, 720), "渲染器初始化失败");
    
    Matrix4 viewMatrix = Matrix4::lookAt(
        Vector3(0.0f, 1.0f, 25.0f),
        Vector3(0.0f, 0.0f, 0.0f),
        Vector3(0.0f, 1.0f, 0.0f)
    );
    
    Matrix4 projMatrix = Matrix4::perspective(
        60.0f * 3.14159f / 180.0f,
        1280.0f / 720.0f,
        0.1f, 100.0f
    );
    
    const int testFrames = 100;
    double totalTime = 0.0;
    
    for (int i = 0; i < testFrames; ++i) {
        double start = glfwGetTime();
        
        pool.update(0.016f);
        
        renderer.clear(Color(0.03f, 0.03f, 0.08f, 1.0f));
        
        auto activeParticles = pool.getActiveParticles();
        
        renderer.renderTrails(activeParticles, viewMatrix, projMatrix);
        renderer.renderParticles(activeParticles, viewMatrix, projMatrix);
        
        glfwSwapBuffers(window);
        glfwPollEvents();
        
        double end = glfwGetTime();
        totalTime += (end - start);
    }
    
    double avgFrameTime = totalTime / testFrames * 1000.0;
    double fps = 1000.0 / avgFrameTime;
    
    std::cout << "      平均帧时间: " << std::fixed << std::setprecision(2) << avgFrameTime << " ms" << std::endl;
    std::cout << "      平均 FPS: " << std::fixed << std::setprecision(1) << fps << std::endl;
    
    GLenum err = glGetError();
    TEST_ASSERT(err == GL_NO_ERROR, "渲染测试后存在 OpenGL 错误");
    
    renderer.cleanup();
    
    printMemoryInfo("测试结束");
    
    glfwDestroyWindow(window);
    glfwTerminate();
    
    TEST_ASSERT(fps > 30.0, "FPS 应高于 30");
    
    return true;
}

TEST(连续发射内存测试) {
    std::cout << "    测试连续发射 30 次烟花内存使用..." << std::endl;
    
    if (!glfwInit()) {
        TEST_ASSERT(false, "GLFW 初始化失败");
    }
    
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    
    GLFWwindow* window = glfwCreateWindow(800, 600, "Memory Test", nullptr, nullptr);
    TEST_ASSERT(window != nullptr, "窗口创建失败");
    glfwMakeContextCurrent(window);
    
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        glfwDestroyWindow(window);
        glfwTerminate();
        TEST_ASSERT(false, "GLAD 加载失败");
    }
    
    const size_t maxParticles = 10000;
    ParticlePool pool(maxParticles);
    FireworkManager manager(10);
    Renderer renderer;
    
    TEST_ASSERT(renderer.init(800, 600), "渲染器初始化失败");
    
    Matrix4 viewMatrix = Matrix4::lookAt(
        Vector3(0.0f, 1.0f, 25.0f),
        Vector3(0.0f, 0.0f, 0.0f),
        Vector3(0.0f, 1.0f, 0.0f)
    );
    
    Matrix4 projMatrix = Matrix4::perspective(
        60.0f * 3.14159f / 180.0f,
        800.0f / 600.0f,
        0.1f, 100.0f
    );
    
    printMemoryInfo("测试开始");
    double initialMem = TestFramework::instance().getMemoryUsageMB();
    
    const int launchCount = 30;
    std::vector<double> memReadings;
    
    for (int launch = 0; launch < launchCount; ++launch) {
        FireworkConfig config;
        config.launchPosition = Vector3(
            g_random.range(-5.0f, 5.0f),
            -7.0f,
            g_random.range(-2.0f, 2.0f)
        );
        config.targetPosition = Vector3(
            g_random.range(-5.0f, 5.0f),
            g_random.range(2.0f, 7.0f),
            g_random.range(-3.0f, 3.0f)
        );
        config.particleCount = 200;
        config.type = static_cast<FireworkType>(g_random.range(0, 9));
        
        manager.createFirework(config);
        
        for (int frame = 0; frame < 60; ++frame) {
            manager.update(0.016f, pool);
            pool.update(0.016f);
            
            renderer.clear(Color(0.03f, 0.03f, 0.08f, 1.0f));
            auto activeParticles = pool.getActiveParticles();
            renderer.renderTrails(activeParticles, viewMatrix, projMatrix);
            renderer.renderParticles(activeParticles, viewMatrix, projMatrix);
            
            glfwSwapBuffers(window);
            glfwPollEvents();
        }
        
        if (launch % 5 == 0) {
            double currentMem = TestFramework::instance().getMemoryUsageMB();
            memReadings.push_back(currentMem);
            std::cout << "      发射 " << (launch + 1) << " 次后: " 
                      << std::fixed << std::setprecision(2) << currentMem << " MB" << std::endl;
        }
    }
    
    double finalMem = TestFramework::instance().getMemoryUsageMB();
    double memDiff = finalMem - initialMem;
    
    std::cout << "      初始内存: " << std::fixed << std::setprecision(2) << initialMem << " MB" << std::endl;
    std::cout << "      最终内存: " << std::fixed << std::setprecision(2) << finalMem << " MB" << std::endl;
    std::cout << "      内存变化: " << std::fixed << std::setprecision(2) << memDiff << " MB" << std::endl;
    
    pool.clear();
    manager.clear();
    renderer.cleanup();
    
    printMemoryInfo("清理后");
    
    GLenum err = glGetError();
    TEST_ASSERT(err == GL_NO_ERROR, "测试后存在 OpenGL 错误");
    
    glfwDestroyWindow(window);
    glfwTerminate();
    
    TEST_ASSERT(memDiff < 50.0, "内存增长不应超过 50 MB");
    
    return true;
}

TEST(长时间运行稳定性测试) {
    std::cout << "    测试长时间运行稳定性..." << std::endl;
    
    if (!glfwInit()) {
        TEST_ASSERT(false, "GLFW 初始化失败");
    }
    
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    
    GLFWwindow* window = glfwCreateWindow(800, 600, "Stability Test", nullptr, nullptr);
    TEST_ASSERT(window != nullptr, "窗口创建失败");
    glfwMakeContextCurrent(window);
    glfwSwapInterval(0);
    
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        glfwDestroyWindow(window);
        glfwTerminate();
        TEST_ASSERT(false, "GLAD 加载失败");
    }
    
    ParticlePool pool(5000);
    FireworkManager manager(5);
    Renderer renderer;
    
    TEST_ASSERT(renderer.init(800, 600), "渲染器初始化失败");
    
    Matrix4 viewMatrix = Matrix4::lookAt(
        Vector3(0.0f, 1.0f, 25.0f),
        Vector3(0.0f, 0.0f, 0.0f),
        Vector3(0.0f, 1.0f, 0.0f)
    );
    
    Matrix4 projMatrix = Matrix4::perspective(
        60.0f * 3.14159f / 180.0f,
        800.0f / 600.0f,
        0.1f, 100.0f
    );
    
    const int totalFrames = 500;
    int launchInterval = 60;
    double minFPS = 1000.0;
    double maxFPS = 0.0;
    double totalFPS = 0.0;
    
    double frameStart = glfwGetTime();
    
    for (int frame = 0; frame < totalFrames; ++frame) {
        double frameStartTime = glfwGetTime();
        
        if (frame % launchInterval == 0) {
            FireworkConfig config;
            config.launchPosition = Vector3(
                g_random.range(-5.0f, 5.0f),
                -7.0f,
                g_random.range(-2.0f, 2.0f)
            );
            config.targetPosition = Vector3(
                g_random.range(-5.0f, 5.0f),
                g_random.range(2.0f, 7.0f),
                g_random.range(-3.0f, 3.0f)
            );
            config.type = static_cast<FireworkType>(g_random.range(0, 5));
            config.particleCount = 150;
            
            manager.createFirework(config);
        }
        
        manager.update(0.016f, pool);
        pool.update(0.016f);
        
        renderer.clear(Color(0.03f, 0.03f, 0.08f, 1.0f));
        
        auto activeParticles = pool.getActiveParticles();
        renderer.renderTrails(activeParticles, viewMatrix, projMatrix);
        renderer.renderParticles(activeParticles, viewMatrix, projMatrix);
        
        glfwSwapBuffers(window);
        glfwPollEvents();
        
        GLenum err = glGetError();
        if (err != GL_NO_ERROR) {
            std::cerr << "OpenGL error at frame " << frame << std::endl;
            TEST_ASSERT(false, "运行期间存在 OpenGL 错误");
        }
        
        double frameEndTime = glfwGetTime();
        double frameTime = (frameEndTime - frameStartTime) * 1000.0;
        double currentFPS = 1000.0 / frameTime;
        
        minFPS = std::min(minFPS, currentFPS);
        maxFPS = std::max(maxFPS, currentFPS);
        totalFPS += currentFPS;
    }
    
    double avgFPS = totalFPS / totalFrames;
    
    std::cout << "      运行 " << totalFrames << " 帧" << std::endl;
    std::cout << "      平均 FPS: " << std::fixed << std::setprecision(1) << avgFPS << std::endl;
    std::cout << "      最低 FPS: " << std::fixed << std::setprecision(1) << minFPS << std::endl;
    std::cout << "      最高 FPS: " << std::fixed << std::setprecision(1) << maxFPS << std::endl;
    
    pool.clear();
    manager.clear();
    renderer.cleanup();
    
    glfwDestroyWindow(window);
    glfwTerminate();
    
    TEST_ASSERT(minFPS > 20.0, "最低 FPS 应高于 20");
    
    return true;
}

TEST_CATEGORY(异常与边界测试)

TEST(窗口大小调整测试) {
    std::cout << "    测试窗口大小调整..." << std::endl;
    
    if (!glfwInit()) {
        TEST_ASSERT(false, "GLFW 初始化失败");
    }
    
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    
    GLFWwindow* window = glfwCreateWindow(800, 600, "Resize Test", nullptr, nullptr);
    TEST_ASSERT(window != nullptr, "窗口创建失败");
    glfwMakeContextCurrent(window);
    
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        glfwDestroyWindow(window);
        glfwTerminate();
        TEST_ASSERT(false, "GLAD 加载失败");
    }
    
    Renderer renderer;
    TEST_ASSERT(renderer.init(800, 600), "渲染器初始化失败");
    
    glViewport(0, 0, 800, 600);
    
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    TEST_ASSERT_EQUAL(800, viewport[2], "初始视口宽度错误");
    TEST_ASSERT_EQUAL(600, viewport[3], "初始视口高度错误");
    
    std::vector<std::pair<int, int>> sizes = {
        {100, 100},
        {640, 480},
        {1280, 720},
        {1920, 1080},
        {1, 1},
        {0, 0}
    };
    
    for (const auto& size : sizes) {
        int w = size.first;
        int h = size.second;
        
        int safeW = (w <= 0) ? 1 : w;
        int safeH = (h <= 0) ? 1 : h;
        
        renderer.setViewport(w, h);
        glViewport(0, 0, safeW, safeH);
        
        glClearColor(0.1f, 0.1f, 0.2f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glfwSwapBuffers(window);
        
        GLenum err = glGetError();
        std::ostringstream oss;
        oss << "调整到 " << w << "x" << h << " 时存在错误";
        TEST_ASSERT(err == GL_NO_ERROR, oss.str());
        
        std::cout << "      调整到 " << w << "x" << h << " - OK" << std::endl;
    }
    
    renderer.cleanup();
    
    glfwDestroyWindow(window);
    glfwTerminate();
    
    return true;
}

TEST(快速连续点击测试) {
    std::cout << "    测试快速连续发射烟花..." << std::endl;
    
    if (!glfwInit()) {
        TEST_ASSERT(false, "GLFW 初始化失败");
    }
    
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    
    GLFWwindow* window = glfwCreateWindow(800, 600, "Rapid Click Test", nullptr, nullptr);
    TEST_ASSERT(window != nullptr, "窗口创建失败");
    glfwMakeContextCurrent(window);
    
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        glfwDestroyWindow(window);
        glfwTerminate();
        TEST_ASSERT(false, "GLAD 加载失败");
    }
    
    const size_t maxParticles = 10000;
    ParticlePool pool(maxParticles);
    FireworkManager manager(20);
    Renderer renderer;
    
    TEST_ASSERT(renderer.init(800, 600), "渲染器初始化失败");
    
    Matrix4 viewMatrix = Matrix4::lookAt(
        Vector3(0.0f, 1.0f, 25.0f),
        Vector3(0.0f, 0.0f, 0.0f),
        Vector3(0.0f, 1.0f, 0.0f)
    );
    
    Matrix4 projMatrix = Matrix4::perspective(
        60.0f * 3.14159f / 180.0f,
        800.0f / 600.0f,
        0.1f, 100.0f
    );
    
    const int rapidLaunches = 50;
    
    std::cout << "      快速发射 " << rapidLaunches << " 次烟花..." << std::endl;
    
    for (int i = 0; i < rapidLaunches; ++i) {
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
        
        manager.createRandomFirework(launchPos, targetPos);
    }
    
    std::cout << "      更新和渲染中..." << std::endl;
    
    for (int frame = 0; frame < 300; ++frame) {
        manager.update(0.016f, pool);
        pool.update(0.016f);
        
        renderer.clear(Color(0.03f, 0.03f, 0.08f, 1.0f));
        
        auto activeParticles = pool.getActiveParticles();
        renderer.renderTrails(activeParticles, viewMatrix, projMatrix);
        renderer.renderParticles(activeParticles, viewMatrix, projMatrix);
        
        glfwSwapBuffers(window);
        glfwPollEvents();
        
        GLenum err = glGetError();
        if (err != GL_NO_ERROR) {
            std::cerr << "OpenGL error at frame " << frame << std::endl;
            TEST_ASSERT(false, "快速发射测试期间存在 OpenGL 错误");
        }
    }
    
    std::cout << "      测试完成，无崩溃" << std::endl;
    
    pool.clear();
    manager.clear();
    renderer.cleanup();
    
    GLenum err = glGetError();
    TEST_ASSERT(err == GL_NO_ERROR, "测试结束后存在 OpenGL 错误");
    
    glfwDestroyWindow(window);
    glfwTerminate();
    
    return true;
}

TEST(资源释放测试) {
    std::cout << "    测试资源释放流程..." << std::endl;
    
    printMemoryInfo("测试开始");
    double initialMem = TestFramework::instance().getMemoryUsageMB();
    
    if (!glfwInit()) {
        TEST_ASSERT(false, "GLFW 初始化失败");
    }
    
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    
    GLFWwindow* window = glfwCreateWindow(800, 600, "Cleanup Test", nullptr, nullptr);
    TEST_ASSERT(window != nullptr, "窗口创建失败");
    glfwMakeContextCurrent(window);
    
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        glfwDestroyWindow(window);
        glfwTerminate();
        TEST_ASSERT(false, "GLAD 加载失败");
    }
    
    {
        ParticlePool pool(5000);
        FireworkManager manager(10);
        Renderer renderer;
        
        TEST_ASSERT(renderer.init(800, 600), "渲染器初始化失败");
        
        for (int i = 0; i < 5; ++i) {
            FireworkConfig config;
            config.launchPosition = Vector3(0, -5, 0);
            config.targetPosition = Vector3(0, 5, 0);
            config.particleCount = 200;
            manager.createFirework(config);
        }
        
        for (int frame = 0; frame < 100; ++frame) {
            manager.update(0.016f, pool);
            pool.update(0.016f);
        }
        
        printMemoryInfo("资源创建后");
        
        pool.clear();
        manager.clear();
        renderer.cleanup();
    }
    
    printMemoryInfo("对象析构后");
    
    GLenum err = glGetError();
    TEST_ASSERT(err == GL_NO_ERROR, "清理后存在 OpenGL 错误");
    
    glfwDestroyWindow(window);
    glfwTerminate();
    
    printMemoryInfo("GLFW 终止后");
    
    double finalMem = TestFramework::instance().getMemoryUsageMB();
    double memDiff = finalMem - initialMem;
    
    std::cout << "      初始内存: " << std::fixed << std::setprecision(2) << initialMem << " MB" << std::endl;
    std::cout << "      最终内存: " << std::fixed << std::setprecision(2) << finalMem << " MB" << std::endl;
    std::cout << "      差值: " << std::fixed << std::setprecision(2) << memDiff << " MB" << std::endl;
    
    return true;
}

TEST(粒子池边界测试) {
    std::cout << "    测试粒子池边界情况..." << std::endl;
    
    const size_t smallSize = 10;
    ParticlePool pool(smallSize);
    
    TEST_ASSERT_EQUAL(smallSize, pool.getMaxCount(), "最大数量错误");
    TEST_ASSERT_EQUAL(0, pool.getActiveCount(), "初始活跃数量错误");
    
    ParticleConfig config;
    config.lifeTime = 1.0f;
    
    for (size_t i = 0; i < smallSize; ++i) {
        Particle* p = pool.createParticle(config);
        TEST_ASSERT(p != nullptr, "创建粒子失败");
    }
    
    TEST_ASSERT_EQUAL(smallSize, pool.getActiveCount(), "所有粒子应活跃");
    
    Particle* overflow = pool.createParticle(config);
    TEST_ASSERT(overflow == nullptr, "溢出时应返回 nullptr");
    
    auto active = pool.getActiveParticles();
    TEST_ASSERT_EQUAL(static_cast<size_t>(smallSize), active.size(), "活跃列表大小错误");
    
    pool.update(2.0f);
    TEST_ASSERT_EQUAL(0, pool.getActiveCount(), "生命周期结束后应无活跃粒子");
    
    for (size_t i = 0; i < smallSize; ++i) {
        Particle* p = pool.createParticle(config);
        TEST_ASSERT(p != nullptr, "回收后应能重新创建粒子");
    }
    
    TEST_ASSERT_EQUAL(smallSize, pool.getActiveCount(), "重新创建后数量应正确");
    
    pool.clear();
    TEST_ASSERT_EQUAL(0, pool.getActiveCount(), "清空后应为 0");
    
    for (size_t i = 0; i < smallSize / 2; ++i) {
        pool.createParticle(config);
    }
    
    pool.clear();
    TEST_ASSERT_EQUAL(0, pool.getActiveCount(), "部分填充后清空应为 0");
    
    return true;
}

TEST(无效参数处理测试) {
    std::cout << "    测试无效参数处理..." << std::endl;
    
    Particle particle;
    
    ParticleConfig config;
    config.lifeTime = -1.0f;
    config.position = Vector3(0, 0, 0);
    
    particle.init(config);
    TEST_ASSERT(particle.isAlive, "负生命周期仍应初始化");
    
    particle.update(0.1f);
    TEST_ASSERT(!particle.isAlive, "负生命周期应立即死亡");
    
    ParticlePool pool(100);
    
    config.lifeTime = 0.0f;
    Particle* p = pool.createParticle(config);
    TEST_ASSERT(p != nullptr, "零生命周期应创建粒子");
    
    pool.update(0.0f);
    pool.update(-0.1f);
    
    Renderer renderer;
    
    TEST_ASSERT(!renderer.init(0, 600), "零宽度初始化应失败");
    TEST_ASSERT(!renderer.init(800, 0), "零高度初始化应失败");
    TEST_ASSERT(!renderer.init(-100, 600), "负宽度初始化应失败");
    
    return true;
}

int main(int argc, char* argv[]) {
    std::cout << "========================================" << std::endl;
    std::cout << "  FireworkGL 单元测试启动" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;
    
    TestFramework::instance().runAllTests();
    
    std::cout << std::endl;
    std::cout << "按 Enter 键退出...";
    std::cin.ignore();
    
    return 0;
}
