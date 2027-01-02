#include "entity_registry.h"
#include "game_folder.h"
#include <algorithm>

const int EntityRegistry::STORY2_LIGHTNING_INTERVALS[10] = {
    100, 3, 80, 2, 100, 60, 2, 120, 100, -1
};

const uint8_t EntityRegistry::STORY5_MINECART_SEGMENTS[44] = {
    // Segments 0..27: Mine-Cart Ride through Deadly Caves
    0, 4, 5, 3, 2, 5, 7, 9, 10, 14, 10, 11, 3, 4, 5, 3, 5, 1, 7, 7, 9, 12, 14, 11, 7, 7, 4, 3,
    // Segment 28 (0x1c): Type 15 -> Boss 5 Arachne (tid=0x2F) Spawn!
    15,
    // Segments 29..43 (0x1d..0x2b): Boss 5 Arena Auto-Scroll Loop
    8, 3, 4, 3, 4, 8, 3, 8, 4, 3, 4, 8, 8, 4, 3
};

static const EntityDef kEntityTable[] = {
    // ===== STAGE 1 (ENEMY1.COM) =====
    { 1, 0x3f, BehaviorKind::WALKER,        3,  1, 300,  70.f,  0, 6, false, "Werecat Walker" },
    { 1, 0x40, BehaviorKind::WALKER,        3,  1, 300, 110.f, 11, 4, false, "Werecat Runner" },
    { 1, 0x42, BehaviorKind::LEAPER,        3,  1, 300, 135.f, 11, 4, false, "Werecat Pouncer" },
    { 1, 0x45, BehaviorKind::LEAPER,        3,  1, 300, 120.f, 11, 4, false, "Werecat Ambush" },
    { 1, 0x49, BehaviorKind::KNIGHT,        3,  9, 500,  58.f, 24, 5, false, "Armored Halberd Knight" },
    { 1, 0x4a, BehaviorKind::TURRET,        3,  1, 500,   0.f, 21, 2, false, "Skeleton Archer" },
    { 1, 0x4e, BehaviorKind::CRAWLER,       5,  6, 100,  48.f,  8, 4, true,  "Armored Shell Crawler" },
    { 1, 0x4f, BehaviorKind::LEAPER,        5,  1, 100,  85.f, 12, 3, false, "Hopping Toad" },
    { 1, 0x50, BehaviorKind::LEAPER,        5,  1, 100, 105.f, 12, 3, false, "Horizontal Hopper" },

    // ===== STAGE 2 (ENEMY2.COM — BG2N Storm -> BG2 Crypts) =====
    { 2, 0x40, BehaviorKind::WALKER,        3,  2, 200,  42.f,  0, 3, false, "Rising Crypt Zombie" },
    { 2, 0x41, BehaviorKind::FLYER,         3,  1, 300, 115.f, 41, 1, false, "Sine-Wave Ghost" },
    { 2, 0x44, BehaviorKind::KNIGHT,        3,  5, 200,  55.f, 18, 6, false, "Crypt Skeleton Knight" },
    { 2, 0x45, BehaviorKind::CHARGER,       3,  5, 500, 155.f, 42, 2, false, "Hellhound Charger" },
    { 2, 0x46, BehaviorKind::FLYER,         3,  1, 200, 110.f, 49, 3, false, "Hanging Ceiling Bat" },
    { 2, 0x48, BehaviorKind::CRAWLER,       5,  6, 100,  48.f,  7, 4, true,  "Armored Shell Crawler" },

    // ===== STAGE 3 (ENEMY3.COM — Haunted Castle Labyrinth) =====
    { 3, 0x40, BehaviorKind::WALKER,        3,  2, 200,  44.f,  0, 5, false, "Rising Forest Zombie" },
    { 3, 0x42, BehaviorKind::KNIGHT,        3,  5, 400,  58.f, 12, 6, false, "Dark Blade Knight" },
    { 3, 0x44, BehaviorKind::HARPY,         3,  9, 500, 145.f, 28, 3, false, "Dive-Bombing Harpy" },
    { 3, 0x45, BehaviorKind::LEAPER,        5,  1, 100,  85.f,  6, 3, false, "Hopping Toad" },
    { 3, 0x46, BehaviorKind::LEAPER,        5,  1, 100, 105.f,  6, 3, false, "Horizontal Hopper" },
    { 3, 0x48, BehaviorKind::KNIGHT,        3,  5, 300,  58.f, 32, 6, false, "Bone Sword Knight" },

    // ===== STAGE 4 (ENEMY4.COM — Vertical Bridge Tower / Gateau #1) =====
    { 4, 0x3f, BehaviorKind::BEHOLDER,      5,  9, 700,  55.f,  0, 3, false, "Orbiting Beholder" },
    { 4, 0x41, BehaviorKind::TURRET,        5,  6, 500,   0.f,  4, 3, false, "Wall Gargoyle Spitter" },
    { 4, 0x44, BehaviorKind::FLYER,         3,  1, 300, 115.f,  0, 1, false, "Sine-Wave Ghost" },
    { 4, 0x46, BehaviorKind::TURRET,        3,  1, 100,   0.f,  9, 2, false, "Skeleton Archer" },
    { 4, 0x48, BehaviorKind::FLYER,         3,  1, 200, 110.f,  6, 3, false, "Hanging Ceiling Bat" },
    { 4, 0x4b, BehaviorKind::KNIGHT,        3,  9, 500,  56.f, 12, 5, false, "Armored Halberd Knight" },

    // ===== STAGE 5 (ENEMY5.COM — Deadly Caves & Mine Carts!) =====
    { 5, 0x40, BehaviorKind::TURRET,        5,  5, 300,   0.f,  9, 5, false, "Floor Clinging Spitter" },
    { 5, 0x41, BehaviorKind::TURRET,        5,  5, 300,   0.f, 14, 5, false, "Left-Wall Spitter" },
    { 5, 0x42, BehaviorKind::TURRET,        5,  5, 300,   0.f, 19, 5, false, "Right-Wall Spitter" },
    { 5, 0x43, BehaviorKind::TURRET,        5,  5, 300,   0.f, 24, 5, false, "Ceiling Spitter" },
    { 5, 0x44, BehaviorKind::KEY_BRUTE,     3, 25, 900,  72.f, 14, 6, false, "Key-Guardian Brute" },
    { 5, 0x45, BehaviorKind::PARASITE_WORM, 3,  9, 400,  95.f,  0, 6, false, "Ceiling Parasite Worm" },
    { 5, 0x4e, BehaviorKind::CRAWLER,       5,  6, 100,  48.f, 44, 4, true,  "Armored Shell Crawler" },
    { 5, 0x4f, BehaviorKind::SILK_SPIDER,   5,  6, 200,  58.f, 48, 3, false, "Hanging Spider on Silk" },
    { 5, 0x54, BehaviorKind::TURRET,        3,  1, 100,   0.f, 33, 2, false, "Skeleton Archer" },
    { 5, 0x56, BehaviorKind::CANNON,        3,  8, 300,   0.f, 36, 1, false, "Wall Cannon (3-Burst)" },
    { 5, 0x58, BehaviorKind::HARPY,         3,  9, 500, 145.f, 42, 3, false, "Dive-Bombing Harpy" },

    // ===== STAGE 6 (ENEMY6.COM — Flooded Sanctuary) =====
    { 6, 0x40, BehaviorKind::LEAPER,        3,  1, 100, 110.f, 17, 3, false, "Swimming Stingray" },
    { 6, 0x41, BehaviorKind::FLYER,         3,  9, 500, 125.f, 22, 3, false, "Winged Chapel Demon" },
    { 6, 0x42, BehaviorKind::ACID_DROP,     5,255,   0,   0.f,120, 7, false, "Ceiling Acid Droplet" },
    { 6, 0x43, BehaviorKind::TURRET,        3,  5, 300,   0.f, 34, 3, false, "Standing Sorcerer" },
    { 6, 0x45, BehaviorKind::TURRET,        5,  5, 300,   0.f,131, 5, false, "Floor Spitter" },
    { 6, 0x46, BehaviorKind::TURRET,        5,  5, 300,   0.f,136, 5, false, "Left-Wall Spitter" },
    { 6, 0x47, BehaviorKind::TURRET,        5,  5, 300,   0.f,141, 5, false, "Right-Wall Spitter" },
    { 6, 0x48, BehaviorKind::TURRET,        5,  5, 300,   0.f,146, 5, false, "Ceiling Spitter" },
    { 6, 0x49, BehaviorKind::BEHOLDER,      5,  9, 700,  55.f,155, 3, false, "Orbiting Beholder" },

    // ===== STAGE 7 (ENEMY7.COM — Aqueduct & Ramparts) =====
    { 7, 0x40, BehaviorKind::LEAPER,        3,  1, 100, 110.f, 21, 4, false, "Aqueduct Hopper" },
    { 7, 0x41, BehaviorKind::CHARGER,       3,  8, 500, 185.f,  5, 6, false, "Aqueduct Charger Beast" },
    { 7, 0x44, BehaviorKind::FLYER,         3,  1, 200, 145.f, 35, 6, false, "Swooping Flyer" },
    { 7, 0x45, BehaviorKind::CRAWLER,       5,  6, 100,  48.f,  1, 4, true,  "Armored Shell Crawler" },
    { 7, 0x46, BehaviorKind::WATER_FISH,    5,255,   0,   0.f,  5, 1, false, "Leaping Geyser Fish" },
    { 7, 0x4a, BehaviorKind::TURRET,        5,  6, 500,   0.f,  6, 3, false, "Wall Gargoyle Spitter" },

    // ===== STAGE 8 (ENEMY8.COM — Clocktower!) =====
    { 8, 0x45, BehaviorKind::KNIGHT,        3,  5, 200,  55.f,  0, 6, false, "Tower Knight Slow" },
    { 8, 0x46, BehaviorKind::KNIGHT,        3,  5, 400,  78.f, 19, 4, false, "Tower Knight Fast" },
    { 8, 0x47, BehaviorKind::CHARGER,       3,  5, 500, 155.f, 24, 2, false, "Hellhound Charger" },
    { 8, 0x48, BehaviorKind::FLYER,         3,  1, 300, 115.f, 23, 1, false, "Sine-Wave Ghost" },
    { 8, 0x49, BehaviorKind::FLYER,         3,  1, 300, 120.f, 23, 1, false, "Sine-Wave Ghost 2" },
    { 8, 0x4a, BehaviorKind::GOLEM,         3, 10, 700,  42.f, 26, 4, false, "Flame Golem Patrol" },
    { 8, 0x4c, BehaviorKind::GOLEM,         3, 10, 700,   0.f, 26, 4, false, "Flame Golem Guard" },

    // ===== STAGE 9 (ENEMY9.COM — Outer Keep & Royal Tower) =====
    { 9, 0x3f, BehaviorKind::WALKER,        3,  1, 300,  70.f, 16, 6, false, "Werecat Walker" },
    { 9, 0x40, BehaviorKind::WALKER,        3,  1, 300, 115.f, 27, 4, false, "Werecat Runner" },
    { 9, 0x41, BehaviorKind::LEAPER,        3,  1, 300, 130.f, 16, 6, false, "Werecat Leaper" },
    { 9, 0x42, BehaviorKind::LEAPER,        3,  1, 300, 140.f, 27, 4, false, "Werecat Pouncer" },
    { 9, 0x43, BehaviorKind::LEAPER,        3,  1, 300, 140.f, 16, 6, false, "Werecat Ambush" },
    { 9, 0x49, BehaviorKind::KNIGHT,        3,  5, 300,  58.f,  0, 6, false, "Bone Sword Knight" },
    { 9, 0x4a, BehaviorKind::CRAWLER,       5,  6, 100,  48.f,  0, 4, true,  "Armored Shell Crawler" },
    { 9, 0x4b, BehaviorKind::HARPY,         3,  9, 500, 150.f, 37, 3, false, "Dive-Bombing Harpy" },
    { 9, 0x4c, BehaviorKind::TURRET,        3,  1, 100,   0.f, 41, 2, false, "Skeleton Archer" },
    { 9, 0x4e, BehaviorKind::FLYER,         3,  1, 200, 115.f, 49, 3, false, "Hanging Ceiling Bat" },
};

