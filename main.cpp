#define _CRT_SECURE_NO_WARNINGS
// [重要] 禁用 Windows min/max 宏，防止与 std::min/max 冲突
#define NOMINMAX 

#include <windows.h>
#include <vector>
#include <memory>
#include <cmath>
#include <algorithm> 

#include "Blocks.h"
#include "World.h"
#include "Entities.h" 
#include "Renderer.h"
#include "Goods.h" 

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

// ==========================================
// 全局变量
// ==========================================
const int INIT_WINDOW_W = 1280;
const int INIT_WINDOW_H = 720;
int g_clientW = INIT_WINDOW_W;
int g_clientH = INIT_WINDOW_H;

MouseState g_mouse = { 0 };
Renderer g_renderer;
int g_mouseWheelDelta = 0;

// 射击冷却 (被 Goods.cpp 中的 BowGoods 使用)
float g_shootCooldown = 0.0f;

// ==========================================
// 辅助逻辑
// ==========================================

// 初始化史莱姆 (保持不变)
void SpawnSlimes(World& w, std::vector<std::unique_ptr<Entity>>& ents) {
    for (int x = 20; x < MAP_WIDTH - 20; x += 30) {
        if (rand() % 2 == 0) {
            for (int y = MAP_HEIGHT - 1; y > 0; y--) {
                if (w.IsSolid(x, y)) {
                    ents.push_back(std::make_unique<Slime>(Vec2(x + 0.5f, y + 2.0f)));
                    break;
                }
            }
        }
    }
}

