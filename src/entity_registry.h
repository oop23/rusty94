#pragma once
#include <cstdint>
#include <string>

// ============================================================================
// Modular Ghidra 12.1.3-Verified Entity & Stage Registry (ENEMY1..10 + STORY1..10)
// Keeps every stage's local tid (0x2F..0x58) isolated per stage (0 collisions!)
// while unifying all behavior archetypes in clean, moddable C++17.
// ============================================================================

enum class BehaviorKind : uint8_t {
    WALKER = 0,         // Patrols ground, turns at walls/ledges (Werecat, Zombie)
    LEAPER = 1,         // Rushes & leaps toward Rusty (Werecat Pouncer, Toad, Stingray)
    KNIGHT = 2,         // High-HP Armored/Sword Knight with lunge
    TURRET = 3,         // Stationary Archer / Wall Gargoyle / 4-Way Spitter / Cannon
    FLYER = 4,          // Sine-wave Ghost / Hanging Ceiling Bat / Curved Flyer
    HARPY = 5,          // Dive-bombing Harpy
    BEHOLDER = 6,       // Orbiting Beholder that swells & explodes into 6-way radial bullets!
    CHARGER = 7,        // Fast ground Charger (Hellhound, Aqueduct Beast)
    GOLEM = 8,          // Flame Golem spawning tall flame waves
    CRAWLER = 9,        // Armored Shell Crawler (hp=100 shell curl on hit!)
    PARASITE_WORM = 10, // Stage 5 0x45: drops from ceiling & latches onto Rusty's head!
    SILK_SPIDER = 11,   // Stage 5 0x4F: climbs up/down vertical silk thread (L2 & 0x20)!
    KEY_BRUTE = 12,     // Stage 5 0x44: HP=25 jumping key-guardian mini-boss!
    CANNON = 13,        // Stage 5 0x56: 3-shot cannonball burst!
    WATER_FISH = 14,    // Stage 7 0x46..49: leaping geyser fish!
    ACID_DROP = 15      // Stage 6 0x42: ceiling acid/water droplet!
};

struct EntityDef {
    uint8_t stage;      // 1..10 (ENEMY1..10.COM)
    uint8_t tid;        // Local tid (0x3F..0x58)
    BehaviorKind kind;
    uint8_t bank;       // 3 = PAGE3_nL/R (directional), 5 = PAGE3_nM (Bank 5!)
    uint8_t hp;
    uint16_t score;
    float speed;
    uint8_t frameStart;
    uint8_t frameCount;
    bool armored;       // True for 0x4E/0x48/0x45/0x4A armored shell crawlers
    const char* name;
};

struct StageFlowEntry {
    int mapNum;         // 1..20 (BG1..BG20 file index)
    int actNum;         // 1..10 (STORY1..10)
    int submapIdx;      // 0, 1, 2
    int nextMapOnClear; // Next mapNum when this map's boss/warp completes (0 = ending!)
    const char* titleEn;
    const char* titlePl;
};

class EntityRegistry {
public:
    static const EntityDef* lookup(int stageAct, int tid);
    static int actOfMap(int mapNum);
    static int firstMapOfAct(int actNum);
    static int nextMapAfter(int mapNum);
    static const char* mapTitle(int mapNum, bool polish);
    static std::string mapLabel(int mapNum);   // "5-2" / "3"

    // Exact STORY2 @0x0f73 lightning interval table (in 60Hz ticks, -1 terminated)
    static const int STORY2_LIGHTNING_INTERVALS[10];
    // Exact STORY5 @0x12df 44-segment mine-cart track sequence (0..27 ride, 28=Boss 5 spawn, 29..43 boss loop!)
    static const uint8_t STORY5_MINECART_SEGMENTS[44];
};
