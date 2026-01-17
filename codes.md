# 项目代码汇总

生成的目录路径: `D:\开发区\阶段性完成的工程\C++\mc2d第二次开发\mc2d第二次开发\mc2d第二次开发`

---

## Blocks.cpp

```cpp
#include "Blocks.h"
#include "World.h"

// ==========================================
// Block Base Class Implementation
// ==========================================
void Block::OnBreak(World& world, int x, int y) {
    // Default behavior: remove TileEntity (if any)
    world.RemoveTileEntity(x, y);
}

// ==========================================
// ChestBlock Implementation
// ==========================================
ChestBlock::ChestBlock()
    : Block(CHEST, "Chest", true, 0.6f, 0.4f, 0.2f) {}

bool ChestBlock::OnInteract(World& world, int x, int y, Player& player) {
    // Open chest UI logic is handled in main.cpp via global variables
    // Return true to indicate interaction succeeded, blocking default dig behavior

    // Ensure chest has corresponding TileEntity
    TileEntity* te = world.GetTileEntity(x, y);
    if (!te) {
        // If TileEntity doesn't exist, create one
        world.CreateChestTileEntity(x, y);
    }

    // Set global UI state (defined in main.cpp)
    extern bool g_isChestUIOpen;
    extern int g_openedChestX;
    extern int g_openedChestY;

    g_isChestUIOpen = true;
    g_openedChestX = x;
    g_openedChestY = y;

    return true; // Intercept default behavior
}

void ChestBlock::OnBreak(World& world, int x, int y) {
    // Get chest container to drop all items
    Container* chestContainer = world.GetChestContainer(x, y);
    if (chestContainer) {
        // Spawn loot for each item in the chest
        for (int i = 0; i < chestContainer->capacity; i++) {
            InventorySlot& slot = chestContainer->GetSlot(i);
            if (slot.id != AIR && slot.count > 0) {
                // Spawn one loot entity per item (for proper physics)
                for (int j = 0; j < slot.count; j++) {
                    // Random scatter velocity for explosion-like effect
                    float velX = (rand() % 20 - 10) * 0.5f;  // -5 to 5
                    float velY = 5.0f + (rand() % 10) * 0.5f; // 5 to 10 (upward)
                    world.AddPendingLoot(x + 0.5f, y + 0.5f, slot.id, 1, velX, velY);
                }
            }
        }
    }

    // Also drop the chest block itself
    float chestVelX = (rand() % 10 - 5) * 0.3f;
    float chestVelY = 5.0f + (rand() % 5) * 0.5f;
    world.AddPendingLoot(x + 0.5f, y + 0.5f, CHEST, 1, chestVelX, chestVelY);

    // Close UI if this chest was open
    extern bool g_isChestUIOpen;
    extern int g_openedChestX;
    extern int g_openedChestY;

    if (g_isChestUIOpen && g_openedChestX == x && g_openedChestY == y) {
        g_isChestUIOpen = false;
    }

    // Remove TileEntity
    world.RemoveTileEntity(x, y);
}

void ChestBlock::OnPlace(World& world, int x, int y) {
    // Automatically create TileEntity when chest is placed
    world.CreateChestTileEntity(x, y);
}

// ==========================================
// BlockRegistry Implementation
// ==========================================
void BlockRegistry::Init() {
    if (initialized) return;

    // Register air (special handling)
    blocks[AIR] = std::make_unique<BasicBlock>(AIR, "Air", false, 0.0f, 0.0f, 0.0f);

    // Register various blocks
    blocks[DIRT] = std::make_unique<DirtBlock>();
    blocks[GRASS] = std::make_unique<GrassBlock>();
    blocks[STONE] = std::make_unique<StoneBlock>();
    blocks[LOG] = std::make_unique<LogBlock>();
    blocks[LEAVES] = std::make_unique<LeavesBlock>();
    blocks[FLOWER] = std::make_unique<FlowerBlock>();
    blocks[SAND] = std::make_unique<SandBlock>();
    blocks[BEDROCK] = std::make_unique<BedrockBlock>();
    blocks[SNOW] = std::make_unique<SnowBlock>();

    // [Core] Register chest
    blocks[CHEST] = std::make_unique<ChestBlock>();

    // Register non-block items (bow, arrows, etc.) - use basic block type as placeholder
    blocks[BOW] = std::make_unique<BasicBlock>(BOW, "Bow", false, 0.5f, 0.3f, 0.1f);
    blocks[ARROW] = std::make_unique<BasicBlock>(ARROW, "Arrow", false, 0.9f, 0.9f, 0.9f);
    blocks[EXPLOSIVE_ARROW] = std::make_unique<BasicBlock>(EXPLOSIVE_ARROW, "Explosive Arrow", false, 1.0f, 0.2f, 0.2f);

    initialized = true;
}

Block* BlockRegistry::GetBlock(uint8_t id) {
    if (!initialized) Init();
    if (id < blocks.size() && blocks[id]) {
        return blocks[id].get();
    }
    return blocks[AIR].get();
}

void BlockRegistry::GetBlockColor(uint8_t id, float& r, float& g, float& b) {
    Block* block = GetBlock(id);
    if (block) {
        r = block->color.r;
        g = block->color.g;
        b = block->color.b;
    }
    else {
        r = g = b = 1.0f;
    }
}
```

---

## Blocks.h