// 玩家输入处理 (逻辑保持不变，但它是调用 Goods 系统来执行具体操作)
void ProcessPlayerInput(Player& player, float dt, World& w, std::vector<std::unique_ptr<Entity>>& entities, MouseState& mouse) {
    // 0. 更新冷却
    if (g_shootCooldown > 0.0f) g_shootCooldown -= dt;

    // 1. 应用物品被动效果
    player.speedMultiplier = 1.0f; // 每帧重置
    for (auto& slot : player.inv) {
        if (slot.count > 0) {
            Goods* item = GoodsRegistry::Get().Lookup(slot.id);
            if (item) {
                item->OnPassiveUpdate(player);
            }
        }
    }

    // 2. 键盘移动
    float currentSpeed = player.GetCurrentSpeed();
    if (GetAsyncKeyState('A') & 0x8000) player.vel.x -= currentSpeed * dt;
    if (GetAsyncKeyState('D') & 0x8000) player.vel.x += currentSpeed * dt;
    if ((GetAsyncKeyState(VK_SPACE) & 0x8000) && player.grounded) player.vel.y = 28.0f;

    // 3. UI 交互 (滚轮切物品)
    float uiWidth = 60.0f;
    float slotSize = 40.0f;
    float gap = 5.0f;
    float startX = g_clientW - uiWidth + (uiWidth - slotSize) / 2;
    float startY = g_clientH - 50.0f;
    bool clickedUI = false;

    if (mouse.screenX > g_clientW - uiWidth) {
        if (g_mouseWheelDelta != 0) {
            int scrollDir = (g_mouseWheelDelta > 0) ? -1 : 1;
            player.uiOffset += scrollDir;
            int maxOffset = (int)player.inv.size() - player.UI_VISIBLE_SLOTS;
            if (maxOffset < 0) maxOffset = 0;
            if (player.uiOffset < 0) player.uiOffset = 0;
            if (player.uiOffset > maxOffset) player.uiOffset = maxOffset;
            g_mouseWheelDelta = 0;
        }
        if (mouse.leftClicked) {
            for (int i = 0; i < player.UI_VISIBLE_SLOTS; i++) {
                int realIndex = player.uiOffset + i;
                if (realIndex >= (int)player.inv.size()) break;
                float py = startY - i * (slotSize + gap);
                if (mouse.screenX >= startX && mouse.screenX <= startX + slotSize &&
                    mouse.screenY >= py && mouse.screenY <= py + slotSize) {
                    player.slot = realIndex;
                    clickedUI = true;
                    break;
                }
            }
        }
    }
    player.UpdateCamera();

    // 4. 世界交互 (调用 Goods 方法)
    float viewW_pixels = (float)g_clientW - uiWidth;
    float aspect = viewW_pixels / g_clientH;
    float viewH = 60.0f;
    float viewW = viewH * aspect;
    float pctX = (float)mouse.screenX / viewW_pixels;
    float pctY = (float)mouse.screenY / g_clientH;

    if (mouse.screenX < viewW_pixels) {
        float mouseWorldX = player.camPos.x - (viewW / 2.0f) + pctX * viewW;
        float mouseWorldY = player.camPos.y - (viewH / 2.0f) + pctY * viewH;
        player.targetX = (int)floor(mouseWorldX);
        player.targetY = (int)floor(mouseWorldY);
        float dist = sqrt(pow(player.targetX - player.pos.x, 2) + pow(player.targetY - player.pos.y, 2));
        player.hasTarget = (dist < 10.0f);

        if (player.hasTarget && !clickedUI) {

            // 构建上下文，传递给物品
            UseContext ctx{ w, player, entities, player.targetX, player.targetY, mouseWorldX, mouseWorldY };

            // [左键] 尝试使用当前物品
            if (mouse.leftClicked) {
                uint8_t itemID = AIR;
                if (player.slot < (int)player.inv.size()) itemID = player.inv[player.slot].id;

                Goods* item = GoodsRegistry::Get().Lookup(itemID);
                if (item && player.inv[player.slot].count > 0) {
                    bool consumed = item->OnLeftClick(ctx);
                    if (consumed) {
                        player.inv[player.slot].count--;
                    }
                }
            }

            // [右键] 尝试使用物品右键功能，如果没有则执行默认挖掘
            if (mouse.rightClicked) {
                uint8_t itemID = AIR;
                if (player.slot < (int)player.inv.size()) itemID = player.inv[player.slot].id;

                Goods* item = GoodsRegistry::Get().Lookup(itemID);
                bool handled = false;
                if (item) {
                    handled = item->OnRightClick(ctx);
                }

                // 默认挖掘逻辑
                if (!handled) {
                    uint8_t old = w.SetBlock(player.targetX, player.targetY, AIR);
                    if (old != AIR && old != BEDROCK) {
                        entities.push_back(std::make_unique<Loot>(Vec2(player.targetX + 0.5f, player.targetY + 0.5f), old));
                        World::CheckAndSpawnFallingSand(player.targetX, player.targetY + 1, w, entities);
                        w.NotifyBlockBroken(player.targetX, player.targetY);
                    }
                }
            }
        }
    }
    mouse.leftClicked = false;
    mouse.rightClicked = false;
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_CLOSE: PostQuitMessage(0); return 0;
    case WM_SIZE:
        g_clientW = LOWORD(lParam);
        g_clientH = HIWORD(lParam);
        g_renderer.Resize(g_clientW, g_clientH);
        return 0;
    case WM_MOUSEMOVE:
        g_mouse.screenX = LOWORD(lParam);
        g_mouse.screenY = g_clientH - HIWORD(lParam);
        return 0;
    case WM_LBUTTONDOWN: g_mouse.leftClicked = true; g_mouse.leftDown = true; return 0;
    case WM_LBUTTONUP: g_mouse.leftDown = false; return 0;
    case WM_RBUTTONDOWN: g_mouse.rightClicked = true; g_mouse.rightDown = true; return 0;
    case WM_RBUTTONUP: g_mouse.rightDown = false; return 0;
    case WM_MOUSEWHEEL: g_mouseWheelDelta += GET_WHEEL_DELTA_WPARAM(wParam); return 0;
    }
    return DefWindowProcA(hWnd, uMsg, wParam, lParam);
}

