#pragma once
#include <windows.h>
// ==========================================
// [新增] 必须包含 GL 头文件，否则无法识别 GLuint 和 HGLRC
// ==========================================
#include <gl/GL.h>
#include <gl/GLU.h> 

#include <vector>
#include <memory>
#include "World.h"
#include "Entities.h"

class Renderer {
private:
    HDC hDC;
    HGLRC hRC;
    GLuint g_fontListBase; // 之前报错是因为不认识 GLuint
    int width, height;
    float viewHeight;

    // 内部辅助函数
    void SetupPixelFormat(HDC hDC);
    void BuildFont();
    void KillFont();
    void DrawTexturedRect(float x, float y, float w, float h, unsigned int texID);
    void glPrint(float x, float y, const char* fmt, ...);

public:
    Renderer();
    ~Renderer();

    // 初始化 OpenGL，传入窗口句柄
    void Init(HWND hWnd);

    // 窗口大小改变时调用
    void Resize(int w, int h);

    // 核心绘制函数
    void DrawScene(const World& world, Player& player, const std::vector<std::unique_ptr<Entity>>& ents, float fps);
};