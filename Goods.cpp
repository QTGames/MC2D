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