// Exact STORY1..10.COM progression (NOTE: Stage 2 starts on Map 3 BG2N -> warps to Map 2 BG2!)
// Names: 1-5 from the PC-98 manual (p. 15-16); 6-10 have none there, so the titles of their music (JO 0x76A5).
static const StageFlowEntry kStageFlow[21] = {
    {  0,  0, 0,  1, "", "" },
    {  1,  1, 0,  3, "STAGE 1: RUINED VILLAGE", "ETAP 1: ZRUJNOWANA WIOSKA" },
    {  2,  2, 1,  4, "STAGE 2-2: GRAVEYARD CRYPTS (BOSS 2)", "ETAP 2-2: KATAKUMBY CMENTARZA (BOSS 2)" },
    {  3,  2, 0,  2, "STAGE 2-1: GRAVEYARD", "ETAP 2-1: CMENTARZ" },
    {  4,  3, 0,  5, "STAGE 3: CHAPEL", "ETAP 3: KAPLICA" },
    {  5,  4, 0,  6, "STAGE 4: UPPER CHAPEL (GATEAU #1)", "ETAP 4: GÓRNA CZĘŚĆ KAPLICY (GATEAU)" },
    {  6,  5, 0,  7, "STAGE 5-1: UNDERGROUND CAVE", "ETAP 5-1: PODZIEMNA JASKINIA" },
    {  7,  5, 1,  8, "STAGE 5-2: BURNING MINE",              "ETAP 5-2: PŁONĄCA KOPALNIA" },
    {  8,  5, 2,  9, "STAGE 5-3: MINE CARTS",  "ETAP 5-3: WÓZKI KOPALNIANE" },
    {  9,  6, 0, 10, "STAGE 6-1: WATER GATE", "ETAP 6-1: WODNA BRAMA" },
    { 10,  6, 1, 11, "STAGE 6-2: SERPENT LAIR (BOSS 6)",     "ETAP 6-2: LEŻE WĘŻA (BOSS 6)" },
    { 11,  7, 0, 12, "STAGE 7: RED SUNSET", "ETAP 7: CZERWONY ZACHÓD" },
    { 12,  8, 0, 13, "STAGE 8-1: TOWER OF DESTINY", "ETAP 8-1: WIEŻA PRZEZNACZENIA" },
    { 13,  8, 1, 14, "STAGE 8-2: MOONLIT BATTLEMENTS",       "ETAP 8-2: BLANKI W BLASKU KSIĘŻYCA" },
    { 14,  8, 2, 15, "STAGE 8-3: GREAT SKELETON PEAKS (BOSS 8)", "ETAP 8-3: GÓRY WIELKIEGO SZKIELETU (BOSS 8)" },
    { 15,  9, 0, 16, "STAGE 9-1: OUTER KEEP",                "ETAP 9-1: ZEWNĘTRZNA TWIERDZA" },
    { 16,  9, 1, 17, "STAGE 9-2: KEEP BRIDGE",               "ETAP 9-2: MOST TWIERDZY" },
    { 17,  9, 2, 18, "STAGE 9-3: ROYAL TOWER (GATEAU #2)",   "ETAP 9-3: KRÓLEWSKA WIEŻA (GATEAU)" },
    { 18, 10, 0, 19, "STAGE 10-1: CASTLE, MARY'S HALL", "ETAP 10-1: ZAMEK, SALA MARY" },
    { 19, 10, 1, 20, "STAGE 10-2: THRONE OF MONTE-CARLO",    "ETAP 10-2: TRON MARKIZA" },
    { 20, 10, 2,  0, "STAGE 10-3: FINAL BATTLE",             "ETAP 10-3: OSTATECZNA BITWA" },
};

