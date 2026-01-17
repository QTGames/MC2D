#pragma once
#include <map>
#include <memory>
#include <vector>
#include "Blocks.h"

// Forward declarations
class World;
class Player;
class Entity;

// ==========================================
// UseContext - Context passed when using items
// ==========================================
struct UseContext {
    World& world;
    Player& player;
    std::vector<std::unique_ptr<Entity>>& entities;
    int targetX, targetY;
    float mouseWorldX, mouseWorldY;
};

// ==========================================
// Goods Base Class - Item behavior definition
// ==========================================
class Goods {
public:
    virtual ~Goods() {}
    virtual uint8_t GetID() const = 0;

    // Left click action (place/use), returns true if item should be consumed
    virtual bool OnLeftClick(UseContext& ctx) { return false; }

    // Right click action
    virtual bool OnRightClick(UseContext& ctx) { return false; }

    // Passive effect when item is in inventory
    virtual void OnPassiveUpdate(Player& player) {}
};

// ==========================================
// GoodsRegistry - Singleton item registry
// ==========================================
class GoodsRegistry {
    std::map<uint8_t, std::shared_ptr<Goods>> items;

public:
    static GoodsRegistry& Get() {
        static GoodsRegistry instance;
        return instance;
    }

    void Init();

    void Register(uint8_t id, std::shared_ptr<Goods> goods) {
        items[id] = goods;
    }

    Goods* Lookup(uint8_t id) {
        auto it = items.find(id);
        if (it != items.end()) return it->second.get();
        return nullptr;
    }
};