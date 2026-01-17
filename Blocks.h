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