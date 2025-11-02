#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <cmath>
void buildSmoothBuffers();  
void buildFlatBuffers();

struct Vertex {
    glm::vec3 pos;
    glm::vec3 normal;
};

struct Triangle {
    unsigned int a, b, c;
    glm::vec3 faceN;
};

std::vector<glm::vec3> positions;
std::vector<Triangle> tris;
std::vector<Vertex> vertices;
std::vector<unsigned int> indices;

float camTheta = 0.0f;
float camR = 3.0f;
float camH = 1.0f;

bool usePerspective = true;
int shadingMode = 0; // 0 = No light, 1 = Gouraud, 2 = Phong

unsigned int VAO, VBO, EBO;
unsigned int shaderProgram;
// ===== Load SMF model =====
void loadSMF(const std::string& filename) {
    positions.clear();
    tris.clear();

    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cerr << "Error: Cannot open SMF file " << filename << std::endl;
        exit(1);
    }

    std::string type;
    float x, y, z;
    int a, b, c;

    while (file >> type) {
        if (type == "v") {
            file >> x >> y >> z;
            positions.push_back(glm::vec3(x, y, z));
        }
        else if (type == "f") {
            file >> a >> b >> c;
            tris.push_back({ (unsigned)a - 1, (unsigned)b - 1, (unsigned)c - 1, glm::vec3(0) });
        }
    }

    for (auto& t : tris) {
        glm::vec3 A = positions[t.a];
        glm::vec3 B = positions[t.b];
        glm::vec3 C = positions[t.c];
        t.faceN = glm::normalize(glm::cross(B - A, C - A));
    }
}

// ===== Create flat-shaded buffers =====
void buildFlatBuffers() {
    vertices.clear();
    indices.clear();

    for (auto& t : tris) {
        glm::vec3 n = glm::abs(glm::normalize(t.faceN));

        vertices.push_back({ positions[t.a], n });
        vertices.push_back({ positions[t.b], n });
        vertices.push_back({ positions[t.c], n });

        indices.push_back(indices.size());
        indices.push_back(indices.size());
        indices.push_back(indices.size());
    }

    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glGenBuffers(1, &EBO);

    glBindVertexArray(VAO);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);
}
// ===== Shader sources (flat shading) =====
const char* vertexShaderSource = R"(
#version 330 core

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;

uniform mat4 uM;
uniform mat4 uV;
uniform mat4 uP;
uniform int shadingMode; // 0 = no light, 1 = Gouraud, 2 = Phong

out vec3 FragPos;
out vec3 Normal;
out vec3 GouraudColor;

vec3 lightPos = vec3(3.0, 3.0, 3.0);
vec3 lightColor = vec3(1.0, 1.0, 1.0);

void main()
{
    vec4 worldPos = uM * vec4(aPos, 1.0);
    FragPos = vec3(worldPos);
    Normal = mat3(transpose(inverse(uM))) * aNormal;

    if (shadingMode == 1) { // Gouraud shading
        vec3 norm = normalize(Normal);
        vec3 lightDir = normalize(lightPos - FragPos);
        float diff = max(dot(norm, lightDir), 0.0);
        GouraudColor = diff * lightColor;
    }

    gl_Position = uP * uV * worldPos;
}
)";

const char* fragmentShaderSource = R"(
#version 330 core

in vec3 FragPos;
in vec3 Normal;
in vec3 GouraudColor;

uniform int shadingMode;

out vec4 FragColor;

vec3 lightPos = vec3(3.0, 3.0, 3.0);
vec3 lightColor = vec3(1.0, 1.0, 1.0);

void main()
{
    if (shadingMode == 0) {
        FragColor = vec4(abs(Normal), 1.0);
    }
    else if (shadingMode == 1) { // Gouraud shading
        FragColor = vec4(GouraudColor, 1.0);
    }
    else if (shadingMode == 2) { // Phong shading
        vec3 norm = normalize(Normal);
        vec3 lightDir = normalize(lightPos - FragPos);
        float diff = max(dot(norm, lightDir), 0.0);
        vec3 phongColor = diff * lightColor;
        FragColor = vec4(phongColor, 1.0);
    }
}
)";

// ===== Компиляция шейдера =====
unsigned int compileShader(unsigned int type, const char* source) {
    unsigned int shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);

    int success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        char infoLog[512];
        glGetShaderInfoLog(shader, 512, NULL, infoLog);
        std::cerr << "Shader Error:\n" << infoLog << std::endl;
    }
    return shader;
}

