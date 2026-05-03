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
#include <memory>

Random g_random;

struct GLFWContext {
    GLFWwindow* window;
    bool glfwInitialized;
    bool gladLoaded;
    
    GLFWContext() : window(nullptr), glfwInitialized(false), gladLoaded(false) {}
    
    ~GLFWContext() {
        cleanup();
    }
    
    bool init(int width, int height, const char* title = "Test") {
        LOG_INFO(std::string("Initializing GLFW context: ") + title);
        
        if (!glfwInit()) {
            LOG_ERROR("Failed to initialize GLFW");
            return false;
        }
        glfwInitialized = true;
        
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        
        window = glfwCreateWindow(width, height, title, nullptr, nullptr);
        if (!window) {
            LOG_ERROR("Failed to create GLFW window");
            cleanup();
            return false;
        }
        
        glfwMakeContextCurrent(window);
        
        if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
            LOG_ERROR("Failed to initialize GLAD");
            cleanup();
            return false;
        }
        gladLoaded = true;
        
        GLenum err = glGetError();
        if (err != GL_NO_ERROR) {
            LOG_ERROR(std::string("OpenGL error after context creation: ") + std::to_string(err));
        }
        
        LOG_INFO("GLFW context initialized successfully");
        return true;
    }
    
    void cleanup() {
        LOG_INFO("Cleaning up GLFW context");
        
        if (window) {
            glfwDestroyWindow(window);
            window = nullptr;
        }
        if (glfwInitialized) {
            glfwTerminate();
            glfwInitialized = false;
        }
        gladLoaded = false;
    }
    
    GLenum checkError(const char* location) {
        GLenum err = glGetError();
        if (err != GL_NO_ERROR) {
            LOG_ERROR(std::string("OpenGL error at ") + location + ": " + std::to_string(err));
        }
        return err;
    }
};

TEST_CATEGORY(Initialization)

TEST(GLFW_Window_Creation) {
    LOG_INFO("Testing GLFW initialization and window creation...");
    
    GLFWContext ctx;
    TEST_ASSERT(ctx.init(800, 600, "Test Window"), "GLFW context initialization failed");
    
    int major, minor;
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_MINOR_VERSION, &minor);
    
    LOG_INFO(std::string("OpenGL version: ") + std::to_string(major) + "." + std::to_string(minor));
    
    TEST_ASSERT(major >= 3, "OpenGL major version too low");
    TEST_ASSERT(!(major == 3 && minor < 3), "OpenGL minor version too low");
    
    return true;
}

TEST(Shader_Compilation_Linking) {
    LOG_INFO("Testing shader compilation and linking...");
    
    GLFWContext ctx;
    TEST_ASSERT(ctx.init(800, 600, "Shader Test"), "GLFW context initialization failed");
    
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
    TEST_ASSERT(success, "Vertex shader compilation failed");
    
    GLuint fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragmentShader, 1, &fsSource, nullptr);
    glCompileShader(fragmentShader);
    
    glGetShaderiv(fragmentShader, GL_COMPILE_STATUS, &success);
    TEST_ASSERT(success, "Fragment shader compilation failed");
    
    GLuint program = glCreateProgram();
    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glLinkProgram(program);
    
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    TEST_ASSERT(success, "Shader program linking failed");
    
    GLint uniformLoc = glGetUniformLocation(program, "testUniform");
    TEST_ASSERT(uniformLoc == -1, "Non-existent uniform should return -1");
    
    glDeleteProgram(program);
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);
    
    TEST_ASSERT(ctx.checkError("after cleanup") == GL_NO_ERROR, "OpenGL error after test");
    
    return true;
}

