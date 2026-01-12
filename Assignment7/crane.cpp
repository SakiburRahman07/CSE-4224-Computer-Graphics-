// Interactive 2D Crane using OpenGL
// Controls:
// - Arrows: Move the crane around
// - R / T:  Rotate the entire crane
// - S / D:  Scale the crane
// - A / Z:  Rotate the boom (arm) up/down
// - Q / E:  Move the hook up/down on the cable
// - W / X:  Rotate the wheels
// - P:      Pick up / Load cargo (when hook is near box)
// - O:      Drop / Unload cargo
// - B:      Reset to base position
// - Esc:    Quit the application

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <cmath>
#include <algorithm>

using namespace std;
using namespace glm;

// Basic mesh data for OpenGL
struct Mesh {
    GLuint vao = 0;
    GLuint vbo = 0;
    GLsizei vertexCount = 0;
    GLenum drawMode = GL_TRIANGLES;
};

// Keeps track of the crane's current state
struct InputState {
    vec2 pos{ 0.0f, -0.25f };
    float rot = 0.0f;
    float scale = 1.0f;
    float wheelRot = 0.0f;
    float boomAngle = 35.0f;    // Boom rotation angle
    float hookDrop = 0.3f;      // How far the hook has dropped
};

// Cargo state
struct CargoState {
    vec2 pos{ 0.6f, -0.56f };   // Box position on ground
    bool loaded = false;        // Is cargo attached to hook?
};

// Reads a text file into a string
string readFile(const string& path) {
    ifstream file(path);
    stringstream ss;
    if (file) ss << file.rdbuf();
    return ss.str();
}

// Compiles a single shader
GLuint compileShader(GLenum type, const string& source) {
    GLuint shader = glCreateShader(type);
    const char* src = source.c_str();
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);
    
    GLint success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        char log[512];
        glGetShaderInfoLog(shader, 512, nullptr, log);
        cout << "Shader Compilation Error:\n" << log << endl;
    }
    return shader;
}

// Loads and links the vertex and fragment shaders
GLuint createShaderProgram(const string& vertPath, const string& fragPath) {
    string vertCode = readFile(vertPath);
    string fragCode = readFile(fragPath);
    
    if (vertCode.empty()) { vertCode = readFile("../" + vertPath); fragCode = readFile("../" + fragPath); }
    if (vertCode.empty()) { vertCode = readFile("../../" + vertPath); fragCode = readFile("../../" + fragPath); }
    
    if (vertCode.empty() || fragCode.empty()) {
        cout << "Error: Could not find shader files." << endl;
        exit(-1);
    }

    GLuint prog = glCreateProgram();
    GLuint vs = compileShader(GL_VERTEX_SHADER, vertCode);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fragCode);

    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);

    glDeleteShader(vs);
    glDeleteShader(fs);
    return prog;
}

// Creates VAO and VBO for a given set of 2D vertices
Mesh createMesh(const vector<float>& vertices, GLenum drawMode) {
    Mesh mesh;
    mesh.drawMode = drawMode;
    mesh.vertexCount = static_cast<GLsizei>(vertices.size() / 2);

    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &mesh.vbo);

    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    glBindVertexArray(0);
    return mesh;
}

// Helper to draw a single part with its own local transformations
void drawPart(GLuint prog, const Mesh& mesh, mat4 parentMat, 
              vec3 pos, vec2 scaleFactor, float rotDeg, 
              vec3 color, vec3 color2 = vec3(0.0f), float alpha = 1.0f, float gradient = 0.0f) 
{
    mat4 model = translate(parentMat, pos);
    model = rotate(model, radians(rotDeg), vec3(0.0f, 0.0f, 1.0f));
    model = scale(model, vec3(scaleFactor, 1.0f));

    glUniformMatrix4fv(glGetUniformLocation(prog, "uTransform"), 1, GL_FALSE, value_ptr(model));
    glUniform3fv(glGetUniformLocation(prog, "uColor"), 1, value_ptr(color));
    glUniform3fv(glGetUniformLocation(prog, "uColor2"), 1, value_ptr(color2));
    glUniform1f(glGetUniformLocation(prog, "uAlpha"), alpha);
    glUniform1f(glGetUniformLocation(prog, "uGradient"), gradient);

    glBindVertexArray(mesh.vao);
    glDrawArrays(mesh.drawMode, 0, mesh.vertexCount);
}

