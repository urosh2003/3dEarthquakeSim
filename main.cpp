#define _CRT_SECURE_NO_WARNINGS

#include <iostream>
#include <fstream>
#include <sstream>

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <ft2build.h>
#include FT_FREETYPE_H

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/noise.hpp>

#include "shader.hpp"
#include "model.hpp"
#include <map>
#include <iomanip>

#include <vector>
#include <random>
#include <chrono>

struct SpawnedObject {
    Model* model;           // pointer to one of your loaded models (kuca1..toranj)
    glm::vec3 position;
    glm::vec3 eulerDeg;     // rotation stored as Euler angles in degrees
    float scale;
    int id;                 // unique id (optional)
};

std::vector<SpawnedObject> spawnedObjects;

// Models pointers array (fill after you construct models)
Model* models[6] = { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr };

// approximate bounding radii for each model (tweak these per model)
float modelRadii[6] = { 1.2f, 1.0f, 1.0f, 1.1f, 1.0f, 1.5f };

// RNG
std::mt19937 rng;
std::uniform_real_distribution<float> u01(0.0f, 1.0f);


float screenWidth;
float screenHeight;
float aspectRatio = 1.0f;
// Camera settings
float yaw = -90.0f;   // looking toward -Z
float pitch = 0.0f;
float lastX = screenWidth / 2.0f;
float lastY = screenHeight / 2.0f;
bool firstMouse = true;

float sensitivity = 0.1f;

glm::vec3 cameraPos = glm::vec3(0.0f, 1.0f, 5.0f);
glm::vec3 cameraFront = glm::vec3(0.0f, 0.0f, -1.0f);
glm::vec3 cameraUp = glm::vec3(0.0f, 1.0f, 0.0f);

double maxShakeDuration = 0.5;
double shakeIntensity = 0.3;
double oscilation = 1;

bool isShaking;
double currentShakeDuration;

double shakePeak = 0.3;
double shakeFalloff = 0.4;

bool cullingActive = true;
bool depthTest = true;