TEST(Particle_Pool_Initialization) {
    LOG_INFO("Testing particle pool initialization and memory management...");
    
    const size_t testSize = 1000;
    
    printMemoryInfo("Before creating particle pool");
    ParticlePool pool(testSize);
    printMemoryInfo("After creating particle pool");
    
    TEST_ASSERT_EQUAL(testSize, pool.getMaxCount(), "Max particle count mismatch");
    TEST_ASSERT_EQUAL(0, pool.getActiveCount(), "Initial active count should be 0");
    
    auto activeParticles = pool.getActiveParticles();
    TEST_ASSERT(activeParticles.empty(), "Active particle list should be empty initially");
    
    ParticleConfig config;
    config.position = Vector3(0, 0, 0);
    config.lifeTime = 2.0f;
    
    for (size_t i = 0; i < testSize; ++i) {
        Particle* p = pool.createParticle(config);
        TEST_ASSERT(p != nullptr, "Failed to create particle");
        TEST_ASSERT(p->isAlive, "Particle should be marked as alive");
    }
    
    TEST_ASSERT_EQUAL(testSize, pool.getActiveCount(), "All particles should be active");
    
    Particle* overflow = pool.createParticle(config);
    TEST_ASSERT(overflow == nullptr, "Should return nullptr when pool is full");
    
    pool.update(0.1f);
    TEST_ASSERT_EQUAL(testSize, pool.getActiveCount(), "Particles should still be alive after short update");
    
    pool.update(3.0f);
    TEST_ASSERT_EQUAL(0, pool.getActiveCount(), "Particles should be recycled after lifetime");
    
    pool.clear();
    TEST_ASSERT_EQUAL(0, pool.getActiveCount(), "Active count should be 0 after clear");
    
    printMemoryInfo("After test");
    
    return true;
}

TEST(VAO_VBO_Initialization) {
    LOG_INFO("Testing VAO/VBO buffer initialization...");
    
    GLFWContext ctx;
    TEST_ASSERT(ctx.init(800, 600, "VAO Test"), "GLFW context initialization failed");
    
    GLuint VAO, VBO;
    
    glGenVertexArrays(1, &VAO);
    TEST_ASSERT(VAO != 0, "VAO creation failed");
    
    glBindVertexArray(VAO);
    
    float vertices[] = {
        -0.5f, -0.5f, 0.0f,
         0.5f, -0.5f, 0.0f,
         0.0f,  0.5f, 0.0f
    };
    
    glGenBuffers(1, &VBO);
    TEST_ASSERT(VBO != 0, "VBO creation failed");
    
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    
    GLint bufferSize;
    glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &bufferSize);
    TEST_ASSERT_EQUAL(static_cast<GLint>(sizeof(vertices)), bufferSize, "Buffer size mismatch");
    
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    
    TEST_ASSERT(ctx.checkError("after buffer setup") == GL_NO_ERROR, "OpenGL error during buffer setup");
    
    glDeleteBuffers(1, &VBO);
    glDeleteVertexArrays(1, &VAO);
    
    TEST_ASSERT(ctx.checkError("after deletion") == GL_NO_ERROR, "OpenGL error after buffer deletion");
    
    return true;
}

TEST_CATEGORY(Main_Loop_Rendering)

