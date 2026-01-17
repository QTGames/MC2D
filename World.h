#pragma once
#include <vector>
#include <cstdint>
#include <map> 
#include <utility> 
#include <memory>
#include "Blocks.h" // 包含 Blocks.h 以获取 Vec2 定义

// ==========================================
// 前向声明 (打破循环依赖的关键)
// ==========================================
class Arrow;
class Entity;
struct GameScene; // 前向声明 GameScene

// ==========================================
// 1. 柏林噪声类声明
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
// 2. World 类声明
// ==========================================
class World {
    std::vector<uint8_t> mapData;
    std::map<std::pair<int, int>, std::vector<Arrow*>> stuckArrowsMap;

public:
    World();

    uint8_t GetBlock(int x, int y) const;
    uint8_t SetBlock(int x, int y, uint8_t t);
    bool IsSolid(int x, int y) const;
    void Generate();

    // 只需要指针，所以前向声明 Arrow 足够了
    void AddStuckArrow(int gridX, int gridY, Arrow* arrow);
    void NotifyBlockBroken(int gridX, int gridY);

    // 只需要引用 GameScene，前向声明足够
    void Explode(Vec2 center, float radius, float force, GameScene& scene);

    // 静态函数，参数中使用 std::vector<std::unique_ptr<Entity>>
    // 因为是引用和指针，前向声明 Entity 足够
    static void CheckAndSpawnFallingSand(int x, int y, World& w, std::vector<std::unique_ptr<Entity>>& ents);
};