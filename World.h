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