TEST(Main_Loop_Basic) {
    LOG_INFO("Testing main loop basic operation...");
    
    GLFWContext ctx;
    TEST_ASSERT(ctx.init(800, 600, "Loop Test"), "GLFW context initialization failed");
    
    int frameCount = 0;
    const int targetFrames = 100;
    double lastTime = glfwGetTime();
    
    while (frameCount < targetFrames && !glfwWindowShouldClose(ctx.window)) {
        glClearColor(0.1f, 0.1f, 0.2f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        
        GLenum err = ctx.checkError("during rendering");
        TEST_ASSERT(err == GL_NO_ERROR, "OpenGL error during rendering");
        
        glfwSwapBuffers(ctx.window);
        glfwPollEvents();
        
        frameCount++;
    }
    
    double currentTime = glfwGetTime();
    double elapsed = currentTime - lastTime;
    double fps = static_cast<double>(frameCount) / elapsed;
    
    LOG_INFO(std::string("Ran ") + std::to_string(frameCount) + " frames in " + 
             std::to_string(elapsed).substr(0, 5) + " seconds, FPS: " + 
             std::to_string(fps).substr(0, 5));
    
    TEST_ASSERT(frameCount == targetFrames, "Failed to complete all frames");
    TEST_ASSERT(fps > 10.0, "FPS too low (possible performance issue)");
    
    return true;
}

TEST(OpenGL_Render_Calls) {
    LOG_INFO("Testing OpenGL render calls for errors...");
    
    GLFWContext ctx;
    TEST_ASSERT(ctx.init(800, 600, "Render Test"), "GLFW context initialization failed");
    
    TEST_ASSERT(ctx.checkError("after context creation") == GL_NO_ERROR, "Error after context creation");
    
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glEnable(GL_PROGRAM_POINT_SIZE);
    glDisable(GL_DEPTH_TEST);
    
    TEST_ASSERT(ctx.checkError("after state setup") == GL_NO_ERROR, "Error after state setup");
    
    glViewport(0, 0, 800, 600);
    TEST_ASSERT(ctx.checkError("after viewport") == GL_NO_ERROR, "Error after viewport setup");
    
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    TEST_ASSERT(ctx.checkError("after clear") == GL_NO_ERROR, "Error after framebuffer clear");
    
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
    
    TEST_ASSERT(ctx.checkError("after shader creation") == GL_NO_ERROR, "Error during shader creation");
    
    glUseProgram(program);
    TEST_ASSERT(ctx.checkError("after using program") == GL_NO_ERROR, "Error after using shader program");
    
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
    
    TEST_ASSERT(ctx.checkError("after VAO setup") == GL_NO_ERROR, "Error during VAO setup");
    
    glDrawArrays(GL_TRIANGLES, 0, 3);
    TEST_ASSERT(ctx.checkError("after draw call") == GL_NO_ERROR, "Error during draw call");
    
    glDeleteBuffers(1, &VBO);
    glDeleteVertexArrays(1, &VAO);
    glDeleteProgram(program);
    glDeleteShader(vs);
    glDeleteShader(fs);
    
    TEST_ASSERT(ctx.checkError("after cleanup") == GL_NO_ERROR, "Error after resource cleanup");
    
    return true;
}

TEST(Blend_Mode) {
    LOG_INFO("Testing OpenGL blend mode settings...");
    
    GLFWContext ctx;
    TEST_ASSERT(ctx.init(800, 600, "Blend Test"), "GLFW context initialization failed");
    
    glEnable(GL_BLEND);
    GLboolean isBlendEnabled;
    glGetBooleanv(GL_BLEND, &isBlendEnabled);
    TEST_ASSERT(isBlendEnabled == GL_TRUE, "Blend not enabled");
    
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    
    GLint sfactor, dfactor;
    glGetIntegerv(GL_BLEND_SRC_RGB, &sfactor);
    glGetIntegerv(GL_BLEND_DST_RGB, &dfactor);
    
    TEST_ASSERT_EQUAL(GL_SRC_ALPHA, sfactor, "Source blend factor incorrect");
    TEST_ASSERT_EQUAL(GL_ONE, dfactor, "Destination blend factor incorrect");
    
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glGetIntegerv(GL_BLEND_SRC_RGB, &sfactor);
    glGetIntegerv(GL_BLEND_DST_RGB, &dfactor);
    TEST_ASSERT_EQUAL(GL_ONE, sfactor, "Source blend factor switch incorrect");
    TEST_ASSERT_EQUAL(GL_ONE_MINUS_SRC_ALPHA, dfactor, "Destination blend factor switch incorrect");
    
    glDisable(GL_BLEND);
    glGetBooleanv(GL_BLEND, &isBlendEnabled);
    TEST_ASSERT(isBlendEnabled == GL_FALSE, "Blend not properly disabled");
    
    TEST_ASSERT(ctx.checkError("after test") == GL_NO_ERROR, "OpenGL error after blend mode test");
    
    return true;
}

TEST_CATEGORY(Firework_System)

TEST(Particle_Physics_Update) {
    LOG_INFO("Testing particle physics update logic...");
    
    Particle particle;
    
    ParticleConfig config;
    config.position = Vector3(0.0f, 0.0f, 0.0f);
    config.velocity = Vector3(0.0f, 10.0f, 0.0f);
    config.gravity = 9.8f;
    config.airResistance = 0.0f;
    config.lifeTime = 5.0f;
    config.hasTrail = false;
    
    particle.init(config);
    
    TEST_ASSERT(particle.isAlive, "Particle should be alive after initialization");
    TEST_ASSERT_EQUAL(0.0f, particle.life, "Initial life should be 0");
    
    const float dt = 0.1f;
    Vector3 prevPos = particle.position;
    Vector3 prevVel = particle.velocity;
    
    particle.update(dt);
    
    TEST_ASSERT(particle.velocity.y < prevVel.y, "Gravity should decrease vertical velocity");
    TEST_ASSERT(particle.position.y > prevPos.y, "Initial upward velocity should increase position");
    TEST_ASSERT_EQUAL(dt, particle.life, "Life should increase by dt");
    
    particle.velocity = Vector3(10.0f, 0.0f, 0.0f);
    particle.airResistance = 1.0f;
    prevVel = particle.velocity;
    particle.update(dt);
    
    TEST_ASSERT(particle.velocity.x < prevVel.x, "Air resistance should decrease velocity");
    
    particle.life = 4.9f;
    particle.update(0.2f);
    TEST_ASSERT(!particle.isAlive, "Particle should be dead after lifetime");
    
    return true;
}

TEST(Particle_Color_Gradient) {
    LOG_INFO("Testing particle color gradient logic...");
    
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
    
    TEST_ASSERT(particle.currentColor.r > 0.9f, "Initial red component should be near 1.0");
    TEST_ASSERT(particle.currentColor.b < 0.1f, "Initial blue component should be near 0.0");
    TEST_ASSERT(particle.currentColor.a > 0.9f, "Initial alpha should be near 1.0");
    
    particle.life = 1.0f;
    particle.lifeRatio = 0.5f;
    
    particle.currentColor = Color::lerp(startColor, endColor, particle.lifeRatio * particle.lifeRatio);
    
    TEST_ASSERT(particle.currentColor.r < 1.0f, "Red component should decrease");
    TEST_ASSERT(particle.currentColor.b > 0.0f, "Blue component should increase");
    
    particle.life = 2.0f;
    particle.lifeRatio = 1.0f;
    particle.currentColor = Color::lerp(startColor, endColor, 1.0f);
    
    TEST_ASSERT(particle.currentColor.r < 0.1f, "Final red component should be near 0.0");
    TEST_ASSERT(particle.currentColor.b > 0.9f, "Final blue component should be near 1.0");
    TEST_ASSERT(particle.currentColor.a < 0.1f, "Final alpha should be near 0.0");
    
    return true;
}

TEST(Particle_Trail) {
    LOG_INFO("Testing particle trail system...");
    
    Particle particle;
    
    ParticleConfig config;
    config.position = Vector3(0.0f, 0.0f, 0.0f);
    config.velocity = Vector3(1.0f, 0.0f, 0.0f);
    config.hasTrail = true;
    config.trailLength = 5;
    config.lifeTime = 10.0f;
    
    particle.init(config);
    
    TEST_ASSERT_EQUAL(0, static_cast<int>(particle.trail.size()), "Initial trail should be empty");
    
    for (int i = 0; i < 10; ++i) {
        particle.update(0.1f);
    }
    
    TEST_ASSERT(particle.trail.size() > 0, "Trail should not be empty after updates");
    TEST_ASSERT(particle.trail.size() <= 5, "Trail size should not exceed maximum");
    
    if (particle.trail.size() >= 2) {
        TEST_ASSERT(particle.trail[0].lifeRatio < particle.trail[1].lifeRatio, 
                    "Older trail points should have lower life ratio");
    }
    
    for (const auto& point : particle.trail) {
        TEST_ASSERT(point.lifeRatio >= 0.0f && point.lifeRatio <= 1.0f, 
                    "Life ratio should be in [0, 1] range");
    }
    
    return true;
}

TEST(Firework_Rocket_Launch) {
    LOG_INFO("Testing firework rocket launch physics...");
    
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
                "Rocket initial state should be Launched");
    
    Vector3 initialPos = rocket.getPosition();
    TEST_ASSERT(initialPos.y < 0.0f, "Initial position should be below");
    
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
    
    TEST_ASSERT(exploded, "Rocket should have exploded");
    TEST_ASSERT(frameCount > 10, "Explosion should not happen too early");
    
    LOG_INFO(std::string("Rocket exploded after ") + std::to_string(frameCount) + " frames");
    
    return true;
}

