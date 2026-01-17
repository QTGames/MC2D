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