void mouse_callback(GLFWwindow* window, double xpos, double ypos)
{
    if (firstMouse)
    {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos; // reversed
    lastX = xpos;
    lastY = ypos;

    xoffset *= sensitivity;
    yoffset *= sensitivity;

    yaw += xoffset;
    pitch += yoffset;

    // Clamp pitch
    if (pitch > 89.0f)  pitch = 89.0f;
    if (pitch < -89.0f) pitch = -89.0f;

    glm::vec3 direction;
    direction.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
    direction.y = sin(glm::radians(pitch));
    direction.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
    cameraFront = glm::normalize(direction);
}
struct TextCharacter {
    unsigned int TextureID;
    glm::ivec2 Size;
    glm::ivec2 Bearing;
    unsigned int Advance;
};

std::map<int, TextCharacter> Characters;

unsigned int textShader, textVAO, textVBO;
// Helper function to decode UTF-8 string to Unicode code points
std::vector<unsigned int> decodeUTF8(const std::string& utf8) {
    std::vector<unsigned int> unicode;

    for (size_t i = 0; i < utf8.size();) {
        unsigned char c = utf8[i];

        if (c <= 0x7F) {
            // ASCII character (1 byte)
            unicode.push_back(c);
            i += 1;
        }
        else if ((c & 0xE0) == 0xC0) {
            // 2-byte character
            if (i + 1 < utf8.size()) {
                unsigned int code = ((c & 0x1F) << 6) | (utf8[i + 1] & 0x3F);
                unicode.push_back(code);
                i += 2;
            }
            else {
                i++; // Skip invalid
            }
        }
        else if ((c & 0xF0) == 0xE0) {
            // 3-byte character (Serbian chars like ć, š are here)
            if (i + 2 < utf8.size()) {
                unsigned int code = ((c & 0x0F) << 12) |
                    ((utf8[i + 1] & 0x3F) << 6) |
                    (utf8[i + 2] & 0x3F);
                unicode.push_back(code);
                i += 3;
            }
            else {
                i++; // Skip invalid
            }
        }
        else if ((c & 0xF8) == 0xF0) {
            // 4-byte character
            if (i + 3 < utf8.size()) {
                unsigned int code = ((c & 0x07) << 18) |
                    ((utf8[i + 1] & 0x3F) << 12) |
                    ((utf8[i + 2] & 0x3F) << 6) |
                    (utf8[i + 3] & 0x3F);
                unicode.push_back(code);
                i += 4;
            }
            else {
                i++; // Skip invalid
            }
        }
        else {
            i++; // Skip invalid byte
        }
    }

    return unicode;
}
// Function to initialize text rendering
void initTextRendering() {
    FT_Library ft;
    if (FT_Init_FreeType(&ft)) {
        std::cout << "ERROR::FREETYPE: Could not init FreeType Library" << std::endl;
        return;
    }

    FT_Face face;
    if (FT_New_Face(ft, "res/HandsetSansUI.otf", 0, &face)) {
        std::cout << "ERROR::FREETYPE: Failed to load font" << std::endl;
        FT_Done_FreeType(ft);
        return;
    }

    FT_Set_Pixel_Sizes(face, 0, 48);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    // Load extended character set including special Serbian/Croatian characters
    std::vector<unsigned int> charSet;

    // Load ASCII characters (0-127)
    for (unsigned int c = 0; c < 128; c++) {
        charSet.push_back(c);
    }

    charSet.push_back(0x0107); 
    charSet.push_back(0x0161);
    charSet.push_back(0x010D);
    charSet.push_back(0x0111);
    charSet.push_back(0x017E);
    charSet.push_back(0x0106);
    charSet.push_back(0x0160);
    charSet.push_back(0x010C);
    charSet.push_back(0x0110);
    charSet.push_back(0x017D);

    std::cout << "Loading font characters..." << std::endl;
    int loadedCount = 0;
    int failedCount = 0;

    for (unsigned int charCode : charSet) {
        if (FT_Load_Char(face, charCode, FT_LOAD_RENDER)) {
            failedCount++;
            std::cout << "Failed to load character: U+" << std::hex << charCode << std::dec << std::endl;
            continue;
        }

        unsigned int texture;
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            GL_RED,
            face->glyph->bitmap.width,
            face->glyph->bitmap.rows,
            0,
            GL_RED,
            GL_UNSIGNED_BYTE,
            face->glyph->bitmap.buffer
        );

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        TextCharacter character = {
            texture,
            glm::ivec2(face->glyph->bitmap.width, face->glyph->bitmap.rows),
            glm::ivec2(face->glyph->bitmap_left, face->glyph->bitmap_top),
            static_cast<unsigned int>(face->glyph->advance.x)
        };
        Characters.insert(std::pair<unsigned int, TextCharacter>(charCode, character));
        loadedCount++;
    }

    FT_Done_Face(face);
    FT_Done_FreeType(ft);

    std::cout << "Loaded " << loadedCount << " characters, failed: " << failedCount << std::endl;

    // Configure VAO/VBO for texture quads
    glGenVertexArrays(1, &textVAO);
    glGenBuffers(1, &textVBO);
    glBindVertexArray(textVAO);
    glBindBuffer(GL_ARRAY_BUFFER, textVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 6 * 4, NULL, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(float), 0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}


// Function to render UTF-8 text
void renderText(Shader shader, const std::string& text, float x, float y, float scale, glm::vec3 color) {
    glUseProgram(shader.ID);
    glUniform3f(glGetUniformLocation(shader.ID, "textColor"), color.x, color.y, color.z);
    glUniform2f(glGetUniformLocation(shader.ID, "screenSize"), screenWidth, screenHeight);
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(textVAO);

    // Decode UTF-8 string to Unicode code points
    std::vector<unsigned int> unicodeChars = decodeUTF8(text);

    for (unsigned int charCode : unicodeChars) {
        // Try to find the character in our map
        auto it = Characters.find(charCode);
        if (it == Characters.end()) {
            // Character not found - use a fallback (space or '?')
            // Check for '?' (ASCII 63) as fallback
            it = Characters.find(63); // ASCII code for '?'
            if (it == Characters.end()) {
                // Even '?' not found, skip this character but advance cursor
                x += 10 * scale; // Approximate width
                continue;
            }
        }

        TextCharacter ch = it->second;

        float xpos = x + ch.Bearing.x * scale;
        float ypos = y + (ch.Size.y - ch.Bearing.y) * scale;

        float w = ch.Size.x * scale;
        float h = ch.Size.y * scale;

        float vertices[6][4] = {
            { xpos,     ypos - h,   0.0f, 0.0f },
            { xpos,     ypos,       0.0f, 1.0f },
            { xpos + w, ypos,       1.0f, 1.0f },

            { xpos,     ypos - h,   0.0f, 0.0f },
            { xpos + w, ypos,       1.0f, 1.0f },
            { xpos + w, ypos - h,   1.0f, 0.0f }
        };

        glBindTexture(GL_TEXTURE_2D, ch.TextureID);

        glBindBuffer(GL_ARRAY_BUFFER, textVBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(vertices), vertices);
        glBindBuffer(GL_ARRAY_BUFFER, 0);

        glDrawArrays(GL_TRIANGLES, 0, 6);

        x += (ch.Advance >> 6) * scale;
    }
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
}
auto fmt = [](float v) {
    std::ostringstream ss;
    ss << std::fixed << std::setprecision(2) << v;
    return ss.str();
    };
string onOff(bool on)
{
    if (on)
        return "On";
    else
        return "Off";
}
void handleTextRendering(Shader textShader)
{
    std::string durationText = "Shake Duration: " + fmt(maxShakeDuration);
    std::string intensityText = "Shake Intensity: " + fmt(shakeIntensity);
    std::string speedText = "Shake Oscilation: " + fmt(oscilation);

    std::string depthText = "7: Depth test toggle: " + onOff(depthTest);
    std::string cullText = "8: Backface culling toggle: " + onOff(cullingActive);

    renderText(textShader, "Uro\xC5\xA1 Raduki\xC4\x87", 10.0f, 40.0f, 0.7f, glm::vec3(1.0f, 1.0f, 1.0f)); 
    renderText(textShader, "SV54/2022", 10.0f, 70.0f, 0.7f, glm::vec3(1.0f, 1.0f, 1.0f));
    renderText(textShader, durationText, 10.0f, 100.0f, 0.7f, glm::vec3(1.0f, 1.0f, 1.0f));
    renderText(textShader, intensityText, 10.0f, 140.0f, 0.7f, glm::vec3(1.0f, 1.0f, 1.0f));
    renderText(textShader, speedText, 10.0f, 180.0f, 0.7f, glm::vec3(1.0f, 1.0f, 1.0f));

    renderText(textShader, "Controls:", 10.0f, 210.0f, 0.6f, glm::vec3(1.0f, 1.0f, 1.0f));
    renderText(textShader, "1/2: Decrease/Increase Duration", 10.0f, 235.0f, 0.5f, glm::vec3(1.0f, 1.0f, 1.0f));
    renderText(textShader, "3/4: Decrease/Increase Intensity", 10.0f, 260.0f, 0.5f, glm::vec3(1.0f, 1.0f, 1.0f));
    renderText(textShader, "5/6: Decrease/Increase Oscilation", 10.0f, 285.0f, 0.5f, glm::vec3(1.0f, 1.0f, 1.0f));
    renderText(textShader, depthText, 10.0f, 310.0f, 0.5f, glm::vec3(1.0f, 1.0f, 1.0f));
    renderText(textShader, cullText, 10.0f, 335.0f, 0.5f, glm::vec3(1.0f, 1.0f, 1.0f));
    renderText(textShader, "Q,E,R,T,F,G: Add Buildings", 10.0f, 360.0f, 0.5f, glm::vec3(1.0f, 1.0f, 1.0f));
    renderText(textShader, "Space: Trigger Shake", 10.0f, 385.0f, 0.5f, glm::vec3(1.0f, 1.0f, 1.0f));
    renderText(textShader, "ESC: Quit", 10.0f, 410.0f, 0.5f, glm::vec3(1.0f, 1.0f, 1.0f));
}


int seed1;
int seed2;
int seed3;
int seed4;
int seed5;
int seed6;
int seed7;
int seed8;
int seed9;

void keyboardPress(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    if (action != GLFW_PRESS && action != GLFW_REPEAT) return;

    if (key == GLFW_KEY_1) maxShakeDuration -= 0.01f;
    if (key == GLFW_KEY_2) maxShakeDuration += 0.01f;

    if (key == GLFW_KEY_3) shakeIntensity -= 0.01f;
    if (key == GLFW_KEY_4) shakeIntensity += 0.01f;

    if (key == GLFW_KEY_5) oscilation -= 0.01f;
    if (key == GLFW_KEY_6) oscilation += 0.01f;

    if (key == GLFW_KEY_7)
    {
        depthTest = !depthTest; 
        if (depthTest)
            glEnable(GL_DEPTH_TEST);
        else
            glDisable(GL_DEPTH_TEST);
    }

    if (key == GLFW_KEY_8)
    {
        cullingActive = !cullingActive;
        if (cullingActive)
            glEnable(GL_CULL_FACE);
        else
            glDisable(GL_CULL_FACE);
    }

    if (maxShakeDuration < 0) maxShakeDuration = 0.00f;
    if (shakeIntensity < 0) shakeIntensity = 0.00f;
    if (oscilation < 0) oscilation = 0.00f;

    if (key == GLFW_KEY_SPACE && action == GLFW_PRESS && !isShaking)
    {
        isShaking = true;
        currentShakeDuration = 0;
        seed1 = rand() % 10000;
        seed2 = rand() % 10000;
        seed3 = rand() % 10000;
        seed4 = rand() % 10000;
        seed5 = rand() % 10000;
        seed6 = rand() % 10000;
        seed7 = rand() % 10000;
        seed8 = rand() % 10000;
        seed9 = rand() % 10000;
    }
}

glm::vec3 handleShake(double deltaTime)
{
    if (!isShaking)
        return { 0, 0, 0 };

    currentShakeDuration += deltaTime;

    if (currentShakeDuration > maxShakeDuration)
    {
        isShaking = false;
    }

    
    float bigPitch = (float)glm::perlin(glm::vec2((currentShakeDuration + seed1)* oscilation * 100, 0.0)) * shakeIntensity;
    float mediumPitch = (float)glm::perlin(glm::vec2((currentShakeDuration + seed2) * oscilation * 1000, 0.0)) * shakeIntensity/10;
    float smallPitch = (float)glm::perlin(glm::vec2((currentShakeDuration + seed3) * oscilation * 10000, 0.0)) * shakeIntensity/100;

    float totalPitch = bigPitch + mediumPitch + smallPitch;

    float bigYaw = (float)glm::perlin(glm::vec2((currentShakeDuration + seed4) * oscilation * 100, 0.0)) * shakeIntensity;
    float mediumYaw = (float)glm::perlin(glm::vec2((currentShakeDuration + seed5) * oscilation * 1000, 0.0)) * shakeIntensity/10;
    float smallYaw = (float)glm::perlin(glm::vec2((currentShakeDuration + seed6) * oscilation * 10000, 0.0)) * shakeIntensity/100;

    float totalYaw = bigYaw + mediumYaw + smallYaw;

    float bigRoll = (float)glm::perlin(glm::vec2((currentShakeDuration + seed7) * oscilation * 100, 0.0)) * shakeIntensity;
    float mediumRoll = (float)glm::perlin(glm::vec2((currentShakeDuration + seed8) * oscilation * 1000, 0.0)) * shakeIntensity / 10;
    float smallRoll = (float)glm::perlin(glm::vec2((currentShakeDuration + seed9) * oscilation * 10000, 0.0)) * shakeIntensity / 100;

    float totalRoll = bigRoll + mediumRoll + smallRoll;

    float shakePercent = currentShakeDuration / maxShakeDuration; 

    float currentShakeIntensity = 1;

    if (shakePercent < shakePeak)
    {
        currentShakeIntensity = pow(2, shakePercent/shakePeak) - 1;
    }
    else if(shakePercent > shakeFalloff)
    {
        currentShakeIntensity = pow(1 - shakePercent, 2);
    }
    
    return {
            glm::radians(currentShakeIntensity * totalPitch),
            glm::radians(currentShakeIntensity * totalYaw),
            glm::radians(currentShakeIntensity * totalRoll)
    };
}

// Spawn a model a bit in front of the camera, with random rotation
void spawnModel(Model* modelPtr, float distance = 4.0f, float scale = 1.0f)
{
    // random yaw/pitch/roll (degrees)
    float yawDeg = u01(rng) * 360.0f;
    float pitchDeg = 0.0f; // small pitch variation
    float rollDeg = 0.0f;  // small roll variation

    glm::vec3 spawnPos = cameraPos + cameraFront * distance;
    // small random offset so objects don't overlap exactly
    spawnPos += glm::vec3((u01(rng) - 0.5f) * 0.6f, 0.0f, (u01(rng) - 0.5f) * 0.6f);
    spawnPos.y = 0.0f;


    static int nextId = 1;
    SpawnedObject so;
    so.model = modelPtr;
    so.position = spawnPos;
    so.eulerDeg = glm::vec3(pitchDeg, yawDeg, rollDeg);
    so.scale = scale + u01(rng)*2;
    so.id = nextId++;
    spawnedObjects.push_back(so);
}

// Ray-sphere intersection (camera ray vs model sphere)
bool rayIntersectsSphere(const glm::vec3& rayOrig, const glm::vec3& rayDir,
    const glm::vec3& sphereCenter, float sphereRadius, float& outT)
{
    // solve for t: |o + t d - c|^2 = r^2
    glm::vec3 m = rayOrig - sphereCenter;
    float b = glm::dot(m, rayDir);
    float c = glm::dot(m, m) - sphereRadius * sphereRadius;

    if (c > 0.0f && b > 0.0f) return false; // origin outside sphere and pointing away

    float discr = b * b - c;
    if (discr < 0.0f) return false;

    outT = -b - sqrt(discr);
    if (outT < 0.0f) outT = 0.0f;
    return true;
}

// Delete first spawned object hit by camera ray (closest)
bool tryDeleteObjectAim()
{
    glm::vec3 rayOrig = cameraPos;
    glm::vec3 rayDir = glm::normalize(cameraFront);

    float bestT = std::numeric_limits<float>::infinity();
    int bestIndex = -1;

    for (int i = 0; i < (int)spawnedObjects.size(); ++i) {
        float radius = 1.0f;
        // find which index the model is, so we can use modelRadii
        for (int mi = 0; mi < 6; ++mi) {
            if (spawnedObjects[i].model == models[mi]) {
                radius = modelRadii[mi] * spawnedObjects[i].scale;
                break;
            }
        }

        float t;
        if (rayIntersectsSphere(rayOrig, rayDir, spawnedObjects[i].position, radius, t)) {
            if (t < bestT) {
                bestT = t;
                bestIndex = i;
            }
        }
    }

    if (bestIndex != -1) {
        spawnedObjects.erase(spawnedObjects.begin() + bestIndex);
        return true;
    }
    return false;
}


void mouseClick(GLFWwindow* window, int button, int action, int mods)
{
    if (button != GLFW_MOUSE_BUTTON_LEFT || action != GLFW_PRESS) return;

    // If a spawn key is held, spawn that model
    if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) {
        spawnModel(models[0], 6.0f, 2.0f); // kuca1
        return;
    }
    else if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) {
        spawnModel(models[1], 6.0f, 2.0f); // kuca2
        return;
    }
    else if (glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS) {
        spawnModel(models[2], 6.0f, 2.0f); // kuca3
        return;
    }
    else if (glfwGetKey(window, GLFW_KEY_T) == GLFW_PRESS) {
        spawnModel(models[3], 6.0f, 2.0f); // kuca4
        return;
    }
    else if (glfwGetKey(window, GLFW_KEY_F) == GLFW_PRESS) {
        spawnModel(models[4], 6.0f, 2.0f); // kuca5
        return;
    }
    else if (glfwGetKey(window, GLFW_KEY_G) == GLFW_PRESS) {
        spawnModel(models[5], 6.0f, 2.0f); // toranj
        return;
    }
    else {
        // No spawn key -> attempt to delete object we are aiming at
        if (tryDeleteObjectAim()) {
            // optionally play a sound or print a message
            std::cout << "Deleted object under aim. Remaining: " << spawnedObjects.size() << std::endl;
        }
        else {
            // nothing hit
            std::cout << "No object under aim." << std::endl;
        }
    }
}