TEST(Firework_Type_Explosions) {
    LOG_INFO("Testing various firework type explosions...");
    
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
        
        LOG_INFO(std::string("Type ") + std::to_string(static_cast<int>(type)) + 
                 ": " + std::to_string(afterParticles - initialParticles) + " particles created");
        
        TEST_ASSERT(afterParticles > initialParticles, "Particles should be created after explosion");
    }
    
    return true;
}

TEST(Firework_Manager) {
    LOG_INFO("Testing firework manager...");
    
    const size_t maxRockets = 5;
    FireworkManager manager(maxRockets);
    ParticlePool pool(1000);
    
    TEST_ASSERT_EQUAL(0, manager.getActiveCount(), "Initial active rockets should be 0");
    
    for (size_t i = 0; i < maxRockets; ++i) {
        FireworkConfig config;
        config.launchPosition = Vector3(static_cast<float>(i), -5.0f, 0.0f);
        config.targetPosition = Vector3(static_cast<float>(i), 5.0f, 0.0f);
        
        bool success = manager.createFirework(config);
        TEST_ASSERT(success, "Failed to create rocket");
    }
    
    TEST_ASSERT_EQUAL(maxRockets, manager.getActiveCount(), "All rockets should be created");
    
    FireworkConfig overflowConfig;
    bool overflow = manager.createFirework(overflowConfig);
    TEST_ASSERT(!overflow, "Should return false when at maximum");
    
    for (int frame = 0; frame < 100; ++frame) {
        manager.update(0.1f, pool);
    }
    
    const auto& rockets = manager.getRockets();
    for (const auto& rocket : rockets) {
        TEST_ASSERT(rocket.getState() == FireworkRocket::State::Done, 
                    "All rockets should be done after long update");
    }
    
    manager.clear();
    TEST_ASSERT_EQUAL(0, manager.getActiveCount(), "Active count should be 0 after clear");
    
    return true;
}