```cpp
#pragma once
#include <cstdint>
#include <cmath>
#include <vector>
#include <string>
#include <memory>
#include <map>

// ==========================================
// Basic Math Structures
// ==========================================
struct Vec2 {
    float x, y;
    Vec2(float _x = 0, float _y = 0) : x(_x), y(_y) {}
    Vec2 operator+(const Vec2& v) const { return Vec2(x + v.x, y + v.y); }
    Vec2 operator-(const Vec2& v) const { return Vec2(x - v.x, y - v.y); }
    Vec2 operator*(float s) const { return Vec2(x * s, y * s); }
    Vec2& operator+=(const Vec2& v) { x += v.x; y += v.y; return *this; }
    float Length() const { return sqrt(x * x + y * y); }
    Vec2 Normalized() const { float l = Length(); return l > 0 ? Vec2(x / l, y / l) : Vec2(0, 0); }
};

struct MouseState {
    int screenX, screenY;
    bool leftDown, rightDown;
    bool leftClicked, rightClicked;
};

// ==========================================
// Block/Item ID Definitions
// ==========================================
const int MAP_WIDTH = 2048;
const int MAP_HEIGHT = 256;

enum BlockID : uint8_t {
    AIR = 0, DIRT, GRASS, STONE, LOG, LEAVES, FLOWER, SAND, BEDROCK, SNOW,
    CHEST,          // Chest block
    BOW, ARROW, EXPLOSIVE_ARROW,
    COUNT
};

struct InventorySlot {
    uint8_t id;
    int count;

    InventorySlot() : id(0), count(0) {}
    InventorySlot(uint8_t _id, int _count) : id(_id), count(_count) {}
};

// ==========================================
// TileEntity (Base class for block entities)
// Stores extra data for blocks (like items in a chest)
// ==========================================
class TileEntity {
public:
    int x, y;  // Position coordinates
    TileEntity(int _x = 0, int _y = 0) : x(_x), y(_y) {}
    virtual ~TileEntity() {}
};

// ==========================================
// Block (Base class for block behavior)
// Uses flyweight pattern - one instance per block type
// ==========================================
class World;  // Forward declaration
class Player;

class Block {
public:
    uint8_t id;
    std::string name;
    bool solid;
    struct { float r, g, b; } color;

    Block(uint8_t _id, const std::string& _name, bool _solid, float r, float g, float b)
        : id(_id), name(_name), solid(_solid), color({ r, g, b }) {}
    virtual ~Block() {}

    // [Core] Interaction event. Returns true to intercept default behavior (place/break)
    virtual bool OnInteract(World& world, int x, int y, Player& player) { return false; }

    // [Core] Called when block is broken (for dropping items or destroying TileEntity)
    virtual void OnBreak(World& world, int x, int y);

    // [Core] Called when block is placed
    virtual void OnPlace(World& world, int x, int y) {}
};

// ==========================================
// Specific Block Subclasses
// ==========================================

// Basic block (no special behavior)
class BasicBlock : public Block {
public:
    BasicBlock(uint8_t _id, const std::string& _name, bool _solid, float r, float g, float b)
        : Block(_id, _name, _solid, r, g, b) {}
};

// Dirt block
class DirtBlock : public BasicBlock {
public:
    DirtBlock() : BasicBlock(DIRT, "Dirt", true, 0.55f, 0.27f, 0.07f) {}
};

// Grass block
class GrassBlock : public BasicBlock {
public:
    GrassBlock() : BasicBlock(GRASS, "Grass", true, 0.2f, 0.8f, 0.2f) {}
};

// Stone block
class StoneBlock : public BasicBlock {
public:
    StoneBlock() : BasicBlock(STONE, "Stone", true, 0.5f, 0.5f, 0.5f) {}
};

// Log block
class LogBlock : public BasicBlock {
public:
    LogBlock() : BasicBlock(LOG, "Log", true, 0.4f, 0.2f, 0.0f) {}
};

// Leaves block
class LeavesBlock : public BasicBlock {
public:
    LeavesBlock() : BasicBlock(LEAVES, "Leaves", true, 0.1f, 0.6f, 0.1f) {}
};

// Flower block
class FlowerBlock : public BasicBlock {
public:
    FlowerBlock() : BasicBlock(FLOWER, "Flower", false, 1.0f, 0.2f, 0.2f) {}
};

// Sand block
class SandBlock : public BasicBlock {
public:
    SandBlock() : BasicBlock(SAND, "Sand", true, 0.9f, 0.9f, 0.6f) {}
};

// Bedrock block
class BedrockBlock : public BasicBlock {
public:
    BedrockBlock() : BasicBlock(BEDROCK, "Bedrock", true, 0.1f, 0.1f, 0.1f) {}
};

// Snow block
class SnowBlock : public BasicBlock {
public:
    SnowBlock() : BasicBlock(SNOW, "Snow", true, 0.95f, 0.95f, 1.0f) {}
};

// Chest block (special: interactive, has TileEntity)
class ChestBlock : public Block {
public:
    ChestBlock();
    bool OnInteract(World& world, int x, int y, Player& player) override;
    void OnBreak(World& world, int x, int y) override;
    void OnPlace(World& world, int x, int y) override;
};

// ==========================================
// Block Registry (Singleton)
// ==========================================
class BlockRegistry {
    std::vector<std::unique_ptr<Block>> blocks;
    bool initialized = false;

public:
    static BlockRegistry& Get() {
        static BlockRegistry instance;
        return instance;
    }

    void Init();
    Block* GetBlock(uint8_t id);

    // Get block color (for rendering)
    void GetBlockColor(uint8_t id, float& r, float& g, float& b);

private:
    BlockRegistry() { blocks.resize(COUNT); }
};
```

---

## Container.h

```cpp
#pragma once
#include <vector>
#include <cstdint>
#include "Blocks.h"

// ==========================================
// Container (Base class for inventory systems)
// Manages a set of item slots, used by player inventory and chests
// ==========================================
class Container {
public:
    std::vector<InventorySlot> slots;
    int capacity;
    std::string name;  // Container name (for UI display)

    Container(int cap, const std::string& _name = "Container")
        : capacity(cap), name(_name) {
        slots.resize(cap, InventorySlot(0, 0)); // 0 = AIR
    }

    virtual ~Container() {}

    // Try to add item, returns actually added count
    int AddItem(uint8_t id, int count) {
        if (id == AIR || count <= 0) return 0;

        int remaining = count;

        // 1. First find existing stacks
        for (auto& slot : slots) {
            if (slot.id == id && slot.count > 0) {
                slot.count += remaining;
                return count; // All added successfully
            }
        }

        // 2. Find empty slot
        for (auto& slot : slots) {
            if (slot.id == AIR || slot.count == 0) {
                slot.id = id;
                slot.count = remaining;
                return count; // All added successfully
            }
        }

        return count - remaining; // Return actual added count (0 if full)
    }

    // Try to remove item, returns actually removed count
    int RemoveItem(uint8_t id, int count) {
        if (id == AIR || count <= 0) return 0;

        int remaining = count;

        for (auto& slot : slots) {
            if (slot.id == id && slot.count > 0) {
                int toRemove = (slot.count >= remaining) ? remaining : slot.count;
                slot.count -= toRemove;
                remaining -= toRemove;

                if (slot.count == 0) {
                    slot.id = AIR;
                }

                if (remaining == 0) break;
            }
        }

        return count - remaining;
    }

    // Get slot at index
    InventorySlot& GetSlot(int index) {
        if (index >= 0 && index < (int)slots.size()) {
            return slots[index];
        }
        static InventorySlot empty(0, 0);
        return empty;
    }

    // Set slot at index
    void SetSlot(int index, uint8_t id, int count) {
        if (index >= 0 && index < (int)slots.size()) {
            slots[index].id = id;
            slots[index].count = count;
        }
    }

    // Check if container is empty
    bool IsEmpty() const {
        for (const auto& slot : slots) {
            if (slot.id != AIR && slot.count > 0) return false;
        }
        return true;
    }

    // Check if container is full
    bool IsFull() const {
        for (const auto& slot : slots) {
            if (slot.id == AIR || slot.count == 0) return false;
        }
        return true;
    }

    // Get total count of specific item
    int CountItem(uint8_t id) const {
        int total = 0;
        for (const auto& slot : slots) {
            if (slot.id == id) total += slot.count;
        }
        return total;
    }

    // Clear container
    void Clear() {
        for (auto& slot : slots) {
            slot.id = AIR;
            slot.count = 0;
        }
    }
};

// ==========================================
// ChestTileEntity (Chest container - inherits from TileEntity and Container)
// ==========================================
class ChestTileEntity : public TileEntity, public Container {
public:
    ChestTileEntity(int _x = 0, int _y = 0)
        : TileEntity(_x, _y), Container(32, "Chest") {} // 32 slot capacity
};
```

---

## Entities.h

