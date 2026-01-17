#define _CRT_SECURE_NO_WARNINGS
// =================================================================
// [关键修复] 必须放在最前面！禁用 Windows.h 中的 min/max 宏，解决 std::max 冲突
// =================================================================
#define NOMINMAX 

#include "Renderer.h"
#include "Blocks.h"
#include <gl/GL.h>
#include <gl/GLU.h>
#include <cstdio>
#include <map>
#include <string>
#include <cmath>
#include <algorithm> // for max/min

#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "glu32.lib")

// ==========================================
// 内部资源管理：纹理与材质
// ==========================================
struct Color { float r, g, b; };
struct BlockInfo {
    Color color;
    bool solid;
    GLuint textureID;
};

// 辅助：生成噪点纹理
GLuint CreateNoiseTexture(Color base) {
    const int W = 64, H = 64;
    unsigned char data[W * H * 3];
    for (int i = 0; i < W * H; i++) {
        int noise = (rand() % 40) - 20;
        int r = (int)(base.r * 255) + noise;
        int g = (int)(base.g * 255) + noise;
        int b = (int)(base.b * 255) + noise;
        if (r < 0) r = 0; if (r > 255) r = 255;
        if (g < 0) g = 0; if (g > 255) g = 255;
        if (b < 0) b = 0; if (b > 255) b = 255;
        data[i * 3 + 0] = (unsigned char)r;
        data[i * 3 + 1] = (unsigned char)g;
        data[i * 3 + 2] = (unsigned char)b;
    }
    GLuint texID;
    glGenTextures(1, &texID);
    glBindTexture(GL_TEXTURE_2D, texID);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, W, H, 0, GL_RGB, GL_UNSIGNED_BYTE, data);
    return texID;
}

// 内部单例：方块注册表 (只负责渲染属性)
class BlockRegistry {
public:
    static const BlockInfo& Get(uint8_t id) {
        static std::map<uint8_t, BlockInfo> db;
        static bool initialized = false;
        if (!initialized) {
            auto Reg = [&](uint8_t id, Color c) {
                GLuint tid = (id == AIR) ? 0 : CreateNoiseTexture(c);
                db[id] = { c, true, tid };
                };
            Reg(AIR, { 0,0,0 });
            Reg(DIRT, { 0.55f, 0.27f, 0.07f });
            Reg(GRASS, { 0.2f, 0.8f, 0.2f });
            Reg(STONE, { 0.5f, 0.5f, 0.5f });
            Reg(LOG, { 0.4f, 0.2f, 0.0f });
            Reg(LEAVES, { 0.1f, 0.6f, 0.1f });
            Reg(FLOWER, { 1.0f, 0.2f, 0.2f });
            Reg(SAND, { 0.9f, 0.9f, 0.6f });
            Reg(BEDROCK, { 0.1f, 0.1f, 0.1f });
            Reg(SNOW, { 0.95f, 0.95f, 1.0f });

            Reg(ARROW, { 0.9f, 0.9f, 0.9f });           // 普通箭：白色
            Reg(EXPLOSIVE_ARROW, { 1.0f, 0.2f, 0.2f }); // [新增] 爆炸箭：红色

            initialized = true;
        }
        return db.count(id) ? db.at(id) : db[AIR];
    }
};

// ==========================================
// Renderer 实现
// ==========================================

Renderer::Renderer() : hDC(0), hRC(0), g_fontListBase(0), width(1280), height(720), viewHeight(60.0f) {}

Renderer::~Renderer() {
    KillFont();
    if (hRC) {
        wglMakeCurrent(0, 0);
        wglDeleteContext(hRC);
    }
}

void Renderer::SetupPixelFormat(HDC hDC) {
    PIXELFORMATDESCRIPTOR pfd = { sizeof(PIXELFORMATDESCRIPTOR), 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, PFD_MAIN_PLANE, 0, 0, 0, 0 };
    int pixelFormat = ChoosePixelFormat(hDC, &pfd);
    SetPixelFormat(hDC, pixelFormat, &pfd);
}