TEST(Random_Launch_Logic) {
    LOG_INFO("Testing random launch logic...");
    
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
    
    TEST_ASSERT_EQUAL(10, manager.getActiveCount(), "Should create 10 random fireworks");
    
    bool hasVariationX = false;
    bool hasVariationY = false;
    bool hasVariationZ = false;
    
    for (size_t i = 1; i < positions.size(); ++i) {
        if (std::abs(positions[i].x - positions[i-1].x) > 0.1f) hasVariationX = true;
        if (std::abs(positions[i].y - positions[i-1].y) > 0.1f) hasVariationY = true;
        if (std::abs(positions[i].z - positions[i-1].z) > 0.1f) hasVariationZ = true;
    }
    
    TEST_ASSERT(hasVariationX, "X coordinates should have variation");
    TEST_ASSERT(hasVariationY, "Y coordinates should have variation");
    TEST_ASSERT(hasVariationZ, "Z coordinates should have variation");
    
    return true;
}

TEST_CATEGORY(Performance_Concurrency)

TEST(Many_Particles_Rendering) {
    LOG_INFO("Testing many particles (1000+) rendering performance...");
    
    GLFWContext ctx;
    TEST_ASSERT(ctx.init(1280, 720, "Performance Test"), "GLFW context initialization failed");
    glfwSwapInterval(0);
    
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
    
    TEST_ASSERT_EQUAL(particleCount, pool.getActiveCount(), "Should create all particles");
    
    printMemoryInfo("After particle creation");
    
    Renderer renderer;
    TEST_ASSERT(renderer.init(1280, 720), "Renderer initialization failed");
    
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
        
        glfwSwapBuffers(ctx.window);
        glfwPollEvents();
        
        double end = glfwGetTime();
        totalTime += (end - start);
    }
    
    double avgFrameTime = totalTime / testFrames * 1000.0;
    double fps = 1000.0 / avgFrameTime;
    
    LOG_INFO(std::string("Average frame time: ") + std::to_string(avgFrameTime).substr(0, 5) + " ms");
    LOG_INFO(std::string("Average FPS: ") + std::to_string(fps).substr(0, 5));
    
    TEST_ASSERT(ctx.checkError("after test") == GL_NO_ERROR, "OpenGL error after rendering test");
    
    renderer.cleanup();
    
    printMemoryInfo("After test");
    
    TEST_ASSERT(fps > 30.0, "FPS should be above 30");
    
    return true;
}

