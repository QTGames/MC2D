#define _CRT_SECURE_NO_WARNINGS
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
#include "Container.h"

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

// 射击冷却
float g_shootCooldown = 0.0f;

// [新增] 箱子UI状态
bool g_isChestUIOpen = false;
int g_openedChestX = 0;
int g_openedChestY = 0;

// ==========================================
// [新增] 箱子UI交互参数计算
// ==========================================
struct ChestUILayout {
    // 箱子区域
    float chestX, chestY, chestW, chestH;
    int chestCols, chestRows;

    // 玩家背包区域
    float invX, invY, invW, invH;
    int invCols, invRows;

    // 关闭按钮
    float closeBtnX, closeBtnY, closeBtnSize;

    // 槽位大小
    float slotSize, gap;

    void Calculate(int screenW, int screenH) {
        slotSize = 40.0f;
        gap = 5.0f;

        chestCols = 8;
        chestRows = 4;
        chestW = chestCols * (slotSize + gap);
        chestH = chestRows * (slotSize + gap);
        chestX = (screenW - chestW) / 2.0f;
        chestY = screenH / 2.0f + 50.0f;

        invCols = 10;
        invRows = 4;
        invW = invCols * (slotSize + gap);
        invH = invRows * (slotSize + gap);
        invX = (screenW - invW) / 2.0f;
        invY = chestY - invH - 60.0f;

        closeBtnSize = 30.0f;
        closeBtnX = chestX + chestW - 25.0f;
        closeBtnY = chestY + chestH + 10.0f;
    }

    // 检查点击是否在箱子槽位上，返回槽位索引，-1表示没点中
    int GetChestSlotAt(int mouseX, int mouseY) {
        if (mouseX < chestX || mouseX > chestX + chestW) return -1;
        if (mouseY < chestY || mouseY > chestY + chestH) return -1;

        int col = (int)((mouseX - chestX) / (slotSize + gap));
        int row = chestRows - 1 - (int)((mouseY - chestY) / (slotSize + gap));

        if (col < 0 || col >= chestCols || row < 0 || row >= chestRows) return -1;

        return row * chestCols + col;
    }

    // 检查点击是否在背包槽位上，返回槽位索引，-1表示没点中
    int GetInventorySlotAt(int mouseX, int mouseY) {
        if (mouseX < invX || mouseX > invX + invW) return -1;
        if (mouseY < invY || mouseY > invY + invH) return -1;

        int col = (int)((mouseX - invX) / (slotSize + gap));
        int row = invRows - 1 - (int)((mouseY - invY) / (slotSize + gap));

        if (col < 0 || col >= invCols || row < 0 || row >= invRows) return -1;

        return row * invCols + col;
    }

    // 检查是否点击了关闭按钮
    bool IsCloseButtonAt(int mouseX, int mouseY) {
        return mouseX >= closeBtnX && mouseX <= closeBtnX + closeBtnSize &&
            mouseY >= closeBtnY && mouseY <= closeBtnY + closeBtnSize;
    }
};

ChestUILayout g_chestLayout;

// ==========================================
// [新增] 处理箱子UI点击
// ==========================================
void HandleChestUIClick(Player& player, Container* chestContainer, int mouseX, int mouseY) {
    if (!chestContainer) return;

    g_chestLayout.Calculate(g_clientW, g_clientH);

    // 检查关闭按钮
    if (g_chestLayout.IsCloseButtonAt(mouseX, mouseY)) {
        // 如果光标上还有物品，放回背包
        if (player.cursorItem.id != AIR && player.cursorItem.count > 0) {
            // 尝试放回背包
            bool placed = false;
            for (auto& slot : player.inv) {
                if (slot.id == player.cursorItem.id) {
                    slot.count += player.cursorItem.count;
                    placed = true;
                    break;
                }
            }
            if (!placed) {
                for (auto& slot : player.inv) {
                    if (slot.id == AIR || slot.count == 0) {
                        slot = player.cursorItem;
                        placed = true;
                        break;
                    }
                }
            }
            // 如果放不下，物品丢失（简化处理）
            player.cursorItem = { AIR, 0 };
        }
        g_isChestUIOpen = false;
        return;
    }

    // 检查箱子槽位
    int chestSlot = g_chestLayout.GetChestSlotAt(mouseX, mouseY);
    if (chestSlot >= 0 && chestSlot < chestContainer->capacity) {
        InventorySlot& targetSlot = chestContainer->GetSlot(chestSlot);

        // 交换光标物品和槽位物品
        InventorySlot temp = player.cursorItem;
        player.cursorItem = targetSlot;
        targetSlot = temp;
        return;
    }

    // 检查背包槽位
    int invSlot = g_chestLayout.GetInventorySlotAt(mouseX, mouseY);
    if (invSlot >= 0 && invSlot < (int)player.inv.size()) {
        InventorySlot& targetSlot = player.inv[invSlot];

        // 交换光标物品和槽位物品
        InventorySlot temp = player.cursorItem;
        player.cursorItem = targetSlot;
        targetSlot = temp;
        return;
    }
}