void Renderer::Init(HWND hWnd) {
    hDC = GetDC(hWnd);
    SetupPixelFormat(hDC);
    hRC = wglCreateContext(hDC);
    wglMakeCurrent(hDC, hRC);

    glViewport(0, 0, width, height);
    glClearColor(0.5f, 0.7f, 1.0f, 1.0f);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    BuildFont();
}

void Renderer::Resize(int w, int h) {
    width = w;
    height = h == 0 ? 1 : h;
    glViewport(0, 0, width, height);
}

void Renderer::BuildFont() {
    g_fontListBase = glGenLists(96);
    HFONT hFont = CreateFontA(20, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, ANSI_CHARSET,
        OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
        FF_DONTCARE | DEFAULT_PITCH, "Consolas");
    HFONT hOldFont = (HFONT)SelectObject(hDC, hFont);
    wglUseFontBitmaps(hDC, 32, 96, g_fontListBase);
    SelectObject(hDC, hOldFont);
    DeleteObject(hFont);
}

void Renderer::KillFont() {
    if (g_fontListBase != 0) glDeleteLists(g_fontListBase, 96);
}

void Renderer::glPrint(float x, float y, const char* fmt, ...) {
    char text[256];
    va_list ap;
    va_start(ap, fmt);
    vsprintf(text, fmt, ap);
    va_end(ap);

    glRasterPos2f(x, y);
    glPushAttrib(GL_LIST_BIT);
    glListBase(g_fontListBase - 32);
    glCallLists((GLsizei)strlen(text), GL_UNSIGNED_BYTE, text);
    glPopAttrib();
}

void Renderer::DrawTexturedRect(float x, float y, float w, float h, unsigned int texID) {
    glBindTexture(GL_TEXTURE_2D, texID);
    glBegin(GL_QUADS);
    glTexCoord2f(0.0f, 0.0f); glVertex2f(x, y);
    glTexCoord2f(1.0f, 0.0f); glVertex2f(x + w, y);
    glTexCoord2f(1.0f, 1.0f); glVertex2f(x + w, y + h);
    glTexCoord2f(0.0f, 1.0f); glVertex2f(x, y + h);
    glEnd();
}