TEST(Continuous_Launch_Memory) {
    LOG_INFO("Testing memory usage during 30 continuous launches...");
    
    GLFWContext ctx;
    TEST_ASSERT(ctx.init(800, 600, "Memory Test"), "GLFW context initialization failed");
    
    const size_t maxParticles = 10000;
    ParticlePool pool(maxParticles);
    FireworkManager manager(10);
    Renderer renderer;
    
    TEST_ASSERT(renderer.init(800, 600), "Renderer initialization failed");
    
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
    
    printMemoryInfo("Test start");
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
            
            glfwSwapBuffers(ctx.window);
            glfwPollEvents();
        }
        
        if (launch % 5 == 0) {
            double currentMem = TestFramework::instance().getMemoryUsageMB();
            memReadings.push_back(currentMem);
            LOG_INFO(std::string("After ") + std::to_string(launch + 1) + 
                     " launches: " + std::to_string(currentMem).substr(0, 5) + " MB");
        }
    }
    
    double finalMem = TestFramework::instance().getMemoryUsageMB();
    double memDiff = finalMem - initialMem;
    
    LOG_INFO(std::string("Initial memory: ") + std::to_string(initialMem).substr(0, 5) + " MB");
    LOG_INFO(std::string("Final memory: ") + std::to_string(finalMem).substr(0, 5) + " MB");
    LOG_INFO(std::string("Memory difference: ") + std::to_string(memDiff).substr(0, 5) + " MB");
    
    pool.clear();
    manager.clear();
    renderer.cleanup();
    
    printMemoryInfo("After cleanup");
    
    TEST_ASSERT(ctx.checkError("after test") == GL_NO_ERROR, "OpenGL error after test");
    
    TEST_ASSERT(memDiff < 50.0, "Memory growth should not exceed 50 MB");
    
    return true;
}

TEST(Long_Run_Stability) {
    LOG_INFO("Testing long running stability...");
    
    GLFWContext ctx;
    TEST_ASSERT(ctx.init(800, 600, "Stability Test"), "GLFW context initialization failed");
    glfwSwapInterval(0);
    
    ParticlePool pool(5000);
    FireworkManager manager(5);
    Renderer renderer;
    
    TEST_ASSERT(renderer.init(800, 600), "Renderer initialization failed");
    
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
        
        glfwSwapBuffers(ctx.window);
        glfwPollEvents();
        
        GLenum err = ctx.checkError("during frame");
        if (err != GL_NO_ERROR) {
            LOG_ERROR(std::string("OpenGL error at frame ") + std::to_string(frame));
            TEST_ASSERT(false, "OpenGL error during execution");
        }
        
        double frameEndTime = glfwGetTime();
        double frameTime = (frameEndTime - frameStartTime) * 1000.0;
        double currentFPS = 1000.0 / frameTime;
        
        minFPS = std::min(minFPS, currentFPS);
        maxFPS = std::max(maxFPS, currentFPS);
        totalFPS += currentFPS;
    }
    
    double avgFPS = totalFPS / totalFrames;
    
    LOG_INFO(std::string("Ran ") + std::to_string(totalFrames) + " frames");
    LOG_INFO(std::string("Average FPS: ") + std::to_string(avgFPS).substr(0, 5));
    LOG_INFO(std::string("Minimum FPS: ") + std::to_string(minFPS).substr(0, 5));
    LOG_INFO(std::string("Maximum FPS: ") + std::to_string(maxFPS).substr(0, 5));
    
    pool.clear();
    manager.clear();
    renderer.cleanup();
    
    TEST_ASSERT(minFPS > 20.0, "Minimum FPS should be above 20");
    
    return true;
}

TEST_CATEGORY(Exception_Boundary)