const EntityDef* EntityRegistry::lookup(int stageAct, int tid) {
    for (const auto& def : kEntityTable) {
        if (def.stage == stageAct && def.tid == tid) return &def;
    }
    return nullptr;
}

int EntityRegistry::actOfMap(int mapNum) {
    return kStageFlow[std::clamp(mapNum, 1, 20)].actNum;
}

int EntityRegistry::firstMapOfAct(int actNum) {
    static const int kFirst[11] = { 1, 1, 3, 4, 5, 6, 9, 11, 12, 15, 18 };
    return kFirst[std::clamp(actNum, 1, 10)];
}

int EntityRegistry::nextMapAfter(int mapNum) {
    return kStageFlow[std::clamp(mapNum, 1, 20)].nextMapOnClear;
}

// HUD label "5-2" / "3": round number, plus the map's place inside a round that has several maps.
std::string EntityRegistry::mapLabel(int mapNum) {
    if (const std::string own = gamedir::line("label" + std::to_string(mapNum)); !own.empty()) return own;
    const StageFlowEntry& e = kStageFlow[std::clamp(mapNum, 1, 20)];
    int maps = 0;
    for (int m = 1; m <= 20; ++m) maps += kStageFlow[m].actNum == e.actNum;
    return maps > 1 ? std::to_string(e.actNum) + "-" + std::to_string(e.submapIdx + 1) : std::to_string(e.actNum);
}

const char* EntityRegistry::mapTitle(int mapNum, bool polish) {
    const auto& e = kStageFlow[std::clamp(mapNum, 1, 20)];
    return gamedir::word("stage" + std::to_string(mapNum), polish, polish ? e.titlePl : e.titleEn);
}
