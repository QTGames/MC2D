#pragma once
#include <windows.h>
#include <gl/GL.h>
#include <gl/GLU.h> 

#include <vector>
#include <memory>
#include "World.h"
#include "Entities.h"
#include "Container.h"

class Renderer {
private:
    HDC hDC;
    HGLRC hRC;
    GLuint g_fontListBase;
    int width, height;
    float viewHeight;

    // Internal helper functions
    void SetupPixelFormat(HDC hDC);
    void BuildFont();
    void KillFont();
    void DrawTexturedRect(float x, float y, float w, float h, unsigned int texID);

    // Draw single item slot
    void DrawSlot(float x, float y, float size, const InventorySlot& slot, bool selected = false);

    // Draw button
    void DrawButton(float x, float y, float w, float h, const char* text, bool hovered = false);

public:
    Renderer();
    ~Renderer();

    void Init(HWND hWnd);
    void Resize(int w, int h);

    // Text printing (public, for UI use)
    void glPrint(float x, float y, const char* fmt, ...);

    // Core rendering function
    void DrawScene(const World& world, Player& player, const std::vector<std::unique_ptr<Entity>>& ents, float fps);

    // Draw chest UI interface
    // Parameters: player reference, chest container pointer, mouse position
    void DrawChestUI(Player& player, Container* chestContainer, int mouseX, int mouseY);

    // Swap buffer (call after all drawing is complete)
    void SwapBuffer();

    // Get renderer dimensions (for external use)
    int GetWidth() const { return width; }
    int GetHeight() const { return height; }
};