TEST(Window_Resize) {
    LOG_INFO("Testing window resize...");
    
    GLFWContext ctx;
    TEST_ASSERT(ctx.init(800, 600, "Resize Test"), "GLFW context initialization failed");
    
    Renderer renderer;
    TEST_ASSERT(renderer.init(800, 600), "Renderer initialization failed");
    
    glViewport(0, 0, 800, 600);
    
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    TEST_ASSERT_EQUAL(800, viewport[2], "Initial viewport width incorrect");
    TEST_ASSERT_EQUAL(600, viewport[3], "Initial viewport height incorrect");
    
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
        glfwSwapBuffers(ctx.window);
        
        GLenum err = ctx.checkError("after resize");
        std::ostringstream oss;
        oss << "Error when resizing to " << w << "x" << h;
        TEST_ASSERT(err == GL_NO_ERROR, oss.str());
        
        LOG_INFO(std::string("Resized to ") + std::to_string(w) + "x" + std::to_string(h) + " - OK");
    }
    
    renderer.cleanup();
    
    return true;
}

TEST(Rapid_Continuous_Clicks) {
    LOG_INFO("Testing rapid continuous firework launches...");
    
    GLFWContext ctx;
    TEST_ASSERT(ctx.init(800, 600, "Rapid Click Test"), "GLFW context initialization failed");
    
    const size_t maxParticles = 10000;
    ParticlePool pool(maxParticles);
    FireworkManager manager(20);
    Renderer renderer;
    
    TEST_ASSERT(renderer.init(800, 600), "Renderer initialization failed");
    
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
    
    LOG_INFO(std::string("Rapid launching ") + std::to_string(rapidLaunches) + " fireworks...");
    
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
    
    LOG_INFO("Updating and rendering...");
    
    for (int frame = 0; frame < 300; ++frame) {
        manager.update(0.016f, pool);
        pool.update(0.016f);
        
        renderer.clear(Color(0.03f, 0.03f, 0.08f, 1.0f));
        
        auto activeParticles = pool.getActiveParticles();
        renderer.renderTrails(activeParticles, viewMatrix, projMatrix);
        renderer.renderParticles(activeParticles, viewMatrix, projMatrix);
        
        glfwSwapBuffers(ctx.window);
        glfwPollEvents();
        
        GLenum err = ctx.checkError("during frame");
        if (err != GL_NO_ERROR) {
            LOG_ERROR(std::string("OpenGL error at frame ") + std::to_string(frame));
            TEST_ASSERT(false, "OpenGL error during rapid launch test");
        }
    }
    
    LOG_INFO("Test completed without crash");
    
    pool.clear();
    manager.clear();
    renderer.cleanup();
    
    TEST_ASSERT(ctx.checkError("after test") == GL_NO_ERROR, "OpenGL error after test");
    
    return true;
}

TEST(Resource_Release) {
    LOG_INFO("Testing resource release process...");
    
    printMemoryInfo("Test start");
    double initialMem = TestFramework::instance().getMemoryUsageMB();
    
    {
        GLFWContext ctx;
        TEST_ASSERT(ctx.init(800, 600, "Cleanup Test"), "GLFW context initialization failed");
        
        {
            ParticlePool pool(5000);
            FireworkManager manager(10);
            Renderer renderer;
            
            TEST_ASSERT(renderer.init(800, 600), "Renderer initialization failed");
            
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
            
            printMemoryInfo("After resource creation");
            
            pool.clear();
            manager.clear();
            renderer.cleanup();
        }
        
        printMemoryInfo("After object destruction");
        
        TEST_ASSERT(ctx.checkError("after cleanup") == GL_NO_ERROR, "OpenGL error after cleanup");
    }
    
    printMemoryInfo("After GLFW termination");
    
    double finalMem = TestFramework::instance().getMemoryUsageMB();
    double memDiff = finalMem - initialMem;
    
    LOG_INFO(std::string("Initial memory: ") + std::to_string(initialMem).substr(0, 5) + " MB");
    LOG_INFO(std::string("Final memory: ") + std::to_string(finalMem).substr(0, 5) + " MB");
    LOG_INFO(std::string("Difference: ") + std::to_string(memDiff).substr(0, 5) + " MB");
    
    return true;
}

