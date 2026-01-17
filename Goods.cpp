#include "Goods.h"
#include "Entities.h"
#include <cmath>

extern float g_shootCooldown; // 引用全局冷却变量

// ==========================================
// 1. 通用方块物品 (可放置)
// ==========================================
class BlockGoods : public Goods {
    uint8_t blockID;
public:
    BlockGoods(uint8_t id) : blockID(id) {}
    uint8_t GetID() const override { return blockID; }

    bool OnLeftClick(UseContext& ctx) override {
        // AABB 碰撞检测：防止把方块放自己脚底卡住
        bool playerHit = (ctx.targetX >= floor(ctx.player.pos.x - ctx.player.size.x / 2) &&
            ctx.targetX <= floor(ctx.player.pos.x + ctx.player.size.x / 2) &&
            ctx.targetY >= floor(ctx.player.pos.y) &&
            ctx.targetY <= floor(ctx.player.pos.y + ctx.player.size.y));

        if (!playerHit && !ctx.world.IsSolid(ctx.targetX, ctx.targetY)) {
            ctx.world.SetBlock(ctx.targetX, ctx.targetY, blockID);
            // 调用 World 的静态物理函数
            World::CheckAndSpawnFallingSand(ctx.targetX, ctx.targetY, ctx.world, ctx.entities);
            return true; // 消耗一个物品
        }
        return false;
    }
};

// ==========================================
// 2. 特殊物品：花 (被动加速)
// ==========================================
class FlowerGoods : public BlockGoods {
public:
    FlowerGoods() : BlockGoods(FLOWER) {}

    // [被动效果] 拥有花时，速度翻倍
    void OnPassiveUpdate(Player& player) override {
        player.speedMultiplier *= 1.0f; // 这里的倍率会叠加，所以在每帧开始要重置为1
    }
};

// ==========================================
// 3. 武器：弓 (发射背包里的箭)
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

            // 扣除弹药
            ctx.player.inv[slotIdx].count--;

            Vec2 origin = ctx.player.pos + Vec2(0, ctx.player.size.y * 0.2f);
            Vec2 target(ctx.mouseWorldX, ctx.mouseWorldY);
            Vec2 dir = (target - origin).Normalized();
            Vec2 velocity = dir * 40.0f;

            // [核心修改] 根据弹药类型，生成不同的实体类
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
// 4. 武器：爆炸箭 (如果直接拿在手里用)
// ==========================================
// 这里我们定义它 OnLeftClick 啥都不做 (return false)，只作为弹药
// 如果你想让它能手扔，可以在这里写逻辑
class ArrowGoods : public Goods {
    uint8_t id;
public:
    ArrowGoods(uint8_t _id) : id(_id) {}
    uint8_t GetID() const override { return id; }

    // 箭直接拿手里点左键无效，必须用弓射
    bool OnLeftClick(UseContext& ctx) override { return false; }
};

// ==========================================
// 注册表初始化
// ==========================================
void GoodsRegistry::Init() {
    // 注册所有方块
    auto RegBlock = [&](uint8_t id) { Register(id, std::make_shared<BlockGoods>(id)); };
    RegBlock(DIRT); RegBlock(STONE); RegBlock(LOG); RegBlock(LEAVES);
    RegBlock(SAND); RegBlock(SNOW); RegBlock(GRASS); RegBlock(BEDROCK);

    // 注册特殊物品
    Register(FLOWER, std::make_shared<FlowerGoods>());
    Register(BOW, std::make_shared<BowGoods>());
    Register(ARROW, std::make_shared<ArrowGoods>(ARROW));
    Register(EXPLOSIVE_ARROW, std::make_shared<ArrowGoods>(EXPLOSIVE_ARROW));
}