```cpp
#pragma once
#include <vector>
#include <memory>
#include <cmath>
#include <windows.h>
#include "World.h"
#include "Blocks.h"

// Forward declaration
class Entity;

// Game scene context
struct GameScene {
    World& world;
    std::vector<std::unique_ptr<Entity>>& entities;
    float dt;
};

enum EntityType { ENT_PLAYER, ENT_LOOT, ENT_FALLING_BLOCK, ENT_ARROW, ENT_SLIME };

const float GRAVITY = 60.0f;
const float PI = 3.14159265f;

// Loot lifetime in seconds - changed from 60 to 30 seconds
const float LOOT_LIFETIME = 30.0f;

// ==========================================
// Entity Base Class
// ==========================================
class Entity {
public:
    static int NextID() { static int _id = 0; return ++_id; }
    int id;
    EntityType type;
    Vec2 pos, vel, size;
    bool grounded = false;
    bool active = true;
    float mass = 1.0f;

    Entity(EntityType t, Vec2 p, Vec2 s) : type(t), pos(p), size(s), id(NextID()) {}
    virtual ~Entity() {}

    virtual void Update(GameScene& scene) {
        vel.y -= GRAVITY * scene.dt;
        if (vel.y < -40) vel.y = -40;

        pos.x += vel.x * scene.dt;
        Resolve(scene.world, true);
        pos.y += vel.y * scene.dt;
        grounded = false;
        Resolve(scene.world, false);

        if (grounded) vel.x *= 0.5f; else vel.x *= 0.95f;
    }

    void Resolve(World& w, bool onX) {
        int minX = (int)floor(pos.x - size.x / 2 + 0.05f);
        int maxX = (int)floor(pos.x + size.x / 2 - 0.05f);
        int minY = (int)floor(pos.y);
        int maxY = (int)floor(pos.y + size.y - 0.05f);

        for (int x = minX; x <= maxX; x++) {
            for (int y = minY; y <= maxY; y++) {
                if (w.IsSolid(x, y)) {
                    if (onX) {
                        if (vel.x > 0) pos.x = x - size.x / 2 - 0.001f;
                        else pos.x = x + 1 + size.x / 2 + 0.001f;
                        vel.x = 0;
                    }
                    else {
                        if (vel.y > 0) { pos.y = y - size.y - 0.001f; vel.y = 0; }
                        else { pos.y = (float)(y + 1); vel.y = 0; grounded = true; }
                    }
                    return;
                }
            }
        }
    }

    bool Intersects(const Entity* other) const {
        return (std::abs(pos.x - other->pos.x) * 2 < (size.x + other->size.x)) &&
            (std::abs(pos.y + size.y / 2 - (other->pos.y + other->size.y / 2)) * 2 < (size.y + other->size.y));
    }
};

// ==========================================
// Arrow Base Class
// ==========================================
class Arrow : public Entity {
public:
    bool isStuck = false;
    int stuckToEntityID = 0;
    Vec2 stickOffset;
    float stuckTime = 0.0f;
    float rotation = 0.0f;
    int stuckGridX = 0;
    int stuckGridY = 0;

    struct { float r, g, b; } renderColor;

    Arrow(Vec2 p, Vec2 v) : Entity(ENT_ARROW, p, Vec2(0.8f, 0.2f)) {
        vel = v;
        mass = 0.2f;
        renderColor = { 1.0f, 1.0f, 1.0f };
    }

    virtual void OnHitBlock(GameScene& scene, int x, int y) {
        isStuck = true;
        vel = Vec2(0, 0);
        stuckGridX = x;
        stuckGridY = y;
        scene.world.AddStuckArrow(x, y, this);
    }

    virtual void OnHitEntity(GameScene& scene, Entity* target) {
        target->vel += vel * (mass / target->mass);
        target->vel.y += 5.0f;
        target->grounded = false;

        stuckToEntityID = target->id;
        stickOffset = pos - target->pos;
        vel = Vec2(0, 0);
        stuckTime = 0.0f;
    }

    void Update(GameScene& scene) override {
        if (stuckToEntityID != 0) {
            stuckTime += scene.dt;
            if (stuckTime > 10.0f) active = false;

            Entity* host = nullptr;
            for (auto& e : scene.entities) { if (e->id == stuckToEntityID) { host = e.get(); break; } }

            if (host && host->active) pos = host->pos + stickOffset;
            else { stuckToEntityID = 0; vel = Vec2(0, -5.0f); }
            return;
        }

        if (isStuck) {
            stuckTime += scene.dt;
            if (stuckTime > 10.0f) active = false;
            return;
        }

        if (vel.Length() > 0.1f) rotation = atan2(vel.y, vel.x) * 180.0f / PI;
        vel.y -= GRAVITY * scene.dt * 0.5f;

        Vec2 nextPos = pos + vel * scene.dt;

        for (auto& target : scene.entities) {
            if (target.get() == this) continue;
            if (target->type == ENT_SLIME && target->active) {
                if (Intersects(target.get())) {
                    OnHitEntity(scene, target.get());
                    return;
                }
            }
        }

        Vec2 tipPos = nextPos + vel.Normalized() * (size.x * 0.5f);
        int gridX = (int)floor(tipPos.x);
        int gridY = (int)floor(tipPos.y);

        if (scene.world.IsSolid(gridX, gridY)) {
            pos = nextPos;
            OnHitBlock(scene, gridX, gridY);
        }
        else {
            pos = nextPos;
        }
    }
};

class NormalArrow : public Arrow {
public:
    NormalArrow(Vec2 p, Vec2 v) : Arrow(p, v) {
        renderColor = { 1.0f, 1.0f, 1.0f };
    }
    void OnHitEntity(GameScene& scene, Entity* target) override {
        Arrow::OnHitEntity(scene, target);
    }
};

class ExplosiveArrow : public Arrow {
public:
    ExplosiveArrow(Vec2 p, Vec2 v) : Arrow(p, v) {
        renderColor = { 1.0f, 0.2f, 0.2f };
    }
    void OnHitBlock(GameScene& scene, int x, int y) override {
        scene.world.Explode(pos, 14.0f, 25.0f, scene);
        active = false;
    }
    void OnHitEntity(GameScene& scene, Entity* target) override {
        scene.world.Explode(pos, 4.0f, 25.0f, scene);
        active = false;
    }
};

class Slime : public Entity {
public:
    float hp;
    float maxHp;
    float jumpTimer;
    float timeToNextJump;

    Slime(Vec2 p) : Entity(ENT_SLIME, p, Vec2(1, 1)) {
        float scale = 0.8f + (rand() % 18) / 10.0f;
        size = Vec2(scale, scale);
        mass = scale * scale * 2.0f;
        maxHp = 30.0f * scale;
        hp = maxHp;
        jumpTimer = 0;
        timeToNextJump = 1.0f + (rand() % 20) / 10.0f;
    }

    void Update(GameScene& scene) override {
        Entity::Update(scene);
        if (grounded) {
            jumpTimer += scene.dt;
            if (jumpTimer > timeToNextJump) {
                float jumpDir = (rand() % 2 == 0) ? -1.0f : 1.0f;
                vel.y = 15.0f;
                vel.x = jumpDir * 5.0f;
                jumpTimer = 0;
                timeToNextJump = 1.0f + (rand() % 20) / 10.0f;
            }
        }
    }

    void TakeDamage(float dmg) {
        hp -= dmg;
        if (hp <= 0) active = false;
    }
};

// ==========================================
// Loot Entity - Item drop
// ==========================================
class Loot : public Entity {
public:
    uint8_t blockID;
    float liveTime = 0;

    // Default constructor - random velocity
    Loot(Vec2 p, uint8_t id) : Entity(ENT_LOOT, p, Vec2(0.4f, 0.4f)), blockID(id) {
        vel.x = (rand() % 10 - 5) * 1.0f;
        vel.y = 5.0f;
    }

    // Constructor with custom velocity - for chest drops and explosions
    Loot(Vec2 p, uint8_t id, Vec2 initialVel) : Entity(ENT_LOOT, p, Vec2(0.4f, 0.4f)), blockID(id) {
        vel = initialVel;
    }

    void Update(GameScene& scene) override {
        Entity::Update(scene);
        liveTime += scene.dt;
        // Despawn after LOOT_LIFETIME seconds (30 seconds)
        if (liveTime > LOOT_LIFETIME) active = false;
    }
};

class FallingBlock : public Entity {
public:
    uint8_t blockID;
    FallingBlock(Vec2 p, uint8_t id) : Entity(ENT_FALLING_BLOCK, p, Vec2(0.98f, 0.98f)), blockID(id) {}
    void Update(GameScene& scene) override {
        Entity::Update(scene);
        if (grounded && abs(vel.y) < 0.1f) {
            int bx = (int)floor(pos.x);
            int by = (int)round(pos.y);
            if (scene.world.IsSolid(bx, by)) by++;
            scene.world.SetBlock(bx, by, blockID);
            active = false;
        }
    }
};

// ==========================================
// Player Class
// ==========================================
class Player : public Entity {
public:
    int slot = 0;
    std::vector<InventorySlot> inv;
    Vec2 camPos;
    int targetX = 0, targetY = 0;
    bool hasTarget = false;
    int uiOffset = 0;
    const int UI_VISIBLE_SLOTS = 12;
    float baseSpeed = 80.0f;
    float speedMultiplier = 1.0f;

    // Cursor item for UI drag-drop
    InventorySlot cursorItem;

    Player(Vec2 p) : Entity(ENT_PLAYER, p, Vec2(0.6f, 1.8f)), cursorItem(AIR, 0) {
        mass = 80.0f;
        inv.push_back({ BOW, 1 });
        inv.push_back({ ARROW, 64 });
        inv.push_back({ EXPLOSIVE_ARROW, 64 });
        inv.push_back({ CHEST, 10 });  // Give player 10 chests
        uint8_t types[] = { DIRT, STONE, LOG, LEAVES, FLOWER, SAND, SNOW, GRASS, BEDROCK };
        int typeCount = sizeof(types) / sizeof(uint8_t);
        for (int i = 0; i < 97; i++) {
            uint8_t t = types[i % typeCount];
            inv.push_back({ t, (i % 64) + 1 });
        }
    }

    float GetCurrentSpeed() const { return baseSpeed * speedMultiplier; }

    void Collect(uint8_t id) {
        if (id == AIR) return;
        bool found = false;
        for (auto& s : inv) { if (s.id == id) { s.count++; found = true; break; } }
        if (!found) inv.push_back({ id, 1 });
    }

    void UpdateCamera() {
        float targetCamX = pos.x;
        float targetCamY = pos.y + 10.0f;
        camPos.x += (targetCamX - camPos.x) * 0.1f;
        camPos.y += (targetCamY - camPos.y) * 0.1f;
        if (camPos.y < 30.0f) camPos.y = 30.0f;
        if (camPos.y > 256 - 30.0f) camPos.y = 256 - 30.0f;
        if (camPos.x < 30.0f) camPos.x = 30.0f;
    }

    // Get currently selected slot
    InventorySlot& GetSelectedSlot() {
        if (slot >= 0 && slot < (int)inv.size()) {
            return inv[slot];
        }
        static InventorySlot empty(AIR, 0);
        return empty;
    }
};
```