int main() {
    if (!glfwInit()) return -1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(900, 650, "Interactive 2D Crane", nullptr, nullptr);
    if (!window) { glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) return -1;

    glViewport(0, 0, 900, 650);
    glfwSetFramebufferSizeCallback(window, [](GLFWwindow*, int w, int h) { glViewport(0, 0, w, h); });

    GLuint prog = createShaderProgram("shaders/crane2d.vert", "shaders/crane2d.frag");
    glUseProgram(prog);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glLineWidth(2.0f);

    // Create primitive meshes
    Mesh quad = createMesh({ -0.5f,-0.5f,  0.5f,-0.5f,  0.5f, 0.5f, -0.5f,-0.5f,  0.5f, 0.5f, -0.5f, 0.5f }, GL_TRIANGLES);
    Mesh quadLoop = createMesh({ -0.5f,-0.5f,  0.5f,-0.5f,  0.5f, 0.5f, -0.5f, 0.5f }, GL_LINE_LOOP);
    Mesh tri = createMesh({ -0.5f,-0.5f, -0.5f, 0.5f,  0.5f, 0.0f }, GL_TRIANGLES);
    Mesh line = createMesh({ 0.0f, 0.0f, 0.0f, -1.0f }, GL_LINES);

    // Circle mesh for wheels
    vector<float> circleVerts;
    const int segments = 32;
    for (int i = 0; i < segments; ++i) {
        float a = (float)i / segments * 6.283185f;
        circleVerts.push_back(cos(a) * 0.5f);
        circleVerts.push_back(sin(a) * 0.5f);
    }
    Mesh circleLoop = createMesh(circleVerts, GL_LINE_LOOP);
    circleVerts.push_back(circleVerts[0]); circleVerts.push_back(circleVerts[1]); 
    circleVerts.insert(circleVerts.begin(), { 0.0f, 0.0f });
    Mesh circle = createMesh(circleVerts, GL_TRIANGLE_FAN);

    // Hook shape (like a curved hook)
    Mesh hook = createMesh({ 0.0f, 0.0f,  0.03f,-0.04f,  0.05f,-0.08f,  0.04f,-0.10f,  0.0f,-0.08f, -0.02f,-0.05f }, GL_LINE_STRIP);

    // Define colors
    vec3 yellow(0.95f, 0.78f, 0.15f);
    vec3 darkYellow(0.80f, 0.65f, 0.10f);
    vec3 black(0.08f, 0.08f, 0.08f);
    vec3 darkGray(0.15f, 0.15f, 0.15f);
    vec3 gray(0.35f, 0.35f, 0.35f);
    vec3 outline(0.05f, 0.05f, 0.05f);

    InputState state;
    CargoState cargo;
    bool pKeyWasPressed = false, oKeyWasPressed = false; // For single press detection
    float lastTime = (float)glfwGetTime();

    while (!glfwWindowShouldClose(window)) {
        float now = (float)glfwGetTime();
        float dt = now - lastTime;
        lastTime = now;

        if (glfwGetKey(window, GLFW_KEY_ESCAPE)) glfwSetWindowShouldClose(window, true);
        
        // Movement
        if (glfwGetKey(window, GLFW_KEY_LEFT))  state.pos.x -= 0.5f * dt;
        if (glfwGetKey(window, GLFW_KEY_RIGHT)) state.pos.x += 0.5f * dt;
        if (glfwGetKey(window, GLFW_KEY_UP))    state.pos.y += 0.5f * dt;
        if (glfwGetKey(window, GLFW_KEY_DOWN))  state.pos.y -= 0.5f * dt;
        
        // Rotation and Scaling of entire crane
        if (glfwGetKey(window, GLFW_KEY_R)) state.rot += 60.0f * dt;
        if (glfwGetKey(window, GLFW_KEY_T)) state.rot -= 60.0f * dt;
        if (glfwGetKey(window, GLFW_KEY_S)) state.scale -= 0.5f * dt;
        if (glfwGetKey(window, GLFW_KEY_D)) state.scale += 0.5f * dt;
        state.scale = std::clamp(state.scale, 0.3f, 2.0f);

        // Boom control (individual part)
        if (glfwGetKey(window, GLFW_KEY_A)) state.boomAngle += 40.0f * dt;
        if (glfwGetKey(window, GLFW_KEY_Z)) state.boomAngle -= 40.0f * dt;
        state.boomAngle = std::clamp(state.boomAngle, 15.0f, 70.0f);

        // Hook drop control (individual part)
        if (glfwGetKey(window, GLFW_KEY_Q)) state.hookDrop -= 0.3f * dt;
        if (glfwGetKey(window, GLFW_KEY_E)) state.hookDrop += 0.3f * dt;
        state.hookDrop = std::clamp(state.hookDrop, 0.1f, 0.6f);

        // Wheel rotation
        if (glfwGetKey(window, GLFW_KEY_W)) state.wheelRot += 180.0f * dt;
        if (glfwGetKey(window, GLFW_KEY_X)) state.wheelRot -= 180.0f * dt;

        // Reset
        if (glfwGetKey(window, GLFW_KEY_B)) { state = InputState(); cargo = CargoState(); }

        // Clear screen with gradient sky
        glClearColor(0.55f, 0.78f, 0.95f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        mat4 identity(1.0f);

        // Sky gradient background
        drawPart(prog, quad, identity, {0, 0.3f, 0}, {3.0f, 1.5f}, 0, {0.45f,0.70f,0.92f}, {0.85f,0.92f,0.98f}, 1.0f, 1.0f);

        // Ground with grass texture feel
        drawPart(prog, quad, identity, {0,-0.78f,0}, {3.0f, 0.5f}, 0, {0.28f,0.45f,0.25f}, {0.35f,0.52f,0.30f}, 1.0f, 0.5f);
        drawPart(prog, quad, identity, {0,-0.95f,0}, {3.0f, 0.15f}, 0, {0.22f,0.18f,0.14f}); // Dirt edge

        // === CRANE HIERARCHICAL TRANSFORM ===
        mat4 crane = translate(identity, vec3(state.pos, 0.0f));
        crane = rotate(crane, radians(state.rot), vec3(0,0,1));
        crane = scale(crane, vec3(state.scale));

        // Shadow beneath crane
        drawPart(prog, quad, crane, {0.05f, -0.18f, 0}, {0.65f, 0.04f}, 0, {0.1f,0.1f,0.1f}, vec3(0), 0.3f);

        // --- TRUCK BODY (with gradient) ---
        float bodyW = 0.52f, bodyH = 0.13f;
        drawPart(prog, quad, crane, {0.05f, 0.0f, 0}, {bodyW, bodyH}, 0, yellow, {0.98f,0.85f,0.20f}, 1.0f, 0.8f);
        drawPart(prog, quadLoop, crane, {0.05f, 0.0f, 0}, {bodyW, bodyH}, 0, outline);
        // Body highlight strip
        drawPart(prog, quad, crane, {0.05f, bodyH*0.35f, 0}, {bodyW*0.95f, 0.015f}, 0, {1.0f,0.95f,0.5f});

        // --- CAB (front cabin with gradient) ---
        float cabW = 0.20f, cabH = 0.18f;
        drawPart(prog, quad, crane, {-0.17f, bodyH*0.70f, 0}, {cabW, cabH}, 0, yellow, {0.98f,0.88f,0.25f}, 1.0f, 0.6f);
        drawPart(prog, quadLoop, crane, {-0.17f, bodyH*0.70f, 0}, {cabW, cabH}, 0, outline);
        
        // Cab window (glass effect)
        drawPart(prog, quad, crane, {-0.15f, bodyH*0.95f, 0}, {cabW*0.65f, cabH*0.50f}, 0, {0.3f,0.5f,0.7f}, {0.5f,0.7f,0.85f}, 0.85f, 0.5f);
        drawPart(prog, quadLoop, crane, {-0.15f, bodyH*0.95f, 0}, {cabW*0.65f, cabH*0.50f}, 0, outline);
        // Window glare
        drawPart(prog, quad, crane, {-0.17f, bodyH*1.05f, 0}, {cabW*0.25f, cabH*0.12f}, -15, {1.0f,1.0f,1.0f}, vec3(0), 0.4f);

        // --- BASE PLATFORM (turntable) ---
        drawPart(prog, quad, crane, {0.14f, bodyH*0.78f, 0}, {0.20f, 0.12f}, 0, darkYellow, yellow, 1.0f, 0.5f);
        drawPart(prog, quadLoop, crane, {0.14f, bodyH*0.78f, 0}, {0.20f, 0.12f}, 0, outline);

        // --- BOOM ARM (rotates independently) ---
        mat4 boomBase = translate(crane, vec3(0.14f, bodyH*0.90f, 0.0f));
        boomBase = rotate(boomBase, radians(state.boomAngle), vec3(0,0,1));

        float boomLen = 0.58f, boomH = 0.065f;
        // Boom main body with gradient
        drawPart(prog, quad, boomBase, {boomLen*0.5f, 0, 0}, {boomLen, boomH}, 0, yellow, {1.0f,0.92f,0.35f}, 1.0f, 0.6f);
        drawPart(prog, quadLoop, boomBase, {boomLen*0.5f, 0, 0}, {boomLen, boomH}, 0, outline);
        // Boom center stripe (lattice pattern hint)
        drawPart(prog, quad, boomBase, {boomLen*0.5f, 0, 0}, {boomLen*0.92f, boomH*0.25f}, 0, darkYellow);

        // Boom tip pulley
        drawPart(prog, circle, boomBase, {boomLen + 0.015f, 0, 0}, {0.04f, 0.04f}, 0, darkGray);
        drawPart(prog, circleLoop, boomBase, {boomLen + 0.015f, 0, 0}, {0.04f, 0.04f}, 0, outline);

        // --- CABLE AND HOOK (moves independently) ---
        mat4 hookBase = translate(boomBase, vec3(boomLen + 0.015f, 0, 0));
        
        // Cable
        drawPart(prog, line, hookBase, {0, 0, 0}, {1.0f, state.hookDrop}, 0, {0.2f,0.2f,0.22f});
        
        // Hook block at end of cable
        mat4 hookMat = translate(hookBase, vec3(0, -state.hookDrop, 0));
        drawPart(prog, quad, hookMat, {0, 0, 0}, {0.045f, 0.035f}, 0, darkGray);
        drawPart(prog, quadLoop, hookMat, {0, 0, 0}, {0.045f, 0.035f}, 0, outline);
        drawPart(prog, hook, hookMat, {0, -0.018f, 0}, {1.2f, 1.2f}, 0, {0.25f,0.25f,0.28f});

        // Calculate hook world position for cargo interaction
        // Use the actual transform to get accurate position
        float boomRad = radians(state.boomAngle);
        float boomTipX = 0.14f + (boomLen + 0.015f) * cos(boomRad);
        float boomTipY = bodyH * 0.90f + (boomLen + 0.015f) * sin(boomRad);
        vec2 hookWorld;
        hookWorld.x = state.pos.x + boomTipX * state.scale;
        hookWorld.y = state.pos.y + (boomTipY - state.hookDrop) * state.scale;

        // --- CARGO LOADING/UNLOADING LOGIC ---
        float pickupDist = 0.20f; // Distance threshold to pick up (increased for easier pickup)
        bool pKeyPressed = glfwGetKey(window, GLFW_KEY_P) == GLFW_PRESS;
        bool oKeyPressed = glfwGetKey(window, GLFW_KEY_O) == GLFW_PRESS;

        // P key: Load cargo if hook is near and cargo not loaded
        if (pKeyPressed && !pKeyWasPressed && !cargo.loaded) {
            float dist = length(hookWorld - cargo.pos);
            if (dist < pickupDist) cargo.loaded = true;
        }
        // O key: Unload/drop cargo at current hook position
        if (oKeyPressed && !oKeyWasPressed && cargo.loaded) {
            cargo.pos = hookWorld;
            cargo.pos.y = -0.56f; // Drop to ground level
            cargo.loaded = false;
        }
        pKeyWasPressed = pKeyPressed;
        oKeyWasPressed = oKeyPressed;

        // --- WHEELS (enhanced with better details) ---
        float wheelR = 0.075f;
        float wheelY = -bodyH*0.5f - wheelR*0.45f;

        // Draw wheel helper lambda
        auto drawWheel = [&](float wx) {
            // Tire (outer)
            drawPart(prog, circle, crane, {wx, wheelY, 0}, {wheelR*2.1f, wheelR*2.1f}, 0, {0.12f,0.12f,0.12f});
            drawPart(prog, circleLoop, crane, {wx, wheelY, 0}, {wheelR*2.1f, wheelR*2.1f}, 0, outline);
            // Tire tread ring
            drawPart(prog, circleLoop, crane, {wx, wheelY, 0}, {wheelR*1.85f, wheelR*1.85f}, 0, {0.08f,0.08f,0.08f});
            // Rim (metallic look)
            drawPart(prog, circle, crane, {wx, wheelY, 0}, {wheelR*1.25f, wheelR*1.25f}, 0, {0.55f,0.55f,0.58f});
            drawPart(prog, circleLoop, crane, {wx, wheelY, 0}, {wheelR*1.25f, wheelR*1.25f}, 0, {0.35f,0.35f,0.38f});
            // Hub cap
            drawPart(prog, circle, crane, {wx, wheelY, 0}, {wheelR*0.5f, wheelR*0.5f}, 0, {0.70f,0.70f,0.72f});
            // Spokes (rotate with wheel)
            drawPart(prog, quad, crane, {wx, wheelY, 0}, {wheelR*1.1f, wheelR*0.12f}, state.wheelRot, {0.45f,0.45f,0.48f});
            drawPart(prog, quad, crane, {wx, wheelY, 0}, {wheelR*1.1f, wheelR*0.12f}, state.wheelRot+90, {0.45f,0.45f,0.48f});
        };

        // Front wheel
        drawWheel(-0.22f);
        // Rear wheels (dual axle)
        drawWheel(0.13f);
        drawWheel(0.27f);

        // --- SUPPORT STRUTS ---
        drawPart(prog, quad, crane, {0.06f, bodyH*0.40f, 0}, {0.025f, 0.14f}, 12, darkYellow);
        drawPart(prog, quad, crane, {0.22f, bodyH*0.40f, 0}, {0.025f, 0.14f}, -12, darkYellow);
        
        // Exhaust pipe on cab
        drawPart(prog, quad, crane, {-0.08f, bodyH*1.35f, 0}, {0.02f, 0.10f}, 0, {0.25f,0.25f,0.28f});
        drawPart(prog, quadLoop, crane, {-0.08f, bodyH*1.35f, 0}, {0.02f, 0.10f}, 0, outline);

        // --- CARGO BOX ---
        vec3 crateColor(0.6f, 0.35f, 0.18f);
        vec3 crateStripe(0.5f, 0.28f, 0.12f);
        if (cargo.loaded) {
            // Draw attached to hook
            drawPart(prog, quad, hookMat, {0, -0.08f, 0}, {0.10f, 0.07f}, 0, crateColor);
            drawPart(prog, quadLoop, hookMat, {0, -0.08f, 0}, {0.10f, 0.07f}, 0, outline);
            drawPart(prog, quad, hookMat, {0, -0.08f, 0}, {0.08f, 0.012f}, 0, crateStripe);
        } else {
            // Draw on ground
            drawPart(prog, quad, identity, {cargo.pos.x, cargo.pos.y, 0}, {0.10f, 0.07f}, 0, crateColor);
            drawPart(prog, quadLoop, identity, {cargo.pos.x, cargo.pos.y, 0}, {0.10f, 0.07f}, 0, outline);
            drawPart(prog, quad, identity, {cargo.pos.x, cargo.pos.y, 0}, {0.08f, 0.012f}, 0, crateStripe);
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}