// ==========================================
// 初始化史莱姆
// ==========================================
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

// ==========================================
// 玩家输入处理
// ==========================================
void ProcessPlayerInput(Player& player, float dt, World& w, std::vector<std::unique_ptr<Entity>>& entities, MouseState& mouse) {
    // 0. 更新冷却
    if (g_shootCooldown > 0.0f) g_shootCooldown -= dt;

    // [新增] 如果箱子UI打开，只处理UI交互
    if (g_isChestUIOpen) {
        if (mouse.leftClicked) {
            Container* chestContainer = w.GetChestContainer(g_openedChestX, g_openedChestY);
            if (chestContainer) {
                HandleChestUIClick(player, chestContainer, mouse.screenX, mouse.screenY);
            }
            else {
                // 箱子不存在了（被破坏了？），关闭UI
                g_isChestUIOpen = false;
            }
        }

        // ESC关闭UI
        if (GetAsyncKeyState(VK_ESCAPE) & 0x8000) {
            // 如果光标上有物品，放回背包
            if (player.cursorItem.id != AIR && player.cursorItem.count > 0) {
                bool placed = false;
                for (auto& slot : player.inv) {
                    if (slot.id == player.cursorItem.id) {
                        slot.count += player.cursorItem.count;
                        placed = true;
                        break;
                    }
                }
                if (!placed) {
                    for (auto& slot : player.inv) {
                        if (slot.id == AIR || slot.count == 0) {
                            slot = player.cursorItem;
                            placed = true;
                            break;
                        }
                    }
                }
                player.cursorItem = { AIR, 0 };
            }
            // 【重要修复】关闭标记必须在if内
            g_isChestUIOpen = false;
        }

        mouse.leftClicked = false;
        mouse.rightClicked = false;
        return; // UI打开时不处理游戏输入
    }

    // 1. 应用物品被动效果
    player.speedMultiplier = 1.0f;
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

    // 3. UI交互 (滚轮切物品)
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

    // 4. 世界交互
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

            // [右键] 尝试交互或挖掘
            if (mouse.rightClicked) {
                uint8_t targetBlockID = w.GetBlock(player.targetX, player.targetY);

                // [新增] 首先检查目标方块是否可交互（如箱子）
                Block* targetBlock = BlockRegistry::Get().GetBlock(targetBlockID);
                bool interacted = false;

                if (targetBlock && targetBlockID != AIR) {
                    interacted = targetBlock->OnInteract(w, player.targetX, player.targetY, player);
                }

                // 如果方块没有处理交互，则执行物品的右键功能或默认挖掘
                if (!interacted) {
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
    HWND hWnd = CreateWindowExA(0, "GLCraft", "Minecraft 2D - Chest System", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, INIT_WINDOW_W, INIT_WINDOW_H, 0, 0, hInstance, 0);

    g_renderer.Init(hWnd);

    // [新增] 初始化方块注册表
    BlockRegistry::Get().Init();

    GoodsRegistry::Get().Init();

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

            // [修改] 只有在UI未打开时ESC才退出游戏
            if (!g_isChestUIOpen && (GetAsyncKeyState(VK_ESCAPE) & 0x8000)) break;

            // 1. 构建游戏场景上下文
            GameScene scene{ world, entities, dt };

            // 2. 处理玩家输入
            ProcessPlayerInput(player, dt, world, entities, g_mouse);

            // 3. 玩家更新（只在UI未打开时）
            if (!g_isChestUIOpen) {
                player.Update(scene);
            }

            // 4. 实体更新循环（只在UI未打开时）
            if (!g_isChestUIOpen) {
                for (int i = entities.size() - 1; i >= 0; i--) {
                    Entity* e = entities[i].get();

                    if (e->type == ENT_LOOT) {
                        Loot* l = (Loot*)e;
                        float dist = (player.pos - l->pos).Length();
                        if (dist < 5.0f) {
                            l->vel += (player.pos - l->pos).Normalized() * ((5.0f - dist) * 15.0f) * dt;
                        }
                        if (dist < 1.0f) {
                            player.Collect(l->blockID);
                            l->active = false;
                        }
                    }

                    if (e->active) {
                        e->Update(scene);
                    }

                    if (!e->active) {
                        entities.erase(entities.begin() + i);
                    }
                }
            }

            // 5. 渲染
            g_renderer.DrawScene(world, player, entities, fps);

            // [新增] 如果箱子UI打开，绘制箱子界面
            if (g_isChestUIOpen) {
                Container* chestContainer = world.GetChestContainer(g_openedChestX, g_openedChestY);
                if (chestContainer) {
                    g_renderer.DrawChestUI(player, chestContainer, g_mouse.screenX, g_mouse.screenY);
                }
                else {
                    // 箱子被破坏了，关闭UI
                    g_isChestUIOpen = false;
                }
            }

            // 统一交换缓冲区
            g_renderer.SwapBuffer();

            Sleep(1);
        }
    }
    return 0;
}