int main()
{
    if(!glfwInit())
    {
        std::cout << "GLFW fail!\n" << std::endl;
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWmonitor* monitor = glfwGetPrimaryMonitor();
    const GLFWvidmode* mode = glfwGetVideoMode(monitor);

    glfwWindowHint(GLFW_RED_BITS, mode->redBits);
    glfwWindowHint(GLFW_GREEN_BITS, mode->greenBits);
    glfwWindowHint(GLFW_BLUE_BITS, mode->blueBits);
    glfwWindowHint(GLFW_REFRESH_RATE, mode->refreshRate);
    screenWidth = mode->width;
    screenHeight = mode->height;
    aspectRatio = screenWidth / screenHeight;
    GLFWwindow* window = glfwCreateWindow(
        screenWidth,
        screenHeight,
        "SV54/2022 ScreenShake / Earthquake",
        monitor,
        nullptr
    );

    if (window == NULL)
    {
        std::cout << "Window fail!\n" << std::endl;
        glfwTerminate();
        return -2;
    }
    glfwMakeContextCurrent(window);

    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    glfwSetKeyCallback(window, keyboardPress);

    if (glewInit() !=GLEW_OK)
    {
        std::cout << "GLEW fail! :(\n" << std::endl;
        return -3;
    }


    Model pod("res/pod.obj");
    Model kuca1("res/kuca.obj");
    Model kuca2("res/kuca2.obj");
    Model kuca3("res/kuca3.obj");
    Model kuca4("res/kuca4.obj");
    Model kuca5("res/kuca5.obj");
    Model toranj("res/toranj.obj");
    models[0] = &kuca1;
    models[1] = &kuca2;
    models[2] = &kuca3;
    models[3] = &kuca4;
    models[4] = &kuca5;
    models[5] = &toranj;

    // init RNG (one-time)
    rng.seed((unsigned)std::chrono::system_clock::now().time_since_epoch().count());

    // register mouse button callback so mouseClick gets called
    glfwSetMouseButtonCallback(window, mouseClick);

    Shader unifiedShader("basic.vert", "basic.frag");
    Shader textShader("text.vert", "text.frag");
    textShader.use();
    textShader.setInt("text", 0);

    //Render petlja
    unifiedShader.use();
    unifiedShader.setVec3("uLightPos", 0, 1, 3);
    unifiedShader.setVec3("uViewPos", 0, 0, 5);
    unifiedShader.setVec3("uLightColor", 1, 1, 1);
    glm::mat4 projection = glm::perspective(
        glm::radians(45.0f),
        screenWidth / screenHeight,
        0.1f,
        100.0f
    );

    unifiedShader.setMat4("uP", projection);
    glm::mat4 view = glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp);
    unifiedShader.setMat4("uV", view);
    unifiedShader.setVec3("uViewPos", cameraPos);

    glm::mat4 model = glm::mat4(1.0f);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_DEPTH_TEST);


    initTextRendering();

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);

    glClearColor(0.4f, 0.45f, 0.9f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    double targetFrameTime = 1.0 / 75.0;
    double lastTime = 0;
    double deltaTime = 0;
    while (!glfwWindowShouldClose(window))
    {
        double frameTime = glfwGetTime();
        deltaTime = frameTime - lastTime;
        if (deltaTime < targetFrameTime)
        {
            continue;
        }
        glm::vec3 shakeRotations = handleShake(deltaTime);

        // Camera movement
        float cameraSpeed = 0.5f;
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
            cameraPos += cameraSpeed * cameraFront;
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
            cameraPos -= cameraSpeed * cameraFront;
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
            cameraPos -= glm::normalize(glm::cross(cameraFront, cameraUp)) * cameraSpeed;
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
            cameraPos += glm::normalize(glm::cross(cameraFront, cameraUp)) * cameraSpeed;

        cameraPos.y = 2;

        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, true);

        // Clear buffers
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Use shader
        unifiedShader.use();

        // Update projection (could be done once if window doesn't resize)
        glm::mat4 projection = glm::perspective(glm::radians(45.0f),
            (float)screenWidth / (float)screenHeight,
            0.1f, 100.0f);
        unifiedShader.setMat4("uP", projection);

        glm::mat4 view = glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp);

        if (isShaking)
        {
            // Create rotation matrices for each axis
            glm::mat4 shakePitch = glm::rotate(glm::mat4(1.0f), shakeRotations.x, glm::vec3(1.0f, 0.0f, 0.0f));
            glm::mat4 shakeYaw = glm::rotate(glm::mat4(1.0f), shakeRotations.y, glm::vec3(0.0f, 1.0f, 0.0f));
            glm::mat4 shakeRoll = glm::rotate(glm::mat4(1.0f), shakeRotations.z, glm::vec3(0.0f, 0.0f, 1.0f));

            // Combine rotations
            glm::mat4 shakeRotation = shakeRoll * shakePitch * shakeYaw;

            // Apply shake to the view matrix
            view = shakeRotation * view;
        }

        unifiedShader.setMat4("uV", view);

        // Update view position
        unifiedShader.setVec3("uViewPos", cameraPos);

        // Set light properties
        unifiedShader.setVec3("uLightPos", cameraPos);
        unifiedShader.setVec3("uLightColor", 1, 1, 1);

        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(0.0f, 0.0f, 0.0f));
        model = glm::scale(model, glm::vec3(4.0f, 4.0f, 4.0f));


        unifiedShader.setMat4("uM", model);

        // Draw model
        pod.Draw(unifiedShader);
        
        for (const auto& so : spawnedObjects)
        {
            glm::mat4 m = glm::mat4(1.0f);
            m = glm::translate(m, so.position);
            // rotation (degrees -> radians)
            glm::mat4 rotX = glm::rotate(glm::mat4(1.0f), glm::radians(so.eulerDeg.x), glm::vec3(1.0f, 0.0f, 0.0f));
            glm::mat4 rotY = glm::rotate(glm::mat4(1.0f), glm::radians(so.eulerDeg.y), glm::vec3(0.0f, 1.0f, 0.0f));
            glm::mat4 rotZ = glm::rotate(glm::mat4(1.0f), glm::radians(so.eulerDeg.z), glm::vec3(0.0f, 0.0f, 1.0f));
            m = m * rotY;
            m = glm::scale(m, glm::vec3(so.scale));
            unifiedShader.setMat4("uM", m);
            so.model->Draw(unifiedShader);
        }

        handleTextRendering(textShader);
        glfwSwapBuffers(window);
        glfwPollEvents();
        lastTime = glfwGetTime();
    }

    glfwTerminate();
    return 0;
}


