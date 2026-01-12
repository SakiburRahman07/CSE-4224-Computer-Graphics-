// Interactive 2D Crane using OpenGL
// Controls:
// - Arrows: Move the crane around
// - R / T:  Rotate the entire crane
// - S / D:  Scale the crane
// - A / Z:  Rotate the boom (arm) up/down
// - Q / E:  Move the hook up/down on the cable
// - W / X:  Rotate the wheels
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
        if (glfwGetKey(window, GLFW_KEY_B)) state = InputState();

        // Clear screen with sky color
        glClearColor(0.85f, 0.90f, 0.92f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        mat4 identity(1.0f);

        // Ground
        drawPart(prog, quad, identity, {0,-0.85f,0}, {2.5f, 0.3f}, 0, {0.35f,0.38f,0.35f});

        // === CRANE HIERARCHICAL TRANSFORM ===
        mat4 crane = translate(identity, vec3(state.pos, 0.0f));
        crane = rotate(crane, radians(state.rot), vec3(0,0,1));
        crane = scale(crane, vec3(state.scale));

        // --- TRUCK BODY ---
        float bodyW = 0.50f, bodyH = 0.12f;
        drawPart(prog, quad, crane, {0.05f, 0.0f, 0}, {bodyW, bodyH}, 0, yellow);
        drawPart(prog, quadLoop, crane, {0.05f, 0.0f, 0}, {bodyW, bodyH}, 0, outline);

        // --- CAB (front cabin) ---
        float cabW = 0.18f, cabH = 0.16f;
        drawPart(prog, quad, crane, {-0.18f, bodyH*0.65f, 0}, {cabW, cabH}, 0, yellow);
        drawPart(prog, quadLoop, crane, {-0.18f, bodyH*0.65f, 0}, {cabW, cabH}, 0, outline);
        
        // Cab window
        drawPart(prog, quad, crane, {-0.16f, bodyH*0.85f, 0}, {cabW*0.6f, cabH*0.45f}, 0, {0.15f,0.25f,0.35f});
        drawPart(prog, quadLoop, crane, {-0.16f, bodyH*0.85f, 0}, {cabW*0.6f, cabH*0.45f}, 0, outline);

        // --- BASE PLATFORM (where boom attaches) ---
        drawPart(prog, quad, crane, {0.12f, bodyH*0.75f, 0}, {0.18f, 0.10f}, 0, darkYellow);
        drawPart(prog, quadLoop, crane, {0.12f, bodyH*0.75f, 0}, {0.18f, 0.10f}, 0, outline);

        // --- BOOM ARM (rotates independently) ---
        mat4 boomBase = translate(crane, vec3(0.12f, bodyH*0.85f, 0.0f));
        boomBase = rotate(boomBase, radians(state.boomAngle), vec3(0,0,1));

        float boomLen = 0.55f, boomH = 0.06f;
        drawPart(prog, quad, boomBase, {boomLen*0.5f, 0, 0}, {boomLen, boomH}, 0, yellow);
        drawPart(prog, quadLoop, boomBase, {boomLen*0.5f, 0, 0}, {boomLen, boomH}, 0, outline);

        // Boom tip details
        drawPart(prog, quad, boomBase, {boomLen + 0.02f, 0, 0}, {0.04f, boomH*0.8f}, 0, darkYellow);

        // --- CABLE AND HOOK (moves independently) ---
        mat4 hookBase = translate(boomBase, vec3(boomLen, 0, 0));
        
        // Cable (vertical line from boom tip)
        drawPart(prog, line, hookBase, {0, 0, 0}, {1.0f, state.hookDrop}, 0, gray);
        
        // Hook at end of cable
        mat4 hookMat = translate(hookBase, vec3(0, -state.hookDrop, 0));
        drawPart(prog, quad, hookMat, {0, 0, 0}, {0.04f, 0.03f}, 0, darkGray);
        drawPart(prog, hook, hookMat, {0, -0.015f, 0}, {1.0f, 1.0f}, 0, darkGray);

        // --- WHEELS (6 wheels: 2 front, 4 rear) ---
        float wheelR = 0.07f;
        float wheelY = -bodyH*0.5f - wheelR*0.5f;

        // Front wheel
        vec2 frontWheel(-0.22f, wheelY);
        drawPart(prog, circle, crane, {frontWheel.x, frontWheel.y, 0}, {wheelR*2, wheelR*2}, 0, black);
        drawPart(prog, circleLoop, crane, {frontWheel.x, frontWheel.y, 0}, {wheelR*2, wheelR*2}, 0, outline);
        drawPart(prog, circle, crane, {frontWheel.x, frontWheel.y, 0}, {wheelR*1.2f, wheelR*1.2f}, 0, gray);
        drawPart(prog, quad, crane, {frontWheel.x, frontWheel.y, 0}, {wheelR*1.5f, wheelR*0.15f}, state.wheelRot, darkGray);
        drawPart(prog, quad, crane, {frontWheel.x, frontWheel.y, 0}, {wheelR*1.5f, wheelR*0.15f}, state.wheelRot+90, darkGray);

        // Rear wheels (4 wheels in dual config)
        float rearX[] = {0.12f, 0.26f};
        for (float rx : rearX) {
            drawPart(prog, circle, crane, {rx, wheelY, 0}, {wheelR*2, wheelR*2}, 0, black);
            drawPart(prog, circleLoop, crane, {rx, wheelY, 0}, {wheelR*2, wheelR*2}, 0, outline);
            drawPart(prog, circle, crane, {rx, wheelY, 0}, {wheelR*1.2f, wheelR*1.2f}, 0, gray);
            drawPart(prog, quad, crane, {rx, wheelY, 0}, {wheelR*1.5f, wheelR*0.15f}, state.wheelRot, darkGray);
            drawPart(prog, quad, crane, {rx, wheelY, 0}, {wheelR*1.5f, wheelR*0.15f}, state.wheelRot+90, darkGray);
        }

        // --- SUPPORT STRUTS (between body and boom base) ---
        drawPart(prog, quad, crane, {0.04f, bodyH*0.38f, 0}, {0.02f, 0.12f}, 15, darkYellow);
        drawPart(prog, quad, crane, {0.20f, bodyH*0.38f, 0}, {0.02f, 0.12f}, -15, darkYellow);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}