void Renderer::DrawScene(const World& world, Player& player, const std::vector<std::unique_ptr<Entity>>& ents, float fps) {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    float uiWidth = 60.0f;
    float worldViewW = width - uiWidth;

    // --- 1. 绘制游戏世界 ---
    glViewport(0, 0, (GLsizei)worldViewW, height);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    float aspect = worldViewW / height;
    float viewW = viewHeight * aspect;
    gluOrtho2D(-viewW / 2, viewW / 2, -viewHeight / 2, viewHeight / 2);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glTranslatef(-player.camPos.x, -player.camPos.y, 0);

    // 绘制地图
    glEnable(GL_TEXTURE_2D);
    glColor3f(1.0f, 1.0f, 1.0f);
    int viewDist = (int)viewW / 2 + 5;

    // [使用 std::max 和 std::min] 
    int minX = std::max(0, (int)player.camPos.x - viewDist);
    int maxX = std::min(MAP_WIDTH, (int)player.camPos.x + viewDist);
    int minY = std::max(0, (int)player.camPos.y - (int)viewHeight / 2 - 5);
    int maxY = std::min(MAP_HEIGHT, (int)player.camPos.y + (int)viewHeight / 2 + 5);

    for (int x = minX; x < maxX; x++) {
        for (int y = minY; y < maxY; y++) {
            uint8_t t = world.GetBlock(x, y);
            if (t != AIR) {
                DrawTexturedRect((float)x, (float)y, 1.0f, 1.0f, BlockRegistry::Get(t).textureID);
            }
        }
    }

    // 绘制实体
    for (auto& e : ents) {
        if (e->type == ENT_ARROW) {
            Arrow* a = (Arrow*)e.get();
            glPushMatrix();
            glTranslatef(a->pos.x, a->pos.y, 0.0f);
            glRotatef(a->rotation, 0.0f, 0.0f, 1.0f);

            glDisable(GL_TEXTURE_2D);

            // [修改] 直接使用实体自己的颜色，Renderer 不需要知道是普通箭还是爆炸箭
            glColor3f(a->renderColor.r, a->renderColor.g, a->renderColor.b);

            float len = 0.8f;
            glLineWidth(2.0f);
            glBegin(GL_LINES);
            glVertex2f(-len / 2, 0); glVertex2f(len / 2, 0);
            glEnd();
            glBegin(GL_TRIANGLES);
            glVertex2f(len / 2, 0.1f); glVertex2f(len / 2 + 0.2f, 0); glVertex2f(len / 2, -0.1f);
            glEnd();
            glPopMatrix();
            glLineWidth(1.0f);
        }
        else if (e->type == ENT_LOOT) {
            Loot* l = (Loot*)e.get();
            glEnable(GL_TEXTURE_2D);
            glColor3f(1.0f, 1.0f, 1.0f);
            DrawTexturedRect(e->pos.x - e->size.x / 2, e->pos.y, e->size.x, e->size.y, BlockRegistry::Get(l->blockID).textureID);
        }
        else if (e->type == ENT_FALLING_BLOCK) {
            FallingBlock* f = (FallingBlock*)e.get();
            glEnable(GL_TEXTURE_2D);
            glColor3f(1.0f, 1.0f, 1.0f);
            DrawTexturedRect(e->pos.x - e->size.x / 2, e->pos.y, e->size.x, e->size.y, BlockRegistry::Get(f->blockID).textureID);
        }
        else if (e->type == ENT_SLIME) {
            glDisable(GL_TEXTURE_2D);

            // [修改] 深蓝色 (0.0, 0.0, 0.6), 透明度 50% (0.5)
            glColor4f(0.0f, 0.0f, 0.6f, 0.5f);

            // 绘制矩形 (史莱姆)
            glRectf(e->pos.x - e->size.x / 2, e->pos.y, e->pos.x + e->size.x / 2, e->pos.y + e->size.y);

            // 绘制眼睛 (保持不变，黑色眼睛在深色背景上可能不明显，改成白色或亮黄色更好)
            glColor4f(1.0f, 1.0f, 1.0f, 1.0f); // [建议] 改成白色眼睛，对比度更高
            float eyeSize = e->size.x * 0.1f;
            float eyeY = e->pos.y + e->size.y * 0.6f;
            glRectf(e->pos.x - e->size.x * 0.2f, eyeY, e->pos.x - e->size.x * 0.2f + eyeSize, eyeY + eyeSize);
            glRectf(e->pos.x + e->size.x * 0.2f - eyeSize, eyeY, e->pos.x + e->size.x * 0.2f, eyeY + eyeSize);
        }

    }

    // 绘制玩家
    glDisable(GL_TEXTURE_2D);
    glColor3f(1.0f, 0.8f, 0.2f);
    glRectf(player.pos.x - player.size.x / 2, player.pos.y, player.pos.x + player.size.x / 2, player.pos.y + player.size.y);

    // 目标框
    if (player.hasTarget) {
        glDisable(GL_TEXTURE_2D);
        glColor4f(1.0f, 1.0f, 1.0f, 0.5f);
        glLineWidth(2.0f);
        glBegin(GL_LINE_LOOP);
        glVertex2f((GLfloat)player.targetX, (GLfloat)player.targetY);
        glVertex2f((GLfloat)player.targetX + 1.0f, (GLfloat)player.targetY);
        glVertex2f((GLfloat)player.targetX + 1.0f, (GLfloat)player.targetY + 1.0f);
        glVertex2f((GLfloat)player.targetX, (GLfloat)player.targetY + 1.0f);
        glEnd();
        glLineWidth(1.0f);
    }

    // --- 2. 绘制 UI (物品栏 & 小地图) ---
    glViewport(0, 0, width, height);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, width, 0, height);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    // 背景条
    glDisable(GL_TEXTURE_2D);
    glColor3f(0.2f, 0.2f, 0.2f);
    glRectf(width - uiWidth, 0, (GLfloat)width, (GLfloat)height);

    // 小地图
    float mapW = 200.0f, mapH = 120.0f, mapMargin = 10.0f;
    float mapX = width - uiWidth - mapMargin - mapW;
    float mapY = height - mapMargin - mapH;

    glColor4f(0.0f, 0.0f, 0.0f, 0.6f);
    glRectf(mapX, mapY, mapX + mapW, mapY + mapH);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glLineWidth(1.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(mapX, mapY); glVertex2f(mapX + mapW, mapY);
    glVertex2f(mapX + mapW, mapY + mapH); glVertex2f(mapX, mapY + mapH);
    glEnd();

    int rangeX = 100, rangeY = 60;
    float pixelSize = mapW / (rangeX * 2);

    glPointSize(2.0f);
    glBegin(GL_POINTS);
    for (int dx = -rangeX; dx <= rangeX; dx++) {
        for (int dy = -rangeY; dy <= rangeY; dy++) {
            if (dx % 2 != 0 || dy % 2 != 0) continue;
            int wx = (int)player.pos.x + dx;
            int wy = (int)player.pos.y + dy;
            float sx = mapX + mapW / 2 + dx * pixelSize;
            float sy = mapY + mapH / 2 + dy * pixelSize;

            if (sx < mapX || sx > mapX + mapW || sy < mapY || sy > mapY + mapH) continue;
            uint8_t b = world.GetBlock(wx, wy);
            if (b != AIR) {
                Color c = BlockRegistry::Get(b).color;
                glColor3f(c.r, c.g, c.b);
                glVertex2f(sx, sy);
            }
        }
    }
    glColor3f(1.0f, 0.0f, 0.0f);
    glVertex2f(mapX + mapW / 2, mapY + mapH / 2);
    glEnd();

    // 物品栏
    float slotSize = 40.0f, gap = 5.0f;
    float startX = width - uiWidth + (uiWidth - slotSize) / 2;
    float startY = height - 50.0f;

    for (int i = 0; i < player.UI_VISIBLE_SLOTS; i++) {
        int realIndex = player.uiOffset + i;
        if (realIndex >= (int)player.inv.size()) break;

        float py = startY - i * (slotSize + gap);

        glDisable(GL_TEXTURE_2D);

        // 选中框
        if (realIndex == player.slot) glColor3f(1.0f, 1.0f, 0.0f);
        else glColor3f(0.4f, 0.4f, 0.4f);
        glRectf(startX - 2, py - 2, startX + slotSize + 2, py + slotSize + 2);

        // 格子背景
        glColor3f(0.1f, 0.1f, 0.1f);
        glRectf(startX, py, startX + slotSize, py + slotSize);

        uint8_t t = player.inv[realIndex].id;
        int count = player.inv[realIndex].count;

        if (t != AIR) {
            if (t == BOW) {
                glDisable(GL_TEXTURE_2D);
                glColor3f(0.0f, 0.0f, 0.0f);
                glRectf(startX + 2, py + 2, startX + slotSize - 2, py + slotSize - 2);

                glColor3f(1.0f, 1.0f, 1.0f);
                glPrint(startX + 5, py + slotSize / 2 - 5, "BOW");
            }
            else {
                glEnable(GL_TEXTURE_2D);
                if (count > 0) glColor3f(1.0f, 1.0f, 1.0f);
                else glColor3f(0.3f, 0.3f, 0.3f);

                DrawTexturedRect(startX, py, slotSize, slotSize, BlockRegistry::Get(t).textureID);
                glDisable(GL_TEXTURE_2D);
            }

            glColor3f(1.0f, 1.0f, 1.0f);
            glPrint(startX + 2, py + 2, "%d", count);
        }
    }

    glColor3f(1.0f, 1.0f, 1.0f);
    glPrint(10, (float)(height - 20), "FPS: %.1f", fps);
    glPrint(10, (float)(height - 40), "POS: %.0f, %.0f", player.pos.x, player.pos.y);
    glPrint(10, (float)(height - 60), "ENTITIES: %d", (int)ents.size());

    SwapBuffers(hDC);
}