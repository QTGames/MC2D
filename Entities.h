#pragma once
#include <vector>
#include <memory>
#include <cmath>
#include <windows.h>
#include "World.h"
#include "Blocks.h"

// Forward declaration
class Entity;

// Game scene context
struct GameScene {
    World& world;
    std::vector<std::unique_ptr<Entity>>& entities;
    float dt;
};

enum EntityType { ENT_PLAYER, ENT_LOOT, ENT_FALLING_BLOCK, ENT_ARROW, ENT_SLIME };

const float GRAVITY = 60.0f;
const float PI = 3.14159265f;

// Loot lifetime in seconds - changed from 60 to 30 seconds
const float LOOT_LIFETIME = 30.0f;

// ==========================================
// Entity Base Class
// ==========================================
class Entity {
public:
    static int NextID() { static int _id = 0; return ++_id; }
    int id;
    EntityType type;
    Vec2 pos, vel, size;
    bool grounded = false;
    bool active = true;
    float mass = 1.0f;

    Entity(EntityType t, Vec2 p, Vec2 s) : type(t), pos(p), size(s), id(NextID()) {}
    virtual ~Entity() {}

    virtual void Update(GameScene& scene) {
        vel.y -= GRAVITY * scene.dt;
        if (vel.y < -40) vel.y = -40;

        pos.x += vel.x * scene.dt;
        Resolve(scene.world, true);
        pos.y += vel.y * scene.dt;
        grounded = false;
        Resolve(scene.world, false);

        if (grounded) vel.x *= 0.5f; else vel.x *= 0.95f;
    }

    void Resolve(World& w, bool onX) {
        int minX = (int)floor(pos.x - size.x / 2 + 0.05f);
        int maxX = (int)floor(pos.x + size.x / 2 - 0.05f);
        int minY = (int)floor(pos.y);
        int maxY = (int)floor(pos.y + size.y - 0.05f);

        for (int x = minX; x <= maxX; x++) {
            for (int y = minY; y <= maxY; y++) {
                if (w.IsSolid(x, y)) {
                    if (onX) {
                        if (vel.x > 0) pos.x = x - size.x / 2 - 0.001f;
                        else pos.x = x + 1 + size.x / 2 + 0.001f;
                        vel.x = 0;
                    }
                    else {
                        if (vel.y > 0) { pos.y = y - size.y - 0.001f; vel.y = 0; }
                        else { pos.y = (float)(y + 1); vel.y = 0; grounded = true; }
                    }
                    return;
                }
            }
        }
    }

    bool Intersects(const Entity* other) const {
        return (std::abs(pos.x - other->pos.x) * 2 < (size.x + other->size.x)) &&
            (std::abs(pos.y + size.y / 2 - (other->pos.y + other->size.y / 2)) * 2 < (size.y + other->size.y));
    }
};

// ==========================================
// Arrow Base Class
// ==========================================
class Arrow : public Entity {
public:
    bool isStuck = false;
    int stuckToEntityID = 0;
    Vec2 stickOffset;
    float stuckTime = 0.0f;
    float rotation = 0.0f;
    int stuckGridX = 0;
    int stuckGridY = 0;

    struct { float r, g, b; } renderColor;

    Arrow(Vec2 p, Vec2 v) : Entity(ENT_ARROW, p, Vec2(0.8f, 0.2f)) {
        vel = v;
        mass = 0.2f;
        renderColor = { 1.0f, 1.0f, 1.0f };
    }

    virtual void OnHitBlock(GameScene& scene, int x, int y) {
        isStuck = true;
        vel = Vec2(0, 0);
        stuckGridX = x;
        stuckGridY = y;
        scene.world.AddStuckArrow(x, y, this);
    }

    virtual void OnHitEntity(GameScene& scene, Entity* target) {
        target->vel += vel * (mass / target->mass);
        target->vel.y += 5.0f;
        target->grounded = false;

        stuckToEntityID = target->id;
        stickOffset = pos - target->pos;
        vel = Vec2(0, 0);
        stuckTime = 0.0f;
    }

    void Update(GameScene& scene) override {
        if (stuckToEntityID != 0) {
            stuckTime += scene.dt;
            if (stuckTime > 10.0f) active = false;

            Entity* host = nullptr;
            for (auto& e : scene.entities) { if (e->id == stuckToEntityID) { host = e.get(); break; } }

            if (host && host->active) pos = host->pos + stickOffset;
            else { stuckToEntityID = 0; vel = Vec2(0, -5.0f); }
            return;
        }

        if (isStuck) {
            stuckTime += scene.dt;
            if (stuckTime > 10.0f) active = false;
            return;
        }

        if (vel.Length() > 0.1f) rotation = atan2(vel.y, vel.x) * 180.0f / PI;
        vel.y -= GRAVITY * scene.dt * 0.5f;

        Vec2 nextPos = pos + vel * scene.dt;

        for (auto& target : scene.entities) {
            if (target.get() == this) continue;
            if (target->type == ENT_SLIME && target->active) {
                if (Intersects(target.get())) {
                    OnHitEntity(scene, target.get());
                    return;
                }
            }
        }

        Vec2 tipPos = nextPos + vel.Normalized() * (size.x * 0.5f);
        int gridX = (int)floor(tipPos.x);
        int gridY = (int)floor(tipPos.y);

        if (scene.world.IsSolid(gridX, gridY)) {
            pos = nextPos;
            OnHitBlock(scene, gridX, gridY);
        }
        else {
            pos = nextPos;
        }
    }
};

class NormalArrow : public Arrow {
public:
    NormalArrow(Vec2 p, Vec2 v) : Arrow(p, v) {
        renderColor = { 1.0f, 1.0f, 1.0f };
    }
    void OnHitEntity(GameScene& scene, Entity* target) override {
        Arrow::OnHitEntity(scene, target);
    }
};

