#include "World.h"
#include "Entities.h"
#include <cmath>
#include <ctime>
#include <algorithm>
#include <random>
#include <numeric>
#include <iostream>

// ==========================================
// PerlinNoise 实现 (保持不变)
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
// World 实现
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
        mapData[y * MAP_WIDTH + x] = t;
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
    if (b == AIR || b == FLOWER) return false;
    return true;
}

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

// --------------------------------------------------------------------------------
// [新] 辅助函数：线性插值 (Lerp)
// --------------------------------------------------------------------------------
double Lerp(double a, double b, double t) {
    return a + t * (b - a);
}

// --------------------------------------------------------------------------------
// [核心重构] 地形生成算法
// --------------------------------------------------------------------------------
void World::Generate() {
    srand((unsigned)time(0));
    unsigned int seed = (unsigned int)time(0);
    PerlinNoise pn(seed);
    PerlinNoise cavePn(seed + 123); // 洞穴使用不同的种子

    // ==========================================
    // 1. 基础参数定义
    // ==========================================
    // 生物群系枚举 (仅在此函数内部使用)
    enum BiomeType { BIOME_FOREST, BIOME_DESERT, BIOME_SNOW, BIOME_ABYSS_EDGE };

    // 深渊的位置 (地图右侧 80% 处)
    int abyssCenter = (int)(MAP_WIDTH * 0.85);
    int abyssWidth = 60;

    // 海平面 (用于判断哪里填水/沙子等，虽然现在没有水)
    int seaLevel = 80;

    for (int x = 0; x < MAP_WIDTH; x++) {

        // ==========================================
        // 2. 决定生物群系 (1D 噪声)
        // ==========================================
        // 使用极低频噪声生成温度/湿度图 (-1.0 到 1.0)
        double biomeNoise = pn.noise(x * 0.0015, 0.0, 0.0);

        BiomeType currentBiome = BIOME_FOREST;
        if (biomeNoise < -0.2) currentBiome = BIOME_SNOW;     // 冷
        else if (biomeNoise > 0.4) currentBiome = BIOME_DESERT; // 热

        // 强制深渊区域
        if (abs(x - abyssCenter) < abyssWidth * 2) {
            // 深渊边缘不做特殊群系变色，保持原貌，但地形会受影响
        }

        // ==========================================
        // 3. 计算地表高度 (Height Map)
        // ==========================================
        double baseHeight = 100.0;
        double heightModifier = 0.0;

        if (currentBiome == BIOME_DESERT) {
            // 沙漠：平坦，起伏小 (低频，低振幅)
            double dunes = pn.octaveNoise(x * 0.015, 0, 2, 0.5) * 15.0;
            double macro = pn.noise(x * 0.002, 10) * 10.0;
            heightModifier = dunes + macro - 10.0; // 沙漠通常地势较低
        }
        else if (currentBiome == BIOME_SNOW) {
            // 雪山：险峻，起伏巨大 (高频，极高振幅)
            double peaks = pn.octaveNoise(x * 0.02, 0, 5, 0.6) * 70.0; // 5阶噪声，细节多
            double macro = pn.noise(x * 0.005, 100) * 40.0;
            heightModifier = peaks + macro + 40.0; // 雪山地势高
        }
        else {
            // 森林：平缓丘陵 (默认)
            double hills = pn.octaveNoise(x * 0.01, 0, 3, 0.5) * 25.0;
            double macro = pn.noise(x * 0.003, 50) * 20.0;
            heightModifier = hills + macro;
        }

        // --- 深渊地形修正 ---
        // 使用 Cosine 函数制造一个巨大的平滑漏斗
        if (abs(x - abyssCenter) < abyssWidth) {
            double dist = (double)abs(x - abyssCenter);
            double normalizedDist = dist / abyssWidth; // 0 (中心) 到 1 (边缘)

            // 漏斗形状：中心极深，边缘平滑过渡
            double depth = pow(1.0 - normalizedDist, 3.0) * 200.0;
            heightModifier -= depth;
        }

        int groundY = (int)(baseHeight + heightModifier);
        // 限制高度防止越界
        if (groundY < 10) groundY = 10;
        if (groundY >= MAP_HEIGHT - 10) groundY = MAP_HEIGHT - 10;

        // ==========================================
        // 4. 填充方块 (Vertical Fill)
        // ==========================================

        // 先铺设基岩
        SetBlock(x, 0, BEDROCK);
        SetBlock(x, 1, BEDROCK);

        for (int y = 2; y <= groundY; y++) {
            uint8_t block = STONE; // 默认为石头

            // --- 地层逻辑 ---
            int depthFromSurface = groundY - y;

            if (depthFromSurface == 0) {
                // 表层方块
                if (currentBiome == BIOME_DESERT) block = SAND;
                else if (currentBiome == BIOME_SNOW) block = SNOW;
                else block = GRASS;
            }
            else if (depthFromSurface < 6) {
                // 浅层方块
                if (currentBiome == BIOME_DESERT) block = SAND; // 沙漠浅层也是沙
                else if (currentBiome == BIOME_SNOW) block = SNOW; // 雪山浅层是雪
                else block = DIRT;
            }
            else {
                // 深层方块 (石头)
                block = STONE;
            }

            // --- 洞穴生成 (Cave Generation) ---
            // 避开深渊中心，不要让洞穴破坏深渊的垂直感
            bool inAbyssGap = (abs(x - abyssCenter) < 20);

            if (!inAbyssGap) {
                // 1. 面条洞穴 (Perlin Worms - using threshold)
                // 频率 0.04 比较适合形成蜿蜒的隧道
                double caveVal = cavePn.octaveNoise(x * 0.04, y * 0.04, 2, 0.5);

                // 2. 奶酪洞穴 (Large pockets)
                double pocketVal = cavePn.noise(x * 0.015, y * 0.015, 123.4);

                // 阈值随深度变化：越深洞越多/越大
                double depthRatio = (double)y / MAP_HEIGHT; // 0 (底) -> 1 (顶)
                double threshold = 0.55 - (1.0 - depthRatio) * 0.15; // 底部阈值降低，更容易生成洞

                // 如果噪声值超过阈值，变成空气
                if (caveVal > threshold || pocketVal > 0.65) {
                    // 保留地表一定厚度不被挖穿
                    if (depthFromSurface > 8) {
                        block = AIR;
                    }
                }
            }

            // 最终放置
            if (block != AIR) {
                SetBlock(x, y, block);
            }
        }
    }

    // ==========================================
    // 5. 装饰阶段 (Vegetation)
    // ==========================================
    // 第二遍扫描，放置树木和花草
    for (int x = 5; x < MAP_WIDTH - 5; x++) {
        // 找到地表高度
        int surfaceY = -1;
        for (int y = MAP_HEIGHT - 1; y > 0; y--) {
            if (IsSolid(x, y)) {
                surfaceY = y;
                break;
            }
        }

        if (surfaceY > 0 && surfaceY < MAP_HEIGHT - 10) {
            uint8_t surfaceBlock = GetBlock(x, surfaceY);

            // 深渊上方不种树
            if (abs(x - abyssCenter) < abyssWidth) continue;

            // 随机种树
            if (rand() % 40 == 0) {
                // 森林树 (橡木)
                if (surfaceBlock == GRASS) {
                    int h = 4 + rand() % 3;
                    for (int i = 1; i <= h; i++) SetBlock(x, surfaceY + i, LOG);
                    // 树叶
                    for (int lx = -2; lx <= 2; lx++)
                        for (int ly = h - 2; ly <= h + 1; ly++)
                            if (GetBlock(x + lx, surfaceY + ly) == AIR)
                                SetBlock(x + lx, surfaceY + ly, LEAVES);
                }
                // 雪松 (只在雪地)
                else if (surfaceBlock == SNOW) {
                    int h = 6 + rand() % 4; // 比较高
                    for (int i = 1; i <= h; i++) SetBlock(x, surfaceY + i, LOG);
                    // 塔形树叶
                    for (int i = 1; i < h; i++) {
                        int width = (h - i) / 2 + 1;
                        if (width > 2) width = 2;
                        for (int w = -width; w <= width; w++)
                            if (GetBlock(x + w, surfaceY + i) == AIR)
                                SetBlock(x + w, surfaceY + i, LEAVES);
                    }
                }
                // 仙人掌 (沙漠)
                else if (surfaceBlock == SAND) {
                    int h = 3 + rand() % 3;
                    for (int i = 1; i <= h; i++) SetBlock(x, surfaceY + i, GRASS); // 用 GRASS 假装仙人掌，或者你有定义 CACTUS? 暂时用GRASS代替绿色
                }
            }

            // 种花 (只在草地)
            if (surfaceBlock == GRASS && rand() % 15 == 0 && GetBlock(x, surfaceY + 1) == AIR) {
                SetBlock(x, surfaceY + 1, FLOWER);
            }
        }
    }
}

// Explode 函数保持原样...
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
                    SetBlock(x, y, AIR);
                    auto loot = std::make_unique<Loot>(Vec2(x + 0.5f, y + 0.5f), block);
                    Vec2 dir = (loot->pos - center).Normalized();
                    float blastPower = force * (1.0f - dist / radius);
                    if (blastPower < 0) blastPower = 0;

                    loot->vel = dir * blastPower;
                    loot->vel.y += 10.0f;
                    scene.entities.push_back(std::move(loot));

                    CheckAndSpawnFallingSand(x, y + 1, *this, scene.entities);
                    NotifyBlockBroken(x, y);
                }
            }
        }
    }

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