---

## Goods.cpp

```cpp
#include "Goods.h"
#include "Entities.h"
#include <cmath>

extern float g_shootCooldown;

// ==========================================
// 1. Generic Block Item (placeable)
// ==========================================
class BlockGoods : public Goods {
    uint8_t blockID;
public:
    BlockGoods(uint8_t id) : blockID(id) {}
    uint8_t GetID() const override { return blockID; }

    bool OnLeftClick(UseContext& ctx) override {
        // AABB collision detection: prevent placing block where player stands
        bool playerHit = (ctx.targetX >= floor(ctx.player.pos.x - ctx.player.size.x / 2) &&
            ctx.targetX <= floor(ctx.player.pos.x + ctx.player.size.x / 2) &&
            ctx.targetY >= floor(ctx.player.pos.y) &&
            ctx.targetY <= floor(ctx.player.pos.y + ctx.player.size.y));

        if (!playerHit && !ctx.world.IsSolid(ctx.targetX, ctx.targetY)) {
            ctx.world.SetBlock(ctx.targetX, ctx.targetY, blockID);
            World::CheckAndSpawnFallingSand(ctx.targetX, ctx.targetY, ctx.world, ctx.entities);

            // Process any pending loots from block placement (shouldn't happen for normal blocks)
            ProcessPendingLoots(ctx.world, ctx.entities);

            return true; // Consume one item
        }
        return false;
    }

private:
    void ProcessPendingLoots(World& w, std::vector<std::unique_ptr<Entity>>& entities) {
        std::vector<PendingLoot>& pending = w.GetPendingLoots();
        for (auto& pl : pending) {
            auto loot = std::make_unique<Loot>(
                Vec2(pl.x, pl.y),
                pl.blockID,
                Vec2(pl.velX, pl.velY)
            );
            entities.push_back(std::move(loot));
        }
        w.ClearPendingLoots();
    }
};

// ==========================================
// 2. Special Item: Flower (passive speed boost)
// ==========================================
class FlowerGoods : public BlockGoods {
public:
    FlowerGoods() : BlockGoods(FLOWER) {}

    void OnPassiveUpdate(Player& player) override {
        player.speedMultiplier *= 1.0f;
    }
};

// ==========================================
// 3. Chest Item (placeable, creates TileEntity on placement)
// ==========================================
class ChestGoods : public Goods {
public:
    uint8_t GetID() const override { return CHEST; }

    bool OnLeftClick(UseContext& ctx) override {
        // AABB collision detection
        bool playerHit = (ctx.targetX >= floor(ctx.player.pos.x - ctx.player.size.x / 2) &&
            ctx.targetX <= floor(ctx.player.pos.x + ctx.player.size.x / 2) &&
            ctx.targetY >= floor(ctx.player.pos.y) &&
            ctx.targetY <= floor(ctx.player.pos.y + ctx.player.size.y));

        if (!playerHit && !ctx.world.IsSolid(ctx.targetX, ctx.targetY)) {
            // SetBlock will automatically call ChestBlock::OnPlace to create TileEntity
            ctx.world.SetBlock(ctx.targetX, ctx.targetY, CHEST);
            return true; // Consume one item
        }
        return false;
    }
};

// ==========================================
// 4. Weapon: Bow (shoots arrows from inventory)
// ==========================================
class BowGoods : public Goods {
public:
    uint8_t GetID() const override { return BOW; }

    bool OnLeftClick(UseContext& ctx) override {
        if (g_shootCooldown > 0.0f) return false;

        std::vector<int> ammoSlots;
        for (int i = 0; i < (int)ctx.player.inv.size(); i++) {
            if (ctx.player.inv[i].count > 0 &&
                (ctx.player.inv[i].id == ARROW || ctx.player.inv[i].id == EXPLOSIVE_ARROW)) {
                ammoSlots.push_back(i);
            }
        }

        if (!ammoSlots.empty()) {
            int slotIdx = ammoSlots[rand() % ammoSlots.size()];
            uint8_t ammoID = ctx.player.inv[slotIdx].id;

            ctx.player.inv[slotIdx].count--;

            Vec2 origin = ctx.player.pos + Vec2(0, ctx.player.size.y * 0.2f);
            Vec2 target(ctx.mouseWorldX, ctx.mouseWorldY);
            Vec2 dir = (target - origin).Normalized();
            Vec2 velocity = dir * 40.0f;

            if (ammoID == EXPLOSIVE_ARROW) {
                ctx.entities.push_back(std::make_unique<ExplosiveArrow>(origin, velocity));
            }
            else {
                ctx.entities.push_back(std::make_unique<NormalArrow>(origin, velocity));
            }

            g_shootCooldown = 0.5f;
            return false;
        }
        return false;
    }
};

// ==========================================
// 5. Weapon: Arrow (only used as ammo)
// ==========================================
class ArrowGoods : public Goods {
    uint8_t id;
public:
    ArrowGoods(uint8_t _id) : id(_id) {}
    uint8_t GetID() const override { return id; }

    bool OnLeftClick(UseContext& ctx) override { return false; }
};

// ==========================================
// Registry Initialization
// ==========================================
void GoodsRegistry::Init() {
    // Register all blocks
    auto RegBlock = [&](uint8_t id) { Register(id, std::make_shared<BlockGoods>(id)); };
    RegBlock(DIRT); RegBlock(STONE); RegBlock(LOG); RegBlock(LEAVES);
    RegBlock(SAND); RegBlock(SNOW); RegBlock(GRASS); RegBlock(BEDROCK);

    // Register special items
    Register(FLOWER, std::make_shared<FlowerGoods>());
    Register(BOW, std::make_shared<BowGoods>());
    Register(ARROW, std::make_shared<ArrowGoods>(ARROW));
    Register(EXPLOSIVE_ARROW, std::make_shared<ArrowGoods>(EXPLOSIVE_ARROW));

    // Register chest
    Register(CHEST, std::make_shared<ChestGoods>());
}
```

---

## Goods.h

```cpp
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
```

---

## Renderer.cpp