class ExplosiveArrow : public Arrow {
public:
    ExplosiveArrow(Vec2 p, Vec2 v) : Arrow(p, v) {
        renderColor = { 1.0f, 0.2f, 0.2f };
    }
    void OnHitBlock(GameScene& scene, int x, int y) override {
        scene.world.Explode(pos, 14.0f, 25.0f, scene);
        active = false;
    }
    void OnHitEntity(GameScene& scene, Entity* target) override {
        scene.world.Explode(pos, 4.0f, 25.0f, scene);
        active = false;
    }
};

class Slime : public Entity {
public:
    float hp;
    float maxHp;
    float jumpTimer;
    float timeToNextJump;

    Slime(Vec2 p) : Entity(ENT_SLIME, p, Vec2(1, 1)) {
        float scale = 0.8f + (rand() % 18) / 10.0f;
        size = Vec2(scale, scale);
        mass = scale * scale * 2.0f;
        maxHp = 30.0f * scale;
        hp = maxHp;
        jumpTimer = 0;
        timeToNextJump = 1.0f + (rand() % 20) / 10.0f;
    }

    void Update(GameScene& scene) override {
        Entity::Update(scene);
        if (grounded) {
            jumpTimer += scene.dt;
            if (jumpTimer > timeToNextJump) {
                float jumpDir = (rand() % 2 == 0) ? -1.0f : 1.0f;
                vel.y = 15.0f;
                vel.x = jumpDir * 5.0f;
                jumpTimer = 0;
                timeToNextJump = 1.0f + (rand() % 20) / 10.0f;
            }
        }
    }

    void TakeDamage(float dmg) {
        hp -= dmg;
        if (hp <= 0) active = false;
    }
};

// ==========================================
// Loot Entity - Item drop
// ==========================================
class Loot : public Entity {
public:
    uint8_t blockID;
    float liveTime = 0;

    // Default constructor - random velocity
    Loot(Vec2 p, uint8_t id) : Entity(ENT_LOOT, p, Vec2(0.4f, 0.4f)), blockID(id) {
        vel.x = (rand() % 10 - 5) * 1.0f;
        vel.y = 5.0f;
    }

    // Constructor with custom velocity - for chest drops and explosions
    Loot(Vec2 p, uint8_t id, Vec2 initialVel) : Entity(ENT_LOOT, p, Vec2(0.4f, 0.4f)), blockID(id) {
        vel = initialVel;
    }

    void Update(GameScene& scene) override {
        Entity::Update(scene);
        liveTime += scene.dt;
        // Despawn after LOOT_LIFETIME seconds (30 seconds)
        if (liveTime > LOOT_LIFETIME) active = false;
    }
};

class FallingBlock : public Entity {
public:
    uint8_t blockID;
    FallingBlock(Vec2 p, uint8_t id) : Entity(ENT_FALLING_BLOCK, p, Vec2(0.98f, 0.98f)), blockID(id) {}
    void Update(GameScene& scene) override {
        Entity::Update(scene);
        if (grounded && abs(vel.y) < 0.1f) {
            int bx = (int)floor(pos.x);
            int by = (int)round(pos.y);
            if (scene.world.IsSolid(bx, by)) by++;
            scene.world.SetBlock(bx, by, blockID);
            active = false;
        }
    }
};

// ==========================================
// Player Class
// ==========================================
class Player : public Entity {
public:
    int slot = 0;
    std::vector<InventorySlot> inv;
    Vec2 camPos;
    int targetX = 0, targetY = 0;
    bool hasTarget = false;
    int uiOffset = 0;
    const int UI_VISIBLE_SLOTS = 12;
    float baseSpeed = 80.0f;
    float speedMultiplier = 1.0f;

    // Cursor item for UI drag-drop
    InventorySlot cursorItem;

    Player(Vec2 p) : Entity(ENT_PLAYER, p, Vec2(0.6f, 1.8f)), cursorItem(AIR, 0) {
        mass = 80.0f;
        inv.push_back({ BOW, 1 });
        inv.push_back({ ARROW, 3 });
        inv.push_back({ EXPLOSIVE_ARROW, 64 });
        inv.push_back({ CHEST, 10 });  // Give player 10 chests
        uint8_t types[] = { DIRT, STONE, LOG, LEAVES, FLOWER, SAND, SNOW, GRASS, BEDROCK };
        int typeCount = sizeof(types) / sizeof(uint8_t);
        for (int i = 0; i < 97; i++) {
            uint8_t t = types[i % typeCount];
            inv.push_back({ t, (i % 64) + 1 });
        }
    }

    float GetCurrentSpeed() const { return baseSpeed * speedMultiplier; }

    void Collect(uint8_t id) {
        if (id == AIR) return;
        bool found = false;
        for (auto& s : inv) { if (s.id == id) { s.count++; found = true; break; } }
        if (!found) inv.push_back({ id, 1 });
    }

    void UpdateCamera() {
        float targetCamX = pos.x;
        float targetCamY = pos.y + 10.0f;
        camPos.x += (targetCamX - camPos.x) * 0.1f;
        camPos.y += (targetCamY - camPos.y) * 0.1f;
        if (camPos.y < 30.0f) camPos.y = 30.0f;
        if (camPos.y > 256 - 30.0f) camPos.y = 256 - 30.0f;
        if (camPos.x < 30.0f) camPos.x = 30.0f;
    }

    // Get currently selected slot
    InventorySlot& GetSelectedSlot() {
        if (slot >= 0 && slot < (int)inv.size()) {
            return inv[slot];
        }
        static InventorySlot empty(AIR, 0);
        return empty;
    }
};