#pragma once
#include <memory>
#include <map>
#include <vector>
#include "Blocks.h"
#include "World.h"

// 前向声明
class Player;
class Entity;

// 上下文：使用物品时需要用到的所有数据
struct UseContext {
    World& world;
    Player& player;
    std::vector<std::unique_ptr<Entity>>& entities;
    int targetX, targetY;           // 鼠标指向的方块坐标
    float mouseWorldX, mouseWorldY; // 鼠标在世界中的精确坐标
};

// ==========================================
// [核心] 物品基类
// ==========================================
class Goods {
public:
    virtual ~Goods() {}

    // 左键点击 (返回 true 表示消耗了物品)
    virtual bool OnLeftClick(UseContext& ctx) { return false; }

    // 右键点击 (返回 true 表示处理了事件，不执行默认挖掘)
    virtual bool OnRightClick(UseContext& ctx) { return false; }

    // 被动效果：只要物品在背包里就会触发 (每帧调用)
    virtual void OnPassiveUpdate(Player& player) {}

    virtual uint8_t GetID() const = 0;
};

// ==========================================
// 物品注册表 (单例)
// ==========================================
class GoodsRegistry {
    std::map<uint8_t, std::shared_ptr<Goods>> items;
public:
    static GoodsRegistry& Get() {
        static GoodsRegistry instance;
        return instance;
    }

    void Register(uint8_t id, std::shared_ptr<Goods> item) {
        items[id] = item;
    }

    Goods* Lookup(uint8_t id) {
        if (items.find(id) != items.end()) return items[id].get();
        return nullptr;
    }

    // 初始化所有物品逻辑
    void Init();
};