// ==========================================
// 主入口
// ==========================================
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    WNDCLASSA wc = { CS_OWNDC, WndProc, 0, 0, hInstance, 0, LoadCursor(0, IDC_ARROW), 0, 0, "GLCraft" };
    RegisterClassA(&wc);
    HWND hWnd = CreateWindowExA(0, "GLCraft", "Minecraft 2D - Refactored OOP", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, INIT_WINDOW_W, INIT_WINDOW_H, 0, 0, hInstance, 0);

    g_renderer.Init(hWnd);
    GoodsRegistry::Get().Init(); // 初始化物品逻辑库

    RECT rc; GetClientRect(hWnd, &rc);
    g_clientW = rc.right - rc.left; g_clientH = rc.bottom - rc.top;
    g_renderer.Resize(g_clientW, g_clientH);

    World world;
    Player player(Vec2(500, 150));
    std::vector<std::unique_ptr<Entity>> entities;

    SpawnSlimes(world, entities);

    MSG msg = { 0 };
    DWORD lastTime = GetTickCount();
    DWORD frameCount = 0;
    DWORD fpsTime = lastTime;
    float fps = 0;

    while (msg.message != WM_QUIT) {
        if (PeekMessage(&msg, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessage(&msg); }
        else {
            DWORD currTime = GetTickCount();
            float dt = (currTime - lastTime) / 1000.0f;
            lastTime = currTime;
            if (dt > 0.05f) dt = 0.05f;

            frameCount++;
            if (currTime - fpsTime >= 1000) {
                fps = frameCount * 1000.0f / (currTime - fpsTime);
                frameCount = 0;
                fpsTime = currTime;
            }

            if (GetAsyncKeyState(VK_ESCAPE)) break;

            // ==========================================
            // 核心逻辑重构
            // ==========================================

            // 1. 构建游戏场景上下文 (需在 Entities.h 中定义 GameScene 结构体)
            GameScene scene{ world, entities, dt };

            // 2. 处理玩家输入 (移动、放置、物品使用)
            ProcessPlayerInput(player, dt, world, entities, g_mouse);

            // 3. 玩家更新 (现在传入 scene，尽管 Player 可能只需要 World 和 dt)
            player.Update(scene);

            // 4. 实体更新循环
            //    现在 main.cpp 不再需要知道 "箭" 是什么，也不需要知道 "爆炸" 是什么。
            //    所有的行为多态都封装在 entity->Update(scene) 内部。
            for (int i = entities.size() - 1; i >= 0; i--) {
                Entity* e = entities[i].get();

                // [特例] 掉落物吸附逻辑
                // 因为 Loot 需要知道 Player 的位置，而目前的 GameScene 只包含 World 和 Entities。
                // 为了保持简单不修改太多文件，我们将这个逻辑保留在 main，或者可以在 GameScene 加 Player&。
                if (e->type == ENT_LOOT) {
                    Loot* l = (Loot*)e;
                    float dist = (player.pos - l->pos).Length();
                    // 磁吸效果
                    if (dist < 5.0f) {
                        l->vel += (player.pos - l->pos).Normalized() * ((5.0f - dist) * 15.0f) * dt;
                    }
                    // 收集判断
                    if (dist < 1.0f) {
                        player.Collect(l->blockID);
                        l->active = false;
                    }
                }

                // [核心] 实体自我更新 (物理、AI、碰撞、生命周期)
                if (e->active) {
                    e->Update(scene);
                }

                // 清理死亡实体
                if (!e->active) {
                    // FallingBlock 的落地生成逻辑已经移入 FallingBlock::Update
                    // ExplosiveArrow 的爆炸生成逻辑已经移入 ExplosiveArrow::OnHit...
                    // 所以这里只需要简单移除
                    entities.erase(entities.begin() + i);
                }
            }

            g_renderer.DrawScene(world, player, entities, fps);
            Sleep(1);
        }
    }
    return 0;
}