// ===== Создание shader program =====
unsigned int createShaderProgram(const char* vs, const char* fs) {
    unsigned int vertexShader = compileShader(GL_VERTEX_SHADER, vs);
    unsigned int fragmentShader = compileShader(GL_FRAGMENT_SHADER, fs);

    unsigned int program = glCreateProgram();
    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glLinkProgram(program);

    int success;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (!success) {
        char infoLog[512];
        glGetProgramInfoLog(program, 512, NULL, infoLog);
        std::cerr << "Program Linking Error:\n" << infoLog << std::endl;
    }

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    return program;
}
// ===== Camera: View Matrix (LookAt) =====
glm::mat4 getViewMatrix() {
    float x = camR * cos(camTheta);
    float y = camR * sin(camTheta);
    float z = camH;
    glm::vec3 eye = glm::vec3(x, y, z);
    glm::vec3 center = glm::vec3(0.0f, 0.0f, 0.0f);
    glm::vec3 up = glm::vec3(0.0f, 0.0f, 1.0f);
    return glm::lookAt(eye, center, up);
}

// ===== Projection Matrix =====
glm::mat4 getProjectionMatrix(float width, float height) {
    if (usePerspective) {
        return glm::perspective(glm::radians(60.0f), width / height, 0.1f, 100.0f);
    }
    else {
        float orthoSize = 2.0f;
        return glm::ortho(-orthoSize, orthoSize, -orthoSize, orthoSize, -10.0f, 100.0f);
    }
}
void drawScene() {
    glClearColor(0.1f, 0.1f, 0.15f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glUseProgram(shaderProgram);

    glm::mat4 M = glm::mat4(1.0f);
    glm::mat4 V = getViewMatrix();
    glm::mat4 P = getProjectionMatrix(800, 600);

    glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "uM"), 1, GL_FALSE, glm::value_ptr(M));
    glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "uV"), 1, GL_FALSE, glm::value_ptr(V));
    glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "uP"), 1, GL_FALSE, glm::value_ptr(P));

    glUniform1i(glGetUniformLocation(shaderProgram, "shadingMode"), shadingMode);

    glBindVertexArray(VAO);
    glDrawElements(GL_TRIANGLES, indices.size(), GL_UNSIGNED_INT, 0);
}
void processInput(GLFWwindow* window) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS) camTheta -= 0.02f;
    if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) camTheta += 0.02f;
    if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS) camH += 0.02f;
    if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS) camH -= 0.02f;
    if (glfwGetKey(window, GLFW_KEY_EQUAL) == GLFW_PRESS) camR -= 0.05f;
    if (glfwGetKey(window, GLFW_KEY_MINUS) == GLFW_PRESS) camR += 0.05f;

    if (glfwGetKey(window, GLFW_KEY_P) == GLFW_PRESS) usePerspective = !usePerspective;
    
    // Переключение flat shading
    if (glfwGetKey(window, GLFW_KEY_F) == GLFW_PRESS) {
    buildFlatBuffers();
 }
    // Переключение smooth shading
    if (glfwGetKey(window, GLFW_KEY_G) == GLFW_PRESS) {
    buildSmoothBuffers();
 }

// Переключение shading mode
   if (glfwGetKey(window, GLFW_KEY_1) == GLFW_PRESS) shadingMode = 0; // No lighting
   if (glfwGetKey(window, GLFW_KEY_2) == GLFW_PRESS) shadingMode = 1; // Gouraud
   if (glfwGetKey(window, GLFW_KEY_3) == GLFW_PRESS) shadingMode = 2; // Phong

}
int main(int argc, char** argv) {
    if (argc < 2) {
        std::cout << "Usage: ./Assignment3 model.smf" << std::endl;
        return 0;
    }

    loadSMF(argv[1]);

    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(800, 600, "OpenGL Assignment 3", NULL, NULL);
    if (window == NULL) {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);

    glewExperimental = GL_TRUE;
    glewInit();

    glEnable(GL_DEPTH_TEST);

    buildFlatBuffers();
    shaderProgram = createShaderProgram(vertexShaderSource, fragmentShaderSource);

    while (!glfwWindowShouldClose(window)) {
        processInput(window);
        drawScene();

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}


// ===== Smoothing normals (for Gouraud & Phong shading) =====
void buildSmoothBuffers() {
    vertices.clear();
    indices.clear();

    std::vector<glm::vec3> avgNormals(positions.size(), glm::vec3(0.0f));

    // Суммируем нормали всех граней для каждой вершины
    for (auto& t : tris) {
        avgNormals[t.a] += t.faceN;
        avgNormals[t.b] += t.faceN;
        avgNormals[t.c] += t.faceN;
    }

    // Нормализуем результат и создаём вершины
    for (size_t i = 0; i < positions.size(); i++) {
        glm::vec3 n = glm::normalize(avgNormals[i]);
        vertices.push_back({ positions[i], n });
    }

    // Индексы из исходных треугольников
    for (auto& t : tris) {
        indices.push_back(t.a);
        indices.push_back(t.b);
        indices.push_back(t.c);
    }

    // OpenGL буферы
    glGenVertexArrays(1, &VAO);
    glBindVertexArray(VAO);

    glGenBuffers(1, &VBO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);

    glGenBuffers(1, &EBO);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    // Layout
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(1);
}

