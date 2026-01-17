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