```cpp
#define _CRT_SECURE_NO_WARNINGS
#define NOMINMAX 

#include "Renderer.h"
#include "Blocks.h"
#include <gl/GL.h>
#include <gl/GLU.h>
#include <cstdio>
#include <map>
#include <string>
#include <cmath>
#include <algorithm>
#include <cstdarg>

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

// 内部单例：方块渲染注册表
class RenderBlockRegistry {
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
            Reg(CHEST, { 0.6f, 0.4f, 0.2f });  // [新增] 箱子
            Reg(ARROW, { 0.9f, 0.9f, 0.9f });
            Reg(EXPLOSIVE_ARROW, { 1.0f, 0.2f, 0.2f });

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

// [新增] 绘制单个物品槽
void Renderer::DrawSlot(float x, float y, float size, const InventorySlot& slot, bool selected) {
    // 槽位边框
    if (selected) {
        glColor3f(1.0f, 1.0f, 0.0f);  // 黄色边框
    } else {
        glColor3f(0.4f, 0.4f, 0.4f);  // 灰色边框
    }
    glRectf(x - 2, y - 2, x + size + 2, y + size + 2);
    
    // 槽位背景
    glColor3f(0.15f, 0.15f, 0.15f);
    glRectf(x, y, x + size, y + size);
    
    // 绘制物品
    if (slot.id != AIR && slot.count > 0) {
        if (slot.id == BOW) {
            // 弓特殊绘制
            glDisable(GL_TEXTURE_2D);
            glColor3f(0.5f, 0.3f, 0.1f);
            glRectf(x + 4, y + 4, x + size - 4, y + size - 4);
            glColor3f(1.0f, 1.0f, 1.0f);
            glPrint(x + 5, y + size / 2 - 5, "BOW");
        } else {
            // 普通物品
            glEnable(GL_TEXTURE_2D);
            glColor3f(1.0f, 1.0f, 1.0f);
            DrawTexturedRect(x + 2, y + 2, size - 4, size - 4, RenderBlockRegistry::Get(slot.id).textureID);
            glDisable(GL_TEXTURE_2D);
        }
        
        // 绘制数量
        glColor3f(1.0f, 1.0f, 1.0f);
        glPrint(x + 2, y + 2, "%d", slot.count);
    }
}

// [新增] 绘制按钮
void Renderer::DrawButton(float x, float y, float w, float h, const char* text, bool hovered) {
    if (hovered) {
        glColor3f(0.8f, 0.3f, 0.3f);  // 高亮红色
    } else {
        glColor3f(0.6f, 0.2f, 0.2f);  // 普通红色
    }
    glRectf(x, y, x + w, y + h);
    
    // 边框
    glColor3f(0.2f, 0.1f, 0.1f);
    glLineWidth(2.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
    glLineWidth(1.0f);
    
    // 文字
    glColor3f(1.0f, 1.0f, 1.0f);
    glPrint(x + w/2 - 5, y + h/2 - 5, text);
}

// ==========================================
// [核心] 绘制箱子UI界面
// ==========================================
void Renderer::DrawChestUI(Player& player, Container* chestContainer, int mouseX, int mouseY) {
    if (!chestContainer) return;
    
    // 设置2D正交投影
    glDisable(GL_TEXTURE_2D);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, width, 0, height);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    
    // 1. 绘制半透明黑色背景遮罩
    glColor4f(0.0f, 0.0f, 0.0f, 0.7f);
    glRectf(0, 0, (float)width, (float)height);
    
    // UI布局参数
    const float slotSize = 40.0f;
    const float gap = 5.0f;
    const int chestCols = 8;
    const int chestRows = 4;  // 32格 = 8x4
    const int invCols = 10;
    const int invRows = 4;
    
    // ===========================
    // 2. 绘制箱子区域
    // ===========================
    float chestW = chestCols * (slotSize + gap);
    float chestH = chestRows * (slotSize + gap);
    float chestX = (width - chestW) / 2;
    float chestY = height / 2 + 50;  // 屏幕中央偏上
    
    // 箱子面板背景
    glColor4f(0.4f, 0.25f, 0.1f, 0.95f);
    glRectf(chestX - 15, chestY - 15, chestX + chestW + 10, chestY + chestH + 40);
    
    // 箱子面板边框
    glColor3f(0.25f, 0.15f, 0.05f);
    glLineWidth(3.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(chestX - 15, chestY - 15);
    glVertex2f(chestX + chestW + 10, chestY - 15);
    glVertex2f(chestX + chestW + 10, chestY + chestH + 40);
    glVertex2f(chestX - 15, chestY + chestH + 40);
    glEnd();
    glLineWidth(1.0f);
    
    // 箱子标题
    glColor3f(1.0f, 1.0f, 1.0f);
    glPrint(chestX, chestY + chestH + 15, "Chest");
    
    // 关闭按钮 (右上角)
    float closeBtnX = chestX + chestW - 25;
    float closeBtnY = chestY + chestH + 10;
    float closeBtnSize = 30;
    bool closeHovered = (mouseX >= closeBtnX && mouseX <= closeBtnX + closeBtnSize &&
                         mouseY >= closeBtnY && mouseY <= closeBtnY + closeBtnSize);
    DrawButton(closeBtnX, closeBtnY, closeBtnSize, closeBtnSize, "X", closeHovered);
    
    // 绘制箱子槽位
    for (int i = 0; i < chestContainer->capacity && i < chestCols * chestRows; i++) {
        int col = i % chestCols;
        int row = i / chestCols;
        float sx = chestX + col * (slotSize + gap);
        float sy = chestY + (chestRows - 1 - row) * (slotSize + gap);  // 从上到下
        
        DrawSlot(sx, sy, slotSize, chestContainer->GetSlot(i), false);
    }
    
    // ===========================
    // 3. 绘制玩家背包区域
    // ===========================
    float invW = invCols * (slotSize + gap);
    float invH = invRows * (slotSize + gap);
    float invX = (width - invW) / 2;
    float invY = chestY - invH - 60;  // 箱子下方
    
    // 背包面板背景
    glColor4f(0.2f, 0.2f, 0.25f, 0.95f);
    glRectf(invX - 15, invY - 15, invX + invW + 10, invY + invH + 40);
    
    // 背包面板边框
    glColor3f(0.1f, 0.1f, 0.15f);
    glLineWidth(3.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(invX - 15, invY - 15);
    glVertex2f(invX + invW + 10, invY - 15);
    glVertex2f(invX + invW + 10, invY + invH + 40);
    glVertex2f(invX - 15, invY + invH + 40);
    glEnd();
    glLineWidth(1.0f);
    
    // 背包标题
    glColor3f(1.0f, 1.0f, 1.0f);
    glPrint(invX, invY + invH + 15, "Inventory");
    
    // 绘制玩家背包槽位
    int maxSlots = std::min((int)player.inv.size(), invCols * invRows);
    for (int i = 0; i < maxSlots; i++) {
        int col = i % invCols;
        int row = i / invCols;
        float sx = invX + col * (slotSize + gap);
        float sy = invY + (invRows - 1 - row) * (slotSize + gap);
        
        bool selected = (i == player.slot);
        DrawSlot(sx, sy, slotSize, player.inv[i], selected);
    }
    
    // ===========================
    // 4. 绘制鼠标拖拽的物品
    // ===========================
    if (player.cursorItem.id != AIR && player.cursorItem.count > 0) {
        glEnable(GL_TEXTURE_2D);
        glColor4f(1.0f, 1.0f, 1.0f, 0.9f);
        
        float itemSize = slotSize - 4;
        float mx = (float)mouseX - itemSize / 2;
        float my = (float)mouseY - itemSize / 2;
        
        if (player.cursorItem.id == BOW) {
            glDisable(GL_TEXTURE_2D);
            glColor3f(0.5f, 0.3f, 0.1f);
            glRectf(mx, my, mx + itemSize, my + itemSize);
            glColor3f(1.0f, 1.0f, 1.0f);
            glPrint(mx + 2, my + itemSize/2 - 5, "BOW");
        } else {
            DrawTexturedRect(mx, my, itemSize, itemSize, 
                           RenderBlockRegistry::Get(player.cursorItem.id).textureID);
        }
        glDisable(GL_TEXTURE_2D);
        
        // 数量
        glColor3f(1.0f, 1.0f, 0.0f);
        glPrint(mx + 2, my + 2, "%d", player.cursorItem.count);
    }
    
    // ===========================
    // 5. 绘制提示信息
    // ===========================
    glColor3f(0.8f, 0.8f, 0.8f);
    glPrint(10, 30, "Click slot to pick up/put down items. Press ESC or click X to close.");
    
    // 恢复矩阵
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
}

// ==========================================
// 主绘制函数
// ==========================================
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

    int minX = std::max(0, (int)player.camPos.x - viewDist);
    int maxX = std::min(MAP_WIDTH, (int)player.camPos.x + viewDist);
    int minY = std::max(0, (int)player.camPos.y - (int)viewHeight / 2 - 5);
    int maxY = std::min(MAP_HEIGHT, (int)player.camPos.y + (int)viewHeight / 2 + 5);

    for (int x = minX; x < maxX; x++) {
        for (int y = minY; y < maxY; y++) {
            uint8_t t = world.GetBlock(x, y);
            if (t != AIR) {
                DrawTexturedRect((float)x, (float)y, 1.0f, 1.0f, RenderBlockRegistry::Get(t).textureID);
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
            DrawTexturedRect(e->pos.x - e->size.x / 2, e->pos.y, e->size.x, e->size.y, RenderBlockRegistry::Get(l->blockID).textureID);
        }
        else if (e->type == ENT_FALLING_BLOCK) {
            FallingBlock* f = (FallingBlock*)e.get();
            glEnable(GL_TEXTURE_2D);
            glColor3f(1.0f, 1.0f, 1.0f);
            DrawTexturedRect(e->pos.x - e->size.x / 2, e->pos.y, e->size.x, e->size.y, RenderBlockRegistry::Get(f->blockID).textureID);
        }
        else if (e->type == ENT_SLIME) {
            glDisable(GL_TEXTURE_2D);
            glColor4f(0.0f, 0.0f, 0.6f, 0.5f);
            glRectf(e->pos.x - e->size.x / 2, e->pos.y, e->pos.x + e->size.x / 2, e->pos.y + e->size.y);

            glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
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

    // --- 2. 绘制 UI ---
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
                Color c = RenderBlockRegistry::Get(b).color;
                glColor3f(c.r, c.g, c.b);
                glVertex2f(sx, sy);
            }
        }
    }
    glColor3f(1.0f, 0.0f, 0.0f);
    glVertex2f(mapX + mapW / 2, mapY + mapH / 2);
    glEnd();

    // 物品栏
    float slotSize = 40.0f, sGap = 5.0f;
    float startX = width - uiWidth + (uiWidth - slotSize) / 2;
    float startY = height - 50.0f;

    for (int i = 0; i < player.UI_VISIBLE_SLOTS; i++) {
        int realIndex = player.uiOffset + i;
        if (realIndex >= (int)player.inv.size()) break;

        float py = startY - i * (slotSize + sGap);

        glDisable(GL_TEXTURE_2D);

        if (realIndex == player.slot) glColor3f(1.0f, 1.0f, 0.0f);
        else glColor3f(0.4f, 0.4f, 0.4f);
        glRectf(startX - 2, py - 2, startX + slotSize + 2, py + slotSize + 2);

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

                DrawTexturedRect(startX, py, slotSize, slotSize, RenderBlockRegistry::Get(t).textureID);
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
    
    // 注意：不在这里调用SwapBuffers，让main.cpp统一处理
}

// [新增] 交换缓冲区
void Renderer::SwapBuffer() {
    SwapBuffers(hDC);
}
```

