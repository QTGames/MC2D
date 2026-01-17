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