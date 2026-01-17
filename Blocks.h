#pragma once
#include <cstdint>
#include <cmath> // Vec2 需要 sqrt

// ==========================================
// 基础数学结构 (移到这里以解决循环依赖)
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
// 方块定义
// ==========================================
const int MAP_WIDTH = 2048;
const int MAP_HEIGHT = 256;

enum BlockType : uint8_t {
    AIR = 0,
    DIRT,
    GRASS,
    STONE,
    LOG,
    LEAVES,
    FLOWER,
    SAND,
    BEDROCK,
    SNOW,
    BOW,            // 弓
    ARROW,          // 普通箭(物品)
    EXPLOSIVE_ARROW,// [新增] 爆炸箭(物品)
    COUNT
};