---

## Renderer.h

```cpp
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
```

---

## World.cpp

```cpp
#include "World.h"
#include "Entities.h"
#include <cmath>
#include <ctime>
#include <algorithm>
#include <random>
#include <numeric>
#include <iostream>

// ==========================================
// PerlinNoise Implementation (unchanged)
// ==========================================
PerlinNoise::PerlinNoise(unsigned int seed) {
    p.resize(512);
    std::iota(p.begin(), p.begin() + 256, 0);
    std::default_random_engine engine(seed);
    std::shuffle(p.begin(), p.begin() + 256, engine);
    for (int i = 0; i < 256; ++i) p[256 + i] = p[i];
}

double PerlinNoise::fade(double t) { return t * t * t * (t * (t * 6 - 15) + 10); }
double PerlinNoise::lerp(double t, double a, double b) { return a + t * (b - a); }

double PerlinNoise::grad(int hash, double x, double y, double z) {
    int h = hash & 15;
    double u = h < 8 ? x : y;
    double v = h < 4 ? y : h == 12 || h == 14 ? x : z;
    return ((h & 1) == 0 ? u : -u) + ((h & 2) == 0 ? v : -v);
}

double PerlinNoise::noise(double x, double y, double z) {
    int X = (int)floor(x) & 255;
    int Y = (int)floor(y) & 255;
    int Z = (int)floor(z) & 255;
    x -= floor(x); y -= floor(y); z -= floor(z);
    double u = fade(x), v = fade(y), w = fade(z);
    int A = p[X] + Y, AA = p[A] + Z, AB = p[A + 1] + Z;
    int B = p[X + 1] + Y, BA = p[B] + Z, BB = p[B + 1] + Z;
    return lerp(w, lerp(v, lerp(u, grad(p[AA], x, y, z), grad(p[BA], x - 1, y, z)),
        lerp(u, grad(p[AB], x, y - 1, z), grad(p[BB], x - 1, y - 1, z))),
        lerp(v, lerp(u, grad(p[AA + 1], x, y, z - 1), grad(p[BA + 1], x - 1, y, z - 1)),
            lerp(u, grad(p[AB + 1], x, y - 1, z - 1), grad(p[BB + 1], x - 1, y - 1, z - 1))));
}

double PerlinNoise::octaveNoise(double x, double y, int octaves, double persistence) {
    double total = 0;
    double frequency = 1;
    double amplitude = 1;
    double maxValue = 0;
    for (int i = 0; i < octaves; i++) {
        total += noise(x * frequency, y * frequency) * amplitude;
        maxValue += amplitude;
        amplitude *= persistence;
        frequency *= 2;
    }
    return total / maxValue;
}

// ==========================================
// World Implementation
// ==========================================
World::World() {
    mapData.resize(MAP_WIDTH * MAP_HEIGHT, AIR);
    Generate();
}

uint8_t World::GetBlock(int x, int y) const {
    if (x < 0 || x >= MAP_WIDTH || y < 0 || y >= MAP_HEIGHT) return BEDROCK;
    return mapData[y * MAP_WIDTH + x];
}

uint8_t World::SetBlock(int x, int y, uint8_t t) {
    if (x >= 0 && x < MAP_WIDTH && y >= 0 && y < MAP_HEIGHT) {
        uint8_t old = mapData[y * MAP_WIDTH + x];

        // If old block has TileEntity, trigger OnBreak
        if (old != AIR && old != t) {
            Block* oldBlock = BlockRegistry::Get().GetBlock(old);
            if (oldBlock) {
                oldBlock->OnBreak(*this, x, y);
            }
        }

        mapData[y * MAP_WIDTH + x] = t;

        // If new block needs TileEntity, trigger OnPlace
        if (t != AIR && t != old) {
            Block* newBlock = BlockRegistry::Get().GetBlock(t);
            if (newBlock) {
                newBlock->OnPlace(*this, x, y);
            }
        }

        return old;
    }
    return AIR;
}

void World::CheckAndSpawnFallingSand(int x, int y, World& w, std::vector<std::unique_ptr<Entity>>& ents) {
    if (x < 0 || x >= MAP_WIDTH || y < 0 || y >= MAP_HEIGHT) return;

    uint8_t t = w.GetBlock(x, y);

    if (t == SAND || t == SNOW) {
        if (!w.IsSolid(x, y - 1)) {
            w.SetBlock(x, y, AIR);
            ents.push_back(std::make_unique<FallingBlock>(Vec2(x + 0.5f, y), t));
            CheckAndSpawnFallingSand(x, y + 1, w, ents);
        }
    }
}

bool World::IsSolid(int x, int y) const {
    if (x < 0 || x >= MAP_WIDTH || y < 0) return true;
    if (y >= MAP_HEIGHT) return false;

    uint8_t b = GetBlock(x, y);
    Block* block = BlockRegistry::Get().GetBlock(b);
    if (block) {
        return block->solid;
    }
    return b != AIR && b != FLOWER;
}

// ==========================================
// TileEntity Operations Implementation
// ==========================================
TileEntity* World::GetTileEntity(int x, int y) {
    auto key = std::make_pair(x, y);
    auto it = tileEntities.find(key);
    if (it != tileEntities.end()) {
        return it->second.get();
    }
    return nullptr;
}

void World::SetTileEntity(int x, int y, std::shared_ptr<TileEntity> te) {
    auto key = std::make_pair(x, y);
    tileEntities[key] = te;
}

void World::RemoveTileEntity(int x, int y) {
    auto key = std::make_pair(x, y);
    tileEntities.erase(key);
}

void World::CreateChestTileEntity(int x, int y) {
    auto chest = std::make_shared<ChestTileEntity>(x, y);
    SetTileEntity(x, y, chest);
}

Container* World::GetChestContainer(int x, int y) {
    TileEntity* te = GetTileEntity(x, y);
    if (te) {
        ChestTileEntity* chest = dynamic_cast<ChestTileEntity*>(te);
        if (chest) {
            return static_cast<Container*>(chest);
        }
    }
    return nullptr;
}

// ==========================================
// Arrow Related
// ==========================================
void World::AddStuckArrow(int gridX, int gridY, Arrow* arrow) {
    stuckArrowsMap[{gridX, gridY}].push_back(arrow);
}

void World::NotifyBlockBroken(int gridX, int gridY) {
    auto key = std::make_pair(gridX, gridY);
    if (stuckArrowsMap.count(key)) {
        for (Arrow* a : stuckArrowsMap[key]) {
            if (a && a->active && a->isStuck) {
                a->isStuck = false;
                a->stuckTime = 0.0f;
                a->vel.y = -1.0f;
            }
        }
        stuckArrowsMap.erase(key);
    }
}

// ==========================================
// Pending Loot System Implementation
// ==========================================
void World::AddPendingLoot(float x, float y, uint8_t blockID, int count, float velX, float velY) {
    pendingLoots.push_back(PendingLoot(x, y, blockID, count, velX, velY));
}

std::vector<PendingLoot>& World::GetPendingLoots() {
    return pendingLoots;
}

void World::ClearPendingLoots() {
    pendingLoots.clear();
}

// --------------------------------------------------------------------------------
// Helper function: Linear Interpolation (Lerp)
// --------------------------------------------------------------------------------
double Lerp(double a, double b, double t) {
    return a + t * (b - a);
}

// --------------------------------------------------------------------------------
// [Core Refactor] Terrain Generation Algorithm
// --------------------------------------------------------------------------------
void World::Generate() {
    srand((unsigned)time(0));
    unsigned int seed = (unsigned int)time(0);
    PerlinNoise pn(seed);
    PerlinNoise cavePn(seed + 123);

    // ==========================================
    // 1. Basic Parameter Definition
    // ==========================================
    enum BiomeType { BIOME_FOREST, BIOME_DESERT, BIOME_SNOW, BIOME_ABYSS_EDGE };

    int abyssCenter = (int)(MAP_WIDTH * 0.85);
    int abyssWidth = 60;
    int seaLevel = 80;

    for (int x = 0; x < MAP_WIDTH; x++) {

        // ==========================================
        // 2. Determine Biome (1D Noise)
        // ==========================================
        double biomeNoise = pn.noise(x * 0.0015, 0.0, 0.0);

        BiomeType currentBiome = BIOME_FOREST;
        if (biomeNoise < -0.2) currentBiome = BIOME_SNOW;
        else if (biomeNoise > 0.4) currentBiome = BIOME_DESERT;

        // ==========================================
        // 3. Calculate Surface Height (Height Map)
        // ==========================================
        double baseHeight = 100.0;
        double heightModifier = 0.0;

        if (currentBiome == BIOME_DESERT) {
            double dunes = pn.octaveNoise(x * 0.015, 0, 2, 0.5) * 15.0;
            double macro = pn.noise(x * 0.002, 10) * 10.0;
            heightModifier = dunes + macro - 10.0;
        }
        else if (currentBiome == BIOME_SNOW) {
            double peaks = pn.octaveNoise(x * 0.02, 0, 5, 0.6) * 70.0;
            double macro = pn.noise(x * 0.005, 100) * 40.0;
            heightModifier = peaks + macro + 40.0;
        }
        else {
            double hills = pn.octaveNoise(x * 0.01, 0, 3, 0.5) * 25.0;
            double macro = pn.noise(x * 0.003, 50) * 20.0;
            heightModifier = hills + macro;
        }

        // --- Abyss terrain correction ---
        if (abs(x - abyssCenter) < abyssWidth) {
            double dist = (double)abs(x - abyssCenter);
            double normalizedDist = dist / abyssWidth;
            double depth = pow(1.0 - normalizedDist, 3.0) * 200.0;
            heightModifier -= depth;
        }

        int groundY = (int)(baseHeight + heightModifier);
        if (groundY < 10) groundY = 10;
        if (groundY >= MAP_HEIGHT - 10) groundY = MAP_HEIGHT - 10;

        // ==========================================
        // 4. Fill Blocks (Vertical Fill)
        // ==========================================
        mapData[0 * MAP_WIDTH + x] = BEDROCK;
        mapData[1 * MAP_WIDTH + x] = BEDROCK;

        for (int y = 2; y <= groundY; y++) {
            uint8_t block = STONE;
            int depthFromSurface = groundY - y;

            if (depthFromSurface == 0) {
                if (currentBiome == BIOME_DESERT) block = SAND;
                else if (currentBiome == BIOME_SNOW) block = SNOW;
                else block = GRASS;
            }
            else if (depthFromSurface < 6) {
                if (currentBiome == BIOME_DESERT) block = SAND;
                else if (currentBiome == BIOME_SNOW) block = SNOW;
                else block = DIRT;
            }
            else {
                block = STONE;
            }

            // --- Cave Generation ---
            bool inAbyssGap = (abs(x - abyssCenter) < 20);

            if (!inAbyssGap) {
                double caveVal = cavePn.octaveNoise(x * 0.04, y * 0.04, 2, 0.5);
                double pocketVal = cavePn.noise(x * 0.015, y * 0.015, 123.4);
                double depthRatio = (double)y / MAP_HEIGHT;
                double threshold = 0.55 - (1.0 - depthRatio) * 0.15;

                if (caveVal > threshold || pocketVal > 0.65) {
                    if (depthFromSurface > 8) {
                        block = AIR;
                    }
                }
            }

            if (block != AIR) {
                // Direct set, avoid triggering OnPlace (not needed during terrain generation)
                mapData[y * MAP_WIDTH + x] = block;
            }
        }
    }

    // ==========================================
    // 5. Decoration Phase (Vegetation)
    // ==========================================
    int abyssCenterLocal = (int)(MAP_WIDTH * 0.85);
    int abyssWidthLocal = 60;

    for (int x = 5; x < MAP_WIDTH - 5; x++) {
        int surfaceY = -1;
        for (int y = MAP_HEIGHT - 1; y > 0; y--) {
            if (IsSolid(x, y)) {
                surfaceY = y;
                break;
            }
        }

        if (surfaceY > 0 && surfaceY < MAP_HEIGHT - 10) {
            uint8_t surfaceBlock = GetBlock(x, surfaceY);

            if (abs(x - abyssCenterLocal) < abyssWidthLocal) continue;

            // Random tree planting
            if (rand() % 40 == 0) {
                if (surfaceBlock == GRASS) {
                    int h = 4 + rand() % 3;
                    for (int i = 1; i <= h; i++) {
                        mapData[(surfaceY + i) * MAP_WIDTH + x] = LOG;
                    }
                    for (int lx = -2; lx <= 2; lx++)
                        for (int ly = h - 2; ly <= h + 1; ly++)
                            if (GetBlock(x + lx, surfaceY + ly) == AIR)
                                mapData[(surfaceY + ly) * MAP_WIDTH + (x + lx)] = LEAVES;
                }
                else if (surfaceBlock == SNOW) {
                    int h = 6 + rand() % 4;
                    for (int i = 1; i <= h; i++) {
                        mapData[(surfaceY + i) * MAP_WIDTH + x] = LOG;
                    }
                    for (int i = 1; i < h; i++) {
                        int width = (h - i) / 2 + 1;
                        if (width > 2) width = 2;
                        for (int w = -width; w <= width; w++)
                            if (GetBlock(x + w, surfaceY + i) == AIR)
                                mapData[(surfaceY + i) * MAP_WIDTH + (x + w)] = LEAVES;
                    }
                }
                else if (surfaceBlock == SAND) {
                    int h = 3 + rand() % 3;
                    for (int i = 1; i <= h; i++) {
                        mapData[(surfaceY + i) * MAP_WIDTH + x] = GRASS;
                    }
                }
            }

            // Plant flowers
            if (surfaceBlock == GRASS && rand() % 15 == 0 && GetBlock(x, surfaceY + 1) == AIR) {
                mapData[(surfaceY + 1) * MAP_WIDTH + x] = FLOWER;
            }
        }
    }
}

// Explode function - now properly handles pending loots from chest destruction
void World::Explode(Vec2 center, float radius, float force, GameScene& scene) {
    int r = (int)ceil(radius);
    int cx = (int)floor(center.x);
    int cy = (int)floor(center.y);

    for (int y = cy - r; y <= cy + r; y++) {
        for (int x = cx - r; x <= cx + r; x++) {
            float dist = sqrt(pow(x - center.x, 2) + pow(y - center.y, 2));
            if (dist <= radius) {
                uint8_t block = GetBlock(x, y);
                if (block != AIR && block != BEDROCK) {
                    // SetBlock will trigger OnBreak for chests, which adds pending loots
                    SetBlock(x, y, AIR);

                    // For non-chest blocks, create loot directly
                    // (Chest already adds its own loot via OnBreak)
                    if (block != CHEST) {
                        auto loot = std::make_unique<Loot>(Vec2(x + 0.5f, y + 0.5f), block);
                        Vec2 dir = (loot->pos - center).Normalized();
                        float blastPower = force * (1.0f - dist / radius);
                        if (blastPower < 0) blastPower = 0;

                        loot->vel = dir * blastPower;
                        loot->vel.y += 10.0f;
                        scene.entities.push_back(std::move(loot));
                    }

                    CheckAndSpawnFallingSand(x, y + 1, *this, scene.entities);
                    NotifyBlockBroken(x, y);
                }
            }
        }
    }

    // Process pending loots from chest destruction - apply explosion force
    std::vector<PendingLoot>& pending = GetPendingLoots();
    for (auto& pl : pending) {
        Vec2 lootPos(pl.x, pl.y);
        float dist = (lootPos - center).Length();
        Vec2 dir = (lootPos - center).Normalized();
        float blastPower = force * (1.0f - dist / radius);
        if (blastPower < 0) blastPower = 0;

        // Apply explosion force on top of existing velocity
        auto loot = std::make_unique<Loot>(
            lootPos,
            pl.blockID,
            Vec2(dir.x * blastPower + pl.velX, dir.y * blastPower + pl.velY + 10.0f)
        );
        scene.entities.push_back(std::move(loot));
    }
    ClearPendingLoots();

    for (auto& e : scene.entities) {
        if (!e->active) continue;
        float dist = (e->pos - center).Length();
        if (dist <= radius + 2.0f) {
            Vec2 dir = (e->pos - center).Normalized();
            float blastPower = force * (1.0f - dist / (radius + 2.0f));
            float knockback = (blastPower * 5.0f) / e->mass;

            e->vel += dir * knockback;
            e->vel.y += knockback * 0.5f;
            e->grounded = false;

            if (e->type == ENT_SLIME) {
                static_cast<Slime*>(e.get())->TakeDamage(50.0f);
            }
        }
    }
}
```

---

## World.h

```cpp
#pragma once
#include <vector>
#include <cstdint>
#include <map> 
#include <utility> 
#include <memory>
#include "Blocks.h"
#include "Container.h"

// ==========================================
// Forward declarations (key for breaking circular dependencies)
// ==========================================
class Arrow;
class Entity;
struct GameScene;

// ==========================================
// PendingLoot - Stores loot to spawn later
// Used when entities vector is not accessible (e.g., in OnBreak callbacks)
// ==========================================
struct PendingLoot {
    float x, y;           // Position
    uint8_t blockID;      // Item ID
    int count;            // Item count (usually 1)
    float velX, velY;     // Initial velocity

    PendingLoot(float _x, float _y, uint8_t id, int cnt, float vx, float vy)
        : x(_x), y(_y), blockID(id), count(cnt), velX(vx), velY(vy) {}
};

// ==========================================
// 1. Perlin Noise class declaration
// ==========================================
class PerlinNoise {
    std::vector<int> p;
public:
    PerlinNoise(unsigned int seed);
    double fade(double t);
    double lerp(double t, double a, double b);
    double grad(int hash, double x, double y, double z);
    double noise(double x, double y, double z = 0.0);
    double octaveNoise(double x, double y, int octaves, double persistence);
};

// ==========================================
// 2. World class declaration
// ==========================================
class World {
    std::vector<uint8_t> mapData;
    std::map<std::pair<int, int>, std::vector<Arrow*>> stuckArrowsMap;

    // TileEntity storage (coordinate -> TileEntity mapping)
    std::map<std::pair<int, int>, std::shared_ptr<TileEntity>> tileEntities;

    // Pending loot to spawn (for deferred entity creation)
    std::vector<PendingLoot> pendingLoots;

public:
    World();

    // Basic block operations
    uint8_t GetBlock(int x, int y) const;
    uint8_t SetBlock(int x, int y, uint8_t t);
    bool IsSolid(int x, int y) const;
    void Generate();

    // TileEntity operations
    TileEntity* GetTileEntity(int x, int y);
    void SetTileEntity(int x, int y, std::shared_ptr<TileEntity> te);
    void RemoveTileEntity(int x, int y);

    // Convenience method to create chest entity
    void CreateChestTileEntity(int x, int y);

    // Get chest container (if coordinate has a chest)
    Container* GetChestContainer(int x, int y);

    // Arrow related
    void AddStuckArrow(int gridX, int gridY, Arrow* arrow);
    void NotifyBlockBroken(int gridX, int gridY);

    // Explosion effect
    void Explode(Vec2 center, float radius, float force, GameScene& scene);

    // Pending loot system - for deferred loot spawning
    void AddPendingLoot(float x, float y, uint8_t blockID, int count, float velX, float velY);
    std::vector<PendingLoot>& GetPendingLoots();
    void ClearPendingLoots();

    // Static function
    static void CheckAndSpawnFallingSand(int x, int y, World& w, std::vector<std::unique_ptr<Entity>>& ents);
};
```

---

## main.cpp

```cpp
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
```

---