TEST(Particle_Pool_Boundary) {
    LOG_INFO("Testing particle pool boundary cases...");
    
    const size_t smallSize = 10;
    ParticlePool pool(smallSize);
    
    TEST_ASSERT_EQUAL(smallSize, pool.getMaxCount(), "Max count incorrect");
    TEST_ASSERT_EQUAL(0, pool.getActiveCount(), "Initial active count incorrect");
    
    ParticleConfig config;
    config.lifeTime = 1.0f;
    
    for (size_t i = 0; i < smallSize; ++i) {
        Particle* p = pool.createParticle(config);
        TEST_ASSERT(p != nullptr, "Failed to create particle");
    }
    
    TEST_ASSERT_EQUAL(smallSize, pool.getActiveCount(), "All particles should be active");
    
    Particle* overflow = pool.createParticle(config);
    TEST_ASSERT(overflow == nullptr, "Should return nullptr when overflowing");
    
    auto active = pool.getActiveParticles();
    TEST_ASSERT_EQUAL(static_cast<size_t>(smallSize), active.size(), "Active list size incorrect");
    
    pool.update(2.0f);
    TEST_ASSERT_EQUAL(0, pool.getActiveCount(), "Should have 0 active after lifetime");
    
    for (size_t i = 0; i < smallSize; ++i) {
        Particle* p = pool.createParticle(config);
        TEST_ASSERT(p != nullptr, "Should be able to recreate particles after recycle");
    }
    
    TEST_ASSERT_EQUAL(smallSize, pool.getActiveCount(), "Count should be correct after recreation");
    
    pool.clear();
    TEST_ASSERT_EQUAL(0, pool.getActiveCount(), "Should be 0 after clear");
    
    for (size_t i = 0; i < smallSize / 2; ++i) {
        pool.createParticle(config);
    }
    
    pool.clear();
    TEST_ASSERT_EQUAL(0, pool.getActiveCount(), "Should be 0 after partial clear");
    
    return true;
}

TEST(Invalid_Parameter_Handling) {
    LOG_INFO("Testing invalid parameter handling...");
    
    Particle particle;
    
    ParticleConfig config;
    config.lifeTime = -1.0f;
    config.position = Vector3(0, 0, 0);
    
    particle.init(config);
    TEST_ASSERT(particle.isAlive, "Should initialize with negative lifetime");
    
    particle.update(0.1f);
    TEST_ASSERT(!particle.isAlive, "Should die immediately with negative lifetime");
    
    ParticlePool pool(100);
    
    config.lifeTime = 0.0f;
    Particle* p = pool.createParticle(config);
    TEST_ASSERT(p != nullptr, "Should create particle with zero lifetime");
    
    pool.update(0.0f);
    pool.update(-0.1f);
    
    Renderer renderer;
    
    TEST_ASSERT(!renderer.init(0, 600), "Should fail with zero width");
    TEST_ASSERT(!renderer.init(800, 0), "Should fail with zero height");
    TEST_ASSERT(!renderer.init(-100, 600), "Should fail with negative width");
    
    return true;
}

int main(int argc, char* argv[]) {
    TestLog::init();
    
    LOG_INFO("========================================");
    LOG_INFO("  FireworkGL Test Suite");
    LOG_INFO("========================================");
    LOG_INFO("");
    
    size_t registeredTests = TestFramework::instance().getTestCount();
    LOG_INFO(std::string("Total tests registered: ") + std::to_string(registeredTests));
    
    if (registeredTests == 0) {
        LOG_ERROR("No tests registered! This may indicate a linker or initialization issue.");
        LOG_ERROR("Check if test macros are being properly executed before main().");
        TestLog::shutdown();
        return 1;
    }
    
    try {
        TestFramework::instance().runAllTests();
    } catch (const std::exception& e) {
        LOG_ERROR(std::string("Unhandled exception in test framework: ") + e.what());
        TestLog::shutdown();
        return 1;
    } catch (...) {
        LOG_ERROR("Unknown unhandled exception in test framework");
        TestLog::shutdown();
        return 1;
    }
    
    LOG_INFO("");
    LOG_INFO("Test execution completed. Check test_output.log for details.");
    LOG_INFO("Press Enter to exit...");
    
    std::cin.ignore();
    
    TestLog::shutdown();
    
    return 0;
}
