#pragma once
#include "window_size.h"
#include "assets.h"
#include "boot_film.h"
#include "cape.h"
#include "visual_scene.h"
#include "audio.h"
#include "entity_registry.h"
#include "input_map.h"
#include "platform.h"
#include "touch_controls.h"
#include "loc.h"
#include "staff_pictures.h"
#include "giant_arms.h"
#include "giant_show.h"
#include "boss_extras.h"
#include "eclipse.h"
#include "last_soul.h"
#include <array>
#include <SDL.h>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <functional>
#include "heroine.h"
#include "guest.h"
#include <string>
#include <vector>

enum class GameState {
    BOOT_SETUP,
    BOOT_LOGO,
    BOOT_ULTIMACHIP,   // "powered by UltimaChip R" card, only when music mode 3 is selected
    BOOT_DISCLAIMER,   // first of all: a fan project (then, in West, the two firms that never were)
    BOOT_COPYRIGHT,    // whose game it is, as on a cartridge of 1995 (after the setup)
    BOOT_NIGHTWICK,
    BOOT_WESTGATE,
    OPENING,
    SHOW,              // a scene that the programs of another game play by themselves (guest_show.h)
    TITLE,
    SOUND_TEST,
    INTRO,
    WORLD_MAP,
    PLAYING,
    PAUSED,
    STAGE_CLEAR,
    OUTRO_VS2,
    CUTSCENE,
    GAME_OVER,
    HEROINE,      // another game: who plays, see heroine_play.h
    JOURNAL,      // Rusty's journal, see journal.h
    SCENE,        // a small scene between the rounds, see scene_play.h
    VISUAL        // VISUAL.COM scene replayed from its bytecode (VS2..VS6), see visual_scene.h
};

enum class AspectMode {
    CRT_4_3_BEZEL = 0,   // True 4:3 CRT vertical aspect (640x480 inside 854x480 with Gothic/PC-98 bezel!)
    WIDE_FILL = 3        // the slim dots of the 4:3 tube (1 : 1.2), and as many columns of the map as the screen has room for (640..854)
};

enum class SubWeapon {
    NONE = 0,
    FIRE = 1,      // 90s West Classic: Arcing Holy Water -> Floor Flame!
    CROSS = 2,     // 90s West Classic: Returning Spinning Affine Cross Boomerang!
    STAR_RING = 3, // JO.EXE Weapon 1 (0x2c1c/0x3f22): 8-Star Orbiting Magic Ring!
    SHIELD = 4,    // JO.EXE Weapon 2 (0x2be7): shield + afterimages, 200 ticks (14.2 s), 10 hearts
    STOPWATCH = 5  // JO.EXE Weapon 3 (0x2c83): time freeze, 100 ticks (7.1 s), 5 hearts, not in boss fights
};

enum class WhipDir {
    HORIZ = 0,
    UP = 1,        // Pure Up (JO.EXE 0x25fc straight vertical whip!)
    DIAG_UP = 2,   // Up + Left/Right (Super Castlevania IV / SotN diagonal upward-forward!)
    DIAG_DOWN = 3  // Down + Left/Right in mid-air (Super Castlevania IV / SotN diagonal downward-forward!)
};

struct WhipRing {
    float x = 0.0f, y = 0.0f;
    float flashTimer = 0.0f;
    bool placed = false;      // holds an object slot (PC-98 physics)
    int8_t oSlot = -1;        // PC-98 physics: its place 0..23 in JO's object table
};

// ENEMYn type 0x0E (behaviour 17, 0x10AD; hit / death 0x11C3): pushable, breakable crate. x = centre px,
// y = bottom pixel row (JO +0x2E). Half width 4 columns, height 0x1F, HP 10, solid (+0x19 = 1).
struct PushCrate {
    int8_t oSlot = -1;        // PC-98 physics: its place 0..23 in JO's object table
    float x = 0.0f, y = 0.0f;
    float prevX = 0.0f, prevY = 0.0f;   // last tick, for interpolated drawing
    float lagX = 0.0f, lagP = 0.0f;     // on a belt, as Enemy
    float homeX = 0.0f, homeY = 0.0f;   // spawn entry
    int fall = 0;                        // +0x15 fall speed (px per tick)
    int hp = 10;
    bool alive = true;                   // object exists (false = waiting for its spawn entry)
    int breakT = -1;                     // >= 0: break animation tick (state 4)
    uint8_t drop = 0xFF;                 // +0x0F
    int whipSerialHit = -1;
    float flashTimer = 0.0f;
    int tbl = 1;                         // spawn table: 1 = ENEMYn 0x1A0 (respawnable), 2 = 0x29D (spawn once, 82DD)
    bool gone = false;                   // table 2 crate broken: does not come back this round
};

// ENEMYn type 0x20 (behaviour 10, 0x128D): springboard. x = centre, y = bottom row; half width 4 columns, solid.
// +0x40 = how far it is pressed (0..7): height 0x1E..0x10 and the jump bonus given to JO through API B 0x2B (2A13).
struct SpringPad {
    float x = 0.0f, y = 0.0f;
    int cnt = 0, prevCnt = 0;
    bool shot = false;        // its release has been heard
    bool placed = false;      // holds an object slot (PC-98 physics)
    int8_t oSlot = -1;        // PC-98 physics: its place 0..23 in JO's object table
    float height() const { return (float)(0x1E - 2 * cnt); }
};

// Console-style menus (port UI): one page = title + rows; pages stack (OPTIONS -> VIDEO ...). Every row gets its
// text from functions, so the same option rows serve the title screen, New Game and the pause menu.
struct MenuItem {
    std::function<std::string()> label;
    std::function<std::string()> value;      // empty: no value column
    std::function<void(int)> change;         // left / right (-1 / +1)
    std::function<void()> activate;          // confirm; without it confirm acts as change(+1)
    std::function<std::string()> help;       // one line under the panel
    bool gapBefore = false;
    bool off = false;                        // grey, cannot be changed: the game has nothing of the kind
    std::function<float()> bar;              // 0..1: a slider before the value
};
struct MenuPage {
    std::function<std::string()> title;
    std::vector<MenuItem> items;
    int cursor = 0;
    std::function<void()> onBack;            // back on this page (default: pop it; on the root page: nothing)
    int rowH = 17;
    int width = 0;                           // 0: the screen's default width
    std::function<void(int i, int x, int y, int w, bool sel)> drawRow;   // custom row look (save cards)
};

struct StageTrap {
    // 0=SpikePiston(0x21..24, param=dir 0:U 1:D 2:L 3:R), 1=Crusher(0x1D..1F, param=stroke),
    // 2=PendulumAxe(St4 0x49), 3=Stomper(St4 0x4A), 4=CollapseBlock(St1 0x4C/4D),
    // 5=ElectricBarrier(St2/8, param=horiz), 6=ShaftElevator(St5-2 0x47, 528px!)
    int kind = 0;
    int param = 0;
    float homeX = 0.0f, homeY = 0.0f;
    float x = 0.0f, y = 0.0f;
    float prevY = 0.0f;
    float vy = 0.0f;
    float timer = 0.0f;
    bool spawned = false;     // crusher: ENEMY1 spawn window reached (its 14.1 Hz cycle starts then)
    int ptick = 0;            // phase platform 0x26 / 0x27: ticks since spawn (its animation)
    float pAcc = 0.0f;
    int pframe = -1;          // PAGE3_nM frame being shown (-1 = the empty entry)
    bool touched = false;     // +0x40 (touch 0xC81): not solid in the next tick
    bool loadCheck = true;    // spike 0x21..0x24: first tick after loading (already in view -> spawned)
    int hbIdx = 0;            // spike: +0x0C the hit box was taken from this tick
    int fall = 0;             // R8 gear 0x3F: +0x15 fall speed
    float lastBounce = 0.0f;  // R8 gear: +0x44 (y of the last bounce)
    float ty0 = 0.0f, ty1 = 0.0f;   // R8 gear: y at the previous / current tick (drawn interpolated)
    int hits = 0;             // R8 gear, not on PC-98: struck this many times, thrown aside by it
    float push = 0.0f, hitT = 0.0f;
    bool gone = false;        // R8 gear: deleted by 0x581 (its spawn entry stays used)
    bool triggered = false;
    bool active = true;
    bool placed = false;      // holds an object slot (PC-98 physics)
    int8_t oSlot = -1;        // PC-98 physics: its place 0..23 in JO's object table
};

struct Afterimage {
    float x = 0.0f, y = 0.0f;
    int frame = 0;
    float age = 0.0f;
    float life = 16.0f / 60.0f;
    int cape = -1;      // Ultra-HiRez: the cel of the cape at that moment
};

struct MovingPlatform {
    int8_t oSlot = -1;        // PC-98 physics: its place 0..23 in JO's object table
    int kind = 0;       // 0 = SotN Tilting Seesaw Slab, 1 = SotN Gliding Pendulum Platform
    float baseX = 0.0f, baseY = 0.0f;
    float x = 0.0f, y = 0.0f;
    float prevX = 0.0f, prevY = 0.0f;
    float ampX = 0.0f, ampY = 0.0f;
    float speed = 1.4f;
    float tiltDeg = 0.0f;      // Current affine tilt angle (degrees)
    float maxTiltDeg = 14.0f;
    float tiltVel = 0.0f;
    float halfW = 36.0f;
    float phase = 0.0f;
    // kind 2 = original ENEMYn type 0x10 / 0x25 (behaviour 2, 0x163D): x = centre, y = bottom row (rows y-15..y).
    int tid = 0x10;
    int ang = 0;                 // +0x0A: 0 up, 0x40 right, 0x80 down, 0xC0 left
    int homeAng = 0;
    float homeX = 0.0f, homeY = 0.0f;
    float tickX0 = 0.0f, tickY0 = 0.0f, tickX1 = 0.0f, tickY1 = 0.0f;   // last two tick positions (drawn interpolated)
    mutable int oCol0 = -99999, oCol1 = -99999;   // PC-98: +2A before and after the tick; the fraction is signed, so the column changes only on whole columns
    bool active = true;          // spawned (kind 2 waits for its spawn entry)
    bool hitWall = false, hitGround = false;   // +6 / +7 from the last move
    bool skipMove = false;       // +0x40: vertical platform reversed by a touch skips one move
    int ticks = 0;               // kind 3: +0x20, ticks since spawn
    int held = 0; bool slowMove = false;   // Time Slow: ticks waited since the last step
    int trig = 0, count = 0, fall = 0;   // kind 5 (R7 bridge 0x3F): +0x40, +0x41, +0x15
    bool grav = false;           // kind 5: +4 gravity switched on
    // kind 6 = ENEMY5 0x50 (floor slab over the lava shaft, map 6), kind 7 = 0x52 / 0x53 (floor in two halves);
    // trig = the state (+0x11), ticks = +0x20. Solid, 24 columns wide, no carry; what they did outlives a death.
    bool solid = true;           // +0x19 from def[0xF]; ENEMY3 0x47 (the lift's lower half) is drawn only
    float trk[4] = { 0.0f, 0.0f, -1.0f, -1.0f };   // kind 2: left, top, right, bottom of the track its centre travels (platTrack)
    int tbl = 1;                 // spawn table 1 (0x1A0: +0x12 = 1, leaves with the window) / 2 (0x29D: once, stays)
};

struct AmbientMote {
    float x = 0.0f, y = 0.0f;
    float vx = 0.0f, vy = 0.0f;
    float phase = 0.0f;
    float size = 2.0f;
    bool ember = false;
};

struct ScriptLine {
    int slot = -1;
    int ox = 0, oy = 0;
    int voiceId = -1; // Real VOICES.PPL dubbing clip ID (0..27 from VISUAL.COM opcode 0x15!)
    std::string speakerEn, speakerPl;
    std::string textEn, textPl;
};

struct OpeningSlide {
    int frameStart = 0;
    int frameCount = 1;
    float animHz = 0.0f;
    float duration = 4.5f;
    int musicAct = 0;   // 0 = Act 1 sa.asm (MUSS.M2 = Blood Soon Castle), 1 = Act 2 sb.asm (MU02.M2 = Rusty title theme)
    int animMode = 0;   // 0..10: exact OP.COM choreography (pans, XOR wipe, 3-panel Bayer dither, blinks, hair ping-pong, A9 PCM!)
    float fadeIn = 0.8f, fadeOut = 0.8f; // palette fade lengths measured from the original run
    float gap = 0.5f;   // black hold after the scene before the next one starts
    std::string titleEn, titlePl;
    std::string subEn, subPl;
};

struct SeenMap { int w = 0, h = 0; std::vector<uint8_t> cell; };   // which tiles of a stage have been on the screen (the mini map)

struct SaveSlot {
    bool used = false;
    int stage = 1;
    bool bossCheckpoint = false;
    int score = 0;
    int lives = 3;
    int hearts = 15;
    int subWeapon = 2; // SubWeapon::CROSS
    // the state of the map (absent in old saves): without it a load behind a locked door left her with no key for it
    bool full = false;
    bool bag = false;            // between two rounds: no place yet, but what she carries into the next one
    int cpX = 0, cpY = 0, keys[4] = { 0, 0, 0, 0 }, subs = 0, owl = 0, whip = 1;
    uint32_t doorsOpen = 0, candlesTaken = 0;   // bit = place in the stage file
    // the rules this game is played by (diff -1: a save from before they were kept) and when it was made
    int diff = -1, preset = 0, cp = 1, respawn = 0, phys = 0;
    Guest::Purse purse;                         // another game: hearts, MP and the bomb
    long long when = 0;
};

struct OutroLine {
    int slot = 0;      // 0 = Vampire (VS2_01 @ 16,8), 1 = Rusty (VS2_02 @ 376,112)
    int voiceId = -1;  // Real VOICES.PPL dubbing clip ID (28..36 from VISUAL.COM opcode 0x15!)
    std::string speakerEn, speakerPl;
    std::string textEn, textPl;
};

struct CutsceneLine {
    std::string bgKey;
    std::string portKey;
    int voiceId = -1;
    std::string speakerEn, speakerPl;
    std::string textEn, textPl;
};

struct StageCheckpoint {
    float x = 0.0f, y = 0.0f;
    bool reached = false;
};

struct LockedDoor {
    int col = 0;
    int row = 0;
    int keyType = 0;       // 0 = spade, 1 = club, 2 = diamond, 3 = heart (STORYn door tables, byte +5)
    bool unlocked = false;
    float openT = 0.0f;    // F7 extra: seconds into the opening animation (0 = none)
    int side = 1;          // the leaf swings to the right (1) or left (-1), away from Rusty
    bool creaked = false, struck = false;
    float shutT = 1.0f;    // a door a script puts up slides down out of the wall: 0..1
};

static constexpr float kStandTall = 46.0f, kCrouchTall = 30.0f;   // Rusty's cels, from the soles to the hair
static constexpr float kSlabTime = 0.24f;   // a wall or a door coming down
static constexpr float kDoorOpenTime = 1.30f, kDoorSwing = 0.34f, kDoorStrike = 0.86f;   // the key turns, the leaf swings, it meets the wall

struct SubmapWarp {
    bool active = false;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    int nextMap = 0;
};

// Ways between maps given by hand in the .cfg of a map (gate=): any number of them, some of them doors that wait for UP
struct MapGate { float x0, y0, x1, y1; bool door; int map; float x, y, camX, camY; };      // x < 0: the start of that map

struct BossTrigger {
    bool active = false;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    float lockX = 0, lockY = 0;
    float bossX = 0, bossY = 0;
    int bossId = 1;
    int bossHp = 40;
};

struct Player {
    float x = 120.0f;
    float y = 352.0f;  // feet Y in world pixels
    float vx = 0.0f;
    float vy = 0.0f;
    bool facingRight = true;
    bool onGround = false;
    bool crouching = false;
    bool running = false;
    bool onLadder = false;
    float ladderRegrab = 0.0f;   // after a ladder jump: no instant re-grab
    int standingPlatform = -1;

    int hp = 16;
    int maxHp = 16;
    int hearts = 15;
    int keys = 0;
    int keysByColor[4] = { 0, 0, 0, 0 }; // Exact JO.EXE 0x29e7[0..3] 4 key types!
    int whipLevel = 1; // 1=Leather, 2=Silver Chain, 3=Crimson Flame Whip!
    int score = 0;
    int lives = 3;
    SubWeapon sub = SubWeapon::NONE; // Start empty — unlock subweapons by picking them up!
    uint32_t unlockedSubs = 0;       // Bitmask of collected subweapons (1 << (int)SubWeapon)
    bool hasOwl = false;             // Separate automatic Owl Familiar (JO.EXE 0x3f85) — NOT active at start, NOT a weapon slot!

    // Symphony of the Night dynamic flowing cape physics trail (7 cloth nodes!)
    static constexpr int CAPE_NODES = 7;
    float capeX[CAPE_NODES] = {};
    float capeY[CAPE_NODES] = {};
    bool capeInit = false;

    float animTimer = 0.0f;
    float whipTimer = 0.0f;
    float whipDuration = 7.0f / 14.1f;   // JO 0x2AEC: counter 25FB runs 1..7, one per tick, then clears
    WhipDir whipDir = WhipDir::HORIZ;
    bool whipHitDealt = false;
    bool airJumped = false;              // the second jump of a heroine who has one (heroine.h)
    int whipSerial = 0;                  // bumped per swing: an object is hit at most once per swing (kernel 0x4AC9: 5-tick invulnerability)
    float coyoteTimer = 0.0f;
    // PC-98 physics option (JO 0x2D46 / 0x346F / 0x2F5A): 2A0F speed, 25F3 air step, 2A11 fall speed (px per tick),
    // 25F8 skid, 25FA skid sound, 25F9 skid without a step; ticks in the air since leaving the ground; jumped
    int oMom = 0, oAirDir = 0, oVy = 0, oAirTicks = 0;
    bool oHeadHit = false;   // JO 2603: her head met the ceiling in the last tick
    int oGrip = 0, oLadAnim = -1;         // PC-98 ladder: 2601 grip (4 = holding, side keys count it down), 2600 cel step
    float oAcc = 0.0f;
    bool oLiftLand = false;               // PC-98: landed on a lift in its pass this tick (drawn as the air cel)
    bool oRodePrev = false;               // PC-98: the lift had her at the start of this tick
    bool oRideFlat = false;               // PC-98: 2A85, a platform moving sideways carried her in the last objects pass (API B 0x37)
    int oRidePlat = -1; float oRideBase = 0.0f;   // PC-98: the platform she rides and its x fraction when she stepped on (drawing only)
    bool oRideLift = false;               // PC-98: a platform put her on its top this tick (0x1687 / API B 0x13)
    int oPush16 = 0;                      // 25FE: push tick counter 0..15 (two steps), picks the 0x27BC draw entry
    int oPushCel = 0;                     // 25FD: push cel 34 while > 0; set to 2 by a push tick, -1 per free move tick (0x328E)
    int oCel = 0;                         // 25F0: walk / run cel 0..7, +1 per moving tick (0x283C)
    int oPushN = 0, oPushDir = 0;
    bool oFloorHit = false;   // PC-98 physics: the last tick's fall was cut short by the map (29F6 cleared in that tick)
    bool oDrawTween = false;  // PC-98 physics, drawing only: on a belt or over a lift's edge her picture goes evenly from oDrawX0 to oDrawX1
    float oDrawX0 = 0.0f, oDrawX1 = 0.0f, oOffY0 = 0.0f;
    int oBeltWas = 0;         // the belt's step of the last tick, for that drawing
    int oOffPlat = -1, oOffTicks = 0;   // EASY / NORMAL: the lift she has just stepped off, it does not take her back at once
    bool oMoveTested = false; // PC-98 physics: origPhysicsTick tested this tick's step, the frame code only plays it
    bool oBeltOdd = false;    // PC-98 physics: 2A30, belts push every other tick
    bool oWhipLast = false;   // whip already running when the previous tick ended
    bool oAirFlag = false;    // PC-98 physics: 29F6 as it stood at the end of the previous tick
    bool oTickRight0 = true;  // PC-98 physics: the side she faced at the start of the last tick
    float oTickX0 = 0.0f;     // PC-98 physics: x at the start of the last tick (STORY zone test, JO 0x3C2B)
    float oTickY0 = 0.0f;     // ... and y (2A15 / 2A17 are refreshed after ENEMYn: aims see the pre-move spot)
    bool oJumpWant = false, oWhipLock = false;   // PC-98: jump key held since a press that could not jump yet; 25FB = FF
    int oFall0 = 0;                              // PC-98: 2A11 at the start of the tick
    int oPadStep = 0; bool oEdgeLand = false;             // PC-98: the pad's own step of this tick (-1 / 0 / 1), before momentum and belts
    int oScrollY = -1, oLastRow = 0; int oScrollX = -1, oLastCol = 0, oScrPrev = 0, oScrDir = 0, oScrHold = 0;   // PC-98 physics: JO's horizontal scroll 29F7 (columns), tracked for 0x2E28
    int oWhipCnt = 0;         // PC-98 physics: JO 25FB, 1..7 one per logic tick (0x2AEC), 0 = no whip
    bool oWhipFresh = false, oWhipFace = true, oWhipCrouch = false;   // ... written again last tick, and how she stood then
    float oWhipX = 0.0f, oWhipY = 0.0f;
    int oWhipSlot = 0, oWhipSlotNew = 0;          // 25FB as written into attack slot 0 by the last drawn tick (JO 0x221D / 0x24CE)
    int oWhipHist[2] = {0, 0};// 25FB one and two ticks ago (the attack slot reaches the objects 2 ticks late)         // 25FE: ticks of pushing against a step (climb at every 8th); side
    bool oSkid = false, oSkidSnd = false, oSkidSlow = false, oJumped = false, oRunTick = false, oWasWhip = false, oWasHurt = false;
    float jumpBufferTimer = 0.0f;
    float backdashTimer = 0.0f;   // SotN L(Z) Backdash!
    float backdashCooldown = 0.0f;
    float afterimageTimer = 0.0f;
    bool trailAir = false;   // she runs, or jumped out of the run: the trail
    float hurtTimer = 0.0f;
    float invulnTimer = 0.0f;
    float subCooldown = 0.0f;
    float ringBossInv = 0.0f;   // the star ring: a boss struck by it is safe for 5 ticks (+0x17), like every object
    bool dying = false;
    float deathTimer = 0.0f;
    float victoryTimer = 0.0f;

    // JO.EXE Whip-Hook Ring Pendulum Physics (0x2994 / 0x2a1b / 0x38fc / API 0x19 -> 0x517f)
    bool swinging = false;
    float swingPivotX = 0.0f;
    float swingPivotY = 0.0f;
    float swingLen = 64.0f;
    float swingAngle = 3.14159265f; // PI = straight down (0x80 in JO.EXE)
    float swingAngVel = 0.0f;
    float swingHoldTimer = 0.0f;
    float swingCooldown = 0.0f;
    // JO 2A34 hanging, 2608 attack held on the ring, 2A35 radius, 2A37 angle byte, 2A3C angular speed, 2A3E counter
    bool swingHeld = false;
    int swingR = 0, swingAng = 0x80, swingVel = 0, swingCnt = 0;
    float swingLean = 0.0f;              // console: degrees she is turned round the hand on the rope (follows the rope, fades after the leap)
    int swingFly = 0;                    // console: -1 / 1 while she flies on after letting go of a ring
    float swingGrace = 0.0f;             // console: seconds a tapped attack still holds the ring
    float whipLinger = 0.0f;             // console: the lash just ended in the air with the button held, a ring still takes it
    float swingAcc = 0.0f, swingPrevX = 0.0f, swingPrevY = 0.0f, swingCurX = 0.0f, swingCurY = 0.0f;

    // JO 2604: shield, 200 ticks (14.2 s). Every tick 0x247D shifts the history 260D..263C by one 6-byte entry
    // (x, y, cel) and steps 2606 = 0..4; 0x23F8 draws up to 4 afterimages 7/5/3/1 ticks old.
    float shieldTimer = 0.0f;
    float shieldTickAcc = 0.0f;
    float shieldLen = 200.0f / 14.1f;        // full length of the current shield (scales with difficulty)
    int shieldPhase = 0;                       // JO 2606
    struct ShieldGhost { float x = 0.0f, y = 0.0f; int frame = -1, cape = -1; } shieldHist[8];   // cape: Ultra-HiRez, the cel of the cape at that moment

    // Owl familiar (JO.EXE 0x3f85 full Homing AI!)
    float owlX = 80.0f;
    float owlY = 280.0f;
    int owlState = 0;       // 0=follow 32-step bob, 1=homing strike, 2=return arc
    int owlTargetIdx = -1;  // target index in enemies_ (-2 = boss)
    // JO's own numbers for her, one step per 14.1 Hz tick; owlX / owlY are drawn between two of them (y = bottom line)
    float owlPX = 0.0f, owlPY = 0.0f, owlTX = 0.0f, owlTY = 0.0f, owlAcc = 0.0f;
    float owlHist[8][2] = {};  // DS:260D: where Rusty stood on the last eight ticks
    int owlN = 0;               // +0x0A
    uint8_t owlDir = 0x40;      // +0x01, 0 = up, 0x40 = right
    float owlCalm = 0.0f;       // 1 = hovers over a standing Rusty (console controls)
    bool owlTurnBack = false;   // +0x1C
    void owlAt(float ox, float oy) { owlX = owlPX = owlTX = ox; owlY = owlPY = owlTY = oy; owlState = 0; owlN = 0; for (auto& h : owlHist) { h[0] = x; h[1] = y; } }
    void owlShift(float d) { owlX += d; owlPX += d; owlTX += d; for (auto& h : owlHist) h[0] += d; }
};

enum class EnemyType {
    WERECAT,
    WOLF_KNIGHT,
    TURRET
};

struct Enemy {
    EnemyType type = EnemyType::WERECAT;
    int archetype = 0; // 0=Walker, 1=Leaper, 2=Knight, 3=Turret, 4=Flyer, 5=Harpy, 6=Beholder, 7=Charger, 8=Golem, 9=Crawler
    float x = 0.0f, y = 0.0f;
    float vx = 0.0f, vy = 0.0f;
    float homeX = 0.0f, homeY = 0.0f;
    float inv = 0.0f;           // JO 0x4B8B: +0x17 = 5, no further hit of any weapon for five ticks
    void struck() { inv = 4.95f / 14.1f; flashTimer = 0.16f; }
    int hp = 3;
    int maxHp = 3;
    int score = 300;
    float speed = 80.0f;
    int frameStart = 0;
    int frameCount = 4;
    int tid = 0x3f;         // Raw PC-98 ENEMY*.COM Type ID
    int bank = 3;           // 3 = PAGE3_nL/R (directional), 5 = PAGE3_nM (Bank 5 non-directional!)
    uint8_t dropByte = 0xFF;// Raw PC-98 Actor[+0x0F] drop_b (0xFF=none, 0xFE/FD=RNG, 0x00..1C=exact item!)
    int aiState = 0;
    bool facingRight = false;
    bool alive = true;
    float animTimer = 0.0f;
    float aiTimer = 0.0f;
    float turnTimer = 0.0f;
    float flashTimer = 0.0f;
    bool leaping = false;
    int whipSerialHit = -1;
    float animBorn = -1.0f;   // globalTime_ when first on screen (original spawns on scroll): start of its anim script
    // ---- Original ENEMYn behaviour, ported state by state (updateOrigEnemy; 14.1 Hz ticks, drawn interpolated) ----
    bool orig = false;        // driven by updateOrigEnemy instead of a port archetype
    bool oActive = false;     // spawned (ENEMYn 0x175: enters the spawn window); off = waiting at its spawn point
    bool respawnBit = false;  // spawn-list type bit 0x80 (ENEMYn 0x282): 81DD = 0xC8 -> back 200 ticks after the kill
    uint8_t spawnTid = 0;     // the type as spawned (the dying object turns into an explosion)
    int respawnT = 0;         // 81DD countdown while the kill flag is set (JO 0x4A8F, one per tick)
    int respawnDelay = 0xC8;  // 81DD set at spawn: 0xC8, or 0x14 from the map-entry pass (ENEMYn 0x161)
    float respawnAcc = 0.0f;
    bool oSpent = false;      // +0x3E = FFFF: let go of its spawn entry (80DD stays 1), it never comes again
    bool oPost = false, oFilled = false;   // console physics: its post is in the window of 0x1A0; it was placed there since
    bool oKilled = false;     // kill flag 80DD set: the spawn entry no longer respawns (port: for the rest of the map)
    int oFx = 0;              // 0 = enemy, 1 = explosion (0x12..0x15), 2 = fragment 0x43
    bool oDying = false;      // death handler ran; no more hits
    bool awake = false;         // a dragon of the water: she has been noticed and warned
    int ost = 0, osub = 0xFF; // +0x11 state, +0x1A sub-animation
    int ot = 0;               // +0x20 ticks in state (incremented before the handler)
    int oanim = 0;            // ticks since the sub-animation started (JO 0x4CA5 index source)
    int obh = 0x40;           // spawn byte bh -> +0x0A
    int ang = 0x40;           // +0x0A direction / angle (0x40 right, 0xC0 left, 0 up)
    int fall = 0;             // +0x15 fall speed / bob speed
    int save44 = 0;           // +0x44
    int o40 = 0;              // +0x40 (ENEMY3 bat: turn step while circling)
    int o13 = 0;              // +0x13 walking speed (some attacks change it)
    int oid = 0, ownerId = 0; // object identity; +0x44 owner of a weapon object (ENEMY3 0x43)
    int8_t oSlot = -1;        // PC-98 physics: its place 0..23 in JO's object table
    bool oGone = false;       // left the window: JO 0x49A7 has freed the place before the handlers of this pass run
    bool oTickNow = false;    // made by ENEMYn 0x3D0 in a slot after its owner: moves in the same pass
    int oGrav = -1, oColl = -1, odirf = -1;   // runtime +4 / +5 / +0x18 when a behaviour changes them (-1 = definition)
    int oLatch = 0;           // ENEMY5 0x45 has latched onto Rusty
    bool hitOn = false, touchOn = false, onGround = false, hitWall = false;
    int hbDx = 0, hbDy = 0, hbHw = -1, hbH = -1;
    int8_t oLayer = -1;       // behaviour-set draw layer +1 (ENEMY8 barriers alternate 4 / 5), -1 = def   // +0x1B / +0x1C offset, +0x26 / +0x28 overrides
    float spawnX = 0.0f, spawnY = 0.0f, tAcc = 0.0f, prevX = 0.0f, prevY = 0.0f;
    float drawnT = -1.0f; int seenLog = -1;   // test RUSTY_UNSEEN: when it was last drawn, what has been reported
    SDL_Rect seen[4]{}; int seenN = 0;   // the parts as drawn last, from (x, y) on: what the drawn lash may touch
    float lagX = 0.0f, lagP = 0.0f;   // a belt moves it one column every other tick: drawn half a column a tick (now, a tick ago)
};

struct Boss1 {
    bool active = false;
    bool defeated = false;
    bool phase2 = false;
    int bossId = 1; // 1..12 real PC-98 bosses!
    int aiState = 0;
    float x = 12440.0f;
    float y = 96.0f;
    float vx = 0.0f, vy = 0.0f;
    int hp = 32;
    int maxHp = 32;
    float timer = 0.0f;
    float stateTimer = 0.0f;
    float attackTimer = 1.6f;
    float inv = 0.0f;         // seconds without a further hit (+0x17 = 5 ticks)
    float wingTimer = 0.0f;
    float flashTimer = 0.0f;
    float deathTimer = 0.0f;
    bool deathVoicePlayed = false;
    bool shielded = false;     // not hittable (e.g. Boss 7 flower closed)
    bool boss7Fired = false;
    int boss7Tick = 0;
    int mouthOpen = 0;
    bool facingRight = false;
    // PS1/SNES affine depth scale & bank tilt!
    float scale = 1.0f;
    float tiltDeg = 0.0f;
    // Phase 3B: Boss 6 10-Segment Serpent Trail, Boss 7 5-Head Mutex, & LASTBOSS Walkable Demon Claws (0x30/0x31)!
    static constexpr int SERPENT_TRAIL = 64;
    float trailX[SERPENT_TRAIL] = {};
    float trailY[SERPENT_TRAIL] = {};
    int trailHead = 0;
    bool trailInit = false;
    int activeHeadIdx = 0;
    float clawLX = 0.0f, clawLY = 0.0f, clawLPrevY = 0.0f;
    float clawRX = 0.0f, clawRY = 0.0f, clawRPrevY = 0.0f;
    bool clawLSolid = false, clawRSolid = false;
    // Exact ENEMY1_decomp.c (FUN_0000_3f7d..4288) Boss 1 Wyvern + Head + Rider state:
    int wyvernPhase = 1;          // 1=descent (3fb5), 2=ascent (3fe4), 3=arc sweep (4005)
    float wyvernDirByte = 189.0f; // 0xbd initial arc angle (0..255 PC-98 byte angle)
    float headCycleTimer = 0.0f;  // 0..400 PC-98 frames @ 20 FPS (FUN_0000_40a4 [SI+0x44])
    int headBurstIdx = 0;         // 0..4 -> tid 0x33..0x37 (FUN_0000_4125 [SI+0x41])
    int headTick40 = 0;           // FUN_0000_4125 [SI+0x40] every-2nd-tick divider
    float headBurstAcc = 0.0f;    // 20 Hz tick accumulator for the head state machine
    float riderTimer = 0.0f;      // FUN_0000_4068 spear throw cadence
    // ENEMY5 (0x4125..0x4333) Boss 5 Arachne: spider body 0x2F + rider 0x31
    int boss5TargetIdx = 0;
    // ENEMY2 0x2F (behaviour 25, 0x3B9E / 0x3BC4 / 0x3C08), the round 2 vampiress; 14.1 Hz ticks
    int b2St = 0, b2T = 0, b2Fall = 0, b2Anim = 0;
    bool b2Grav = false, b2Init = false;
    int b2Arena = 0;   // STORY2 0xB11 / 0xB75: ticks since the trigger (the gate, then the candelabra)
    float b2Acc = 0.0f, b2Y0 = 0.0f, b2Y1 = 0.0f, b2X = 0.0f;
    // ENEMY7 0x2F x5 (behaviour 25: 0x367C / 0x36AD) and their seeds 0x30 (behaviour 26: 0x3792), round 7
    struct Flower { float x = 0, y = 0; int st = 0, t = 0, tick = 0, hp = 7, inv = 0; bool alive = false, hitOn = false; };
    struct Seed { float x = 0, y = 0, px = 0, py = 0; int idx = 0; bool alive = false; };
    Flower fl[5];
    std::vector<Seed> seeds;
    bool flOpen = false, flInit = false;      // cs:0x36AC: one flower opens at a time
    float flAcc = 0.0f;       // [SI+0x40] pair index 0..7 into the 0x4347 X-bounds table
    // ENEMY3 0x2F (behaviour 20: 0x3927 / 0x395E / 0x39F6 / 0x3A55 / 0x3AAA), round 3; shots 0x30, throwers 0x31
    struct B3Obj { float x = 0, y = 0, px = 0, py = 0; int tid = 0x30, ang = 0, t = 0, inv = 0, hp = 1, fall = 0, st = 0, hw = 1, h = 15;
                   float hx[4] = {}, hy[4] = {}; int ha[4] = {};   // round 6: position / angle history (+0x4C.., +0x5C..)
                   bool alive = false, wall = false, ground = false; };   // also the round 4 objects 0x30..0x34
    std::vector<B3Obj> b3Objs;
    // ENEMY10 last boss (map 20): claws 0x31 (left) / 0x30 (right), behaviour 0x15 (0x3BD0 / 0x3C7D / 0x3D59);
    // the core 0x32 (behaviour 0x19, 0x3DE2) is boss_.x / y; its shots 0x38 / 0x39 go to lbShots
    struct LbClaw { float x = 0, y = 0, px = 0, py = 0; int tid = 0x30, st = 0, sub = 0, t = 0, at = 0, offX = 0, offY = 0,
                    saved = 0, fall = 0, land = 0; bool grav = false, ride = false, touch = false; };
    LbClaw lbClaw[2];
    std::vector<B3Obj> lbShots;
    bool lbInit = false;
    // ENEMY10 0x2F Marquis (map 19): +0x40 position index, +0x48 kept x, +9 touch
    int mqIdx = 0, mqStop = -1, mqRound = 0; float mqSaveX = 0.0f; bool mqTouch = false, mqInit = false;
    int lbT = 0, lbMode = 0, lbLastHp = 0, lbLastT = 0;
    float lbAcc = 0.0f;
    B3Obj b6Head;                       // round 6 head history; boss_.b3St = table index +0x40, b3T = +0x44
    int b6Ang = 0, b6Off = 0;           // +0x0A, +0x46 (ticks spent outside columns 0..0x9F)
    int b8LastHp = 0, b8BodyT = 0;      // round 8: head +0x40, body 0x30 tick
    float b8VX = 0, b8VY = 0;           // head +0x44 / +0x46 (s2 recoil)
    float b8Lx[8] = {}, b8Ly[8] = {}, b8PLx[8] = {}, b8PLy[8] = {};   // the eight neck links 0x31
    int b3St = 0, b3Sub = 0, b3T = 0, b3Fall = 0, b3Inv = 0, b3LastHp = 0;
    bool b3Init = false, b3Grav = false, b3Hit = false, b3Landed = false, b3Wall = false, b3Ground = false;
    float b3Acc = 0.0f, b3BaseX = 0, b3BaseY = 0, b3PX = 0, b3PY = 0;
    int boss5Pose = 0;            // walk-cycle pose 0..10 (anim 0x2CF7)
    float b5Rel = 0.0f, b5Prev = 0.0f, b5Acc = 0.0f;   // boss 5: column against the scroll (this / last tick)
    int b5T = 0, b5PoseT = 0, b5RiderT = 0, b5Rider = 0, b5Draws = 0;
    BossExtras ex;                // West: the attacks besides those of 1993 (boss_extras.h)
};

struct Projectile {
    bool fromPlayer = false;
    int kind = 0;  // Player: 1=Fire, 2=Cross, 3=StarRing; Enemy: 10=Orb, 11=Arrow, 12=Bolt, 19=WyvernBeamColumn, 13/14=Rock, 15=GroundBoltImpact, 16=BG5_3Geyser, 17=BG5_3LavaBall, 18=Boss5Shot
    float x = 0.0f, y = 0.0f;
    float vx = 0.0f, vy = 0.0f;
    float life = 2.0f;
    float age = 0.0f;
    float orbitAngle = 0.0f;   // JO.EXE 0x3f22 Star Ring polar angle (rad)
    float orbitRadius = 16.0f; // JO.EXE 0x3f22 Star Ring expanding radius (px)
    int subParam = 0;          // ENEMY1 0x33..0x37 slot (0..4) / ENEMY5 0x30 turn mode (0/1/2)
    float targetY = 0.0f;      // ENEMY1 0x38 ground impact Y (camY + 0xb0)
    int dir = 1;               // facing sign for mirrored composite projectiles (ENEMY1 0x33..0x37 beam)
    bool alive = true;
    bool burning = false;
    bool homeward = false, spent = false;      // the cross: on its way back; it has struck a boss already
    bool rang = false;                         // it has hurt something or rung on what cannot be hurt: no (second) WHIP_BLOCK
    float wake[9][2] = {}; int wakeN = 0;      // where it was in the last steps
};

struct Candle {
    float x = 0.0f, y = 0.0f;
    bool intact = true;
    bool taken = false;       // its item was picked up
    int dropKind = 0;
    int hp = 5, whipSerialHit = -1;   // PC-98 physics: ENEMYn type 0x19
    bool placed = false;              // its spawn entry holds an object slot (PC-98 physics)
    int8_t oSlot = -1;        // PC-98 physics: its place 0..23 in JO's object table
    bool list2 = false;               // the original keeps it in the second spawn list (tools/re/candle_lists.py)
    int trigger = 128;                // option statues: what calls it up, 0 / 64 / 128 / 192 (tools/re/candle_triggers.py)
    bool up = false;                  // the statue has come out of the ground
    float rise = 0.0f, crumble = -1.0f;   // seconds since then; since it was broken (-1: whole)
};

struct Pickup {
    int8_t oSlot = -1;        // PC-98 physics: its place 0..23 in JO's object table
    float x = 0.0f, y = 0.0f;
    float vy = 0.0f;
    int fall = 0, age = 0;    // +0x15 and +0x20 of the original's object, in ticks
    float acc = 0.0f, step = 0.0f;       // time into the tick; how far the last tick moved it
    float lift = 0.0f, liftX = 0.0f;     // how far the drawing is behind the tick (lines, pixels)
    int src = -1;                        // the candle it came out of
    float unseen = 0.0f;                 // ticks it spent behind a wall
    int ride = -1; float rideT = 0.0f;   // the platform under it
    float bob = 0.0f, phase = 0.0f;      // floating: grows once it lies still
    bool ground = false, leap = false, blink = false;
    // 0 = small orb (+1 PC-98, +2, +3), 1 = money bag (10 units), 2 = heart (vitality), 3 = shield, 4 = star ring, 5 = hourglass,
    // 6..9 = keys, 10 = 1UP, 11 = feather (the owl; whip level on EASY / NORMAL), 12 = big orb (+10), 13 = compass (+100 time),
    // 14 = snail (+50 orbs), 15 = duck (500 units), 16 = fish (full time); the port's own, EASY / NORMAL only: 20 = cross,
    // 21 = holy water (17..19 are the random bytes of the candle lists)
    int kind = 0;
    float life = 12.0f;
    bool alive = true;
    bool hover = false;      // hangs in the air (map 8)
    float shown = 0.0f, squash = 9.0f;   // picture only: seconds since it came out, since it last hit the ground
    bool persistent = false; // Keys & Relics placed on stage never despawn!
};

struct Particle {
    float x = 0.0f, y = 0.0f;
    float vx = 0.0f, vy = 0.0f;
    float age = 0.0f;
    float life = 0.35f;
    float scale = 1.0f;
    float angle = 0.0f;
    float vAngle = 0.0f;
    int kind = 0;  // 0=Smoke(PAGE2), 1=PS1 Additive Spark, 2=Flame, 3=Affine Shockwave Ring, 8=water drop,
                   // 4=soft dust cloud, 5=tile debris chunk (real tile pixels), 6=boss sprite shard, 7=big flame,
                   // 9=coloured splatter drop (cr/cg/cb); kind 6 sub: 0 falls, 1 ash rising, 2 organic, 3 magic swirl, 4 clattering piece, 5 quick burst, 6 feathers (in their own colours)
    int tile = -1, sub = 0;   // kind 5: tile id and 8x8 sub-cell (0..7) of that tile
    uint8_t cr = 255, cg = 255, cb = 255;
    int fx = 0, fy = 0, fw = 0, fh = 0;   // kind 6: source rect of a sprite shard
    SDL_Texture* raw = nullptr;           // kind 6: a sheet that is no SpriteBank
    bool flip = false, ride = false;      // mirrored; carried along with the mine cart's view (map 8)
    float ox = 0.0f, oy = 0.0f;           // kind 10 (whole cel, sub = the way it goes): its corner from the pivot x, y
    const SpriteBank* bank = nullptr;     // kind 6: sheet of the shard (nullptr = boss1)
};

class Game {
public:
    void openSceneForTest(int n) { static const char* k[10] = { "camp1", "camp2", "camp3", "camp4", "road2", "road4", "road6", "road8", "road9", "after" }; if (n == 10) for (int i = 1; i <= 10; ++i) journalLog_[game_][i] = { 201.0f + 47 * i, 23 + i * 7, i % 4, 4 + i, 3100 * i, true, true }; openScene(k[(n - 1) % 10], 3); }
    void openJournalForTest(int entry, bool fresh) { for (int i = 1; i <= 10; ++i) journalLog_[game_][i] = { 201.0f + 47 * i, 23 + i * 7, i % 4, 4 + i, 3100 * i, true, true }; jRound_ = entry; openJournal(entry, fresh, GameState::TITLE); }
    void startWorldMapRoundForTest(int round) { static const int kFirst[11] = {1,1,3,4,5,6,9,11,12,15,18}; startWorldMapForStage(kFirst[round < 1 ? 1 : (round > 10 ? 10 : round)]); }
    bool init(SDL_Renderer* renderer, const std::string& assetDir, const std::string& cdAudioDir, bool headless = false);
    void shutdown();

    void handleEvent(const SDL_Event& e);
    void touchEnable(bool on) { touch_.on = on; if (on) { padInput_ = true; touch_.load(touch_.file); } }
    bool mapTap(float wx, float wy);
    void touchFinger(int type, int64_t id, float x, float y) { touch_.finger(type, id, x, y); }   // 0 down, 1 move, 2 up; window pixels
    void touchPump(float dt);                 // once a frame: what the fingers did becomes pad input
    void touchEditForTest() { touch_.startEdit(); }
    void update(float dt);
    void render();
    // displays above 60 Hz: the picture stands `a` (0..1) of the way between the last two 60 Hz steps (drawing only)
    void setTween(float a) { tween_ = a; }
    void tweenLogForTest(float a);
    // F10 overlay: measured by the main loop twice a second
    struct FrameStats { float fps = 0, frameMs = 0, worstMs = 0, workMs = 0, cpuPct = 0, ramMb = 0; };
    void setFrameStats(const FrameStats& s) { stats_ = s; }
    void ringScanForTest(bool oldRule);
    void mapStateForTest(int frame) const;   // test: how many map tiles differ from the file, gate / collapse flags

    bool shouldQuit() const { return quit_; }
    void changeGame(const std::string& id) { swapTo_ = id; swap_ = quit_ = true; }
    const std::string* otherGame() const { return swap_ ? &swapTo_ : nullptr; }   // chosen in the menu: main.cpp starts the program again with it

    // Automated visual verification helpers
    void killAllForTest();
    void setEdition(bool western) { westernMode_ = western; syncUltraHiRezAssets(); if (state_ == GameState::TITLE) syncMusic(); }
    void setLang(Lang l) { lang_ = l; }
    void setAspectMode(AspectMode m);
    void nextAspect();
    SDL_Texture* frameTex() const;
    void getLogicalSize(int& w, int& h) const;
    void setOpeningSlideForTest(int idx);
    void setIntroPageForTest(int idx);
    void setOutroPageForTest(int idx);
    void startEndingForTest();
    void setCutscenePageForTest(int p) { cutscenePage_ = p; introCharTimer_ = 1000.0f; }
    void setStateForTest(GameState s);
    bool startShow(const std::string& name);      // "OP" or "ED" of another game (guest_show_play.h); false: it has none
    void chooseHeroine();                 // another game: its new game begins here (heroine_play.h)
    GameState stateForTest() const { return state_; }
    void loadStageForTest(int stageNum) { loadStage(stageNum, false); state_ = GameState::PLAYING; }
    void setDisplayModeForTest(int m) { displayMode_ = m == 2 ? 2 : 3; syncUltraHiRezAssets(); }
    int currentStageForTest() const { return currentStage_; }
    bool visualAutoForTest() const { return visualAuto_; }
    void warpToBossForTest();
    void warpToStage5BossForTest();
    void warpToMapBossForTest(int map);
    void debugDumpForTest() const {
        std::fprintf(stderr, "[dbg] player %.0f,%.0f cam %.0f,%.0f boss act=%d id=%d pos %.0f,%.0f hp=%d view %d php=%d\n",
            player_.x, player_.y, camX_, camY_, (int)boss_.active, boss_.bossId, boss_.x, boss_.y, boss_.hp, curViewW(), player_.hp);
        std::fprintf(stderr, "[dbg] wyv phase=%d t=%d st=%d dir=%d pos %.0f,%.0f scroll %.0f,%.0f head %.0f,%.0f pose=%d bits=%d orb %.0f,%.0f clr=%d girl=%d,%.0f\n",
            wf_.phase, wf_.t, wf_.st, wf_.dir, wf_.x, wf_.y, wf_.sx, wf_.sy, wf_.hx, wf_.hy, wf_.pose, (int)wf_.bits.size(),
            wf_.ox, wf_.oy, wf_.clrC, wf_.girlF, wf_.girlY);
        for (const auto& st : traps_) if (st.kind == 7 || st.kind == 0 || st.kind == 1 || st.kind == 10)
            std::fprintf(stderr, "[dbg] phase %.0f,%.0f sp=%d t=%d fr=%d solid=%d gone=%d ty=%.0f\n", st.x, st.y, (int)st.spawned, st.ptick, st.pframe, (int)st.triggered, (int)st.gone, st.ty1);
        for (const auto& e : enemies_) if (e.orig && e.oActive && e.alive)
            std::fprintf(stderr, "[dbg] oe %02X x=%.0f y=%.0f st=%d sub=%d t=%d ang=%02X hp=%d gnd=%d fx=%d\n", e.tid, e.x, e.y, e.ost, e.osub, e.ot, e.ang, e.hp, (int)e.onGround, e.oFx);
        for (const auto& p : platforms_) if (p.kind >= 2)
            std::fprintf(stderr, "[dbg] plat k=%d tid=%02X %.0f,%.0f act=%d ang=%02X\n", p.kind, p.tid, p.x, p.y, (int)p.active, p.ang);
    }
    void startStaffForTest(float at) { startCutscene("ending_staff.tsv", TrackId::ENDING2, 1, false, true); staffPos_ = at; }
    void startVisualForTest(int scene) { if (const char* w = std::getenv("RUSTY_WEST")) setEdition(std::atoi(w) != 0); if (const char* l = std::getenv("RUSTY_LANG")) setLang((Lang)(std::atoi(l) % 3)); startVisual(scene, visualTrack(scene), 1); if (std::getenv("RUSTY_VDUMP")) visual_.dumpGroupsForTest(); if (std::getenv("RUSTY_VAUTO")) visual_.setAuto(true); }   // test: --shot-stage -50 - scene
    bool talkingForTest() const { return wf_.phase == 7; }   // test: RUSTY_AUTOTALK
    bool pausedForTest() const { return state_ == GameState::PAUSED; }
    void traceForTest(int frame) const {   // test: RUSTY_TRACE_EVERY = N frames
        std::fprintf(stderr, "[trace] f=%d st=%d p=%.1f,%.1f vy=%.0f gnd=%d hp=%d dying=%d cam=%.1f,%.1f m7=%d rocks=%u\n", frame, (int)state_,
            player_.x, player_.y, player_.vy, (int)player_.onGround, player_.hp, (int)player_.dying, camX_, camY_, m7Scroll_, (unsigned)m7Rocks_.size());
        for (const auto& k : m6Rocks_) std::fprintf(stderr, "   m6 %.0f,%.0f f=%d s=%d a=%d\n", k.x, k.y, k.fall, k.spd, k.ang);
    }
    void startVictoryForTest();
    void touchOrbForTest() { if (wf_.phase == 3 && wf_.orbT >= 40) { wf_.ox = player_.x; wf_.oy = wf_.opy = player_.y - 4.0f; wf_.orbFollow = false; } }
    void campaignForTest(int frame);
    void monkeyWarpForTest(uint32_t pick);
    void standForTest(int frame, uint32_t seed);   // RUSTY_STAND: she only stands, in one place after another: does she tremble?       // test: RUSTY_MONKEY, on some floor of the map
    bool placedForTest() const { return std::isfinite(player_.x) && std::isfinite(player_.y) && std::isfinite(camX_) && std::isfinite(player_.vx) && std::isfinite(player_.vy) && std::abs(player_.x) < 1e6f && std::abs(player_.y) < 1e6f; }
    std::string screenForTest() const {   // test: RUSTY_SCREENS, what the keys have done
        const int page = state_ == GameState::INTRO ? introPage_ : state_ == GameState::OPENING ? openingSlide_ : state_ == GameState::OUTRO_VS2 ? outroPage_ : state_ == GameState::CUTSCENE ? cutscenePage_
                       : state_ == GameState::GAME_OVER ? overSel_ : state_ == GameState::SCENE ? scStep_ : 0;
        return std::to_string((int)state_) + " menu " + std::to_string(menu_.size()) + " row " + std::to_string(menu_.empty() ? -1 : menu_.back().cursor) + " page " + std::to_string(page) + " rebind " + std::to_string(rebindAct_);
    }
    bool visualForTest() const { return state_ == GameState::VISUAL; }
    bool playingForTest() const { return state_ == GameState::PLAYING; }
    void bossRushForTest(int weapon, int frame);
    void boss7BotForTest(int frame);
    void loadSlotForTest() { loadGameFromSlot(0); int shut = 0; for (const auto& d : doors_) shut += !d.unlocked; std::printf("[load] map %d at %.0f,%.0f doors shut %d of %d, keys %d\n", currentStage_, player_.x, player_.y, shut, (int)doors_.size(), player_.keys); }
    void switchTonesForTest();
    void saveLoadForTest();
    void roundSaveForTest();   // test: one key taken, one door opened, saved, read back from the file and loaded
    void menuLoadForTest(int what) { if (what) restartStage(); else loadLastCheckpoint(); }   // the two rows of the pause menu
    void reloadAfterDeathForTest() { reloadAfterDeath(); }   // test: life loss -> respawn
    void restoreItems(bool lying);
    bool hurtBoss(int dmg);
    void itemFellOut(int kind, int src);
    bool fullSave_ = false;        // a save that knows doors and keys is being loaded
    int loadedStage_ = 0;          // the map that is in memory (currentStage_ runs ahead between two maps)
    void killBossForTest() { if (wyvernOn()) wf_.hp = 0; else if (boss_.active && !boss_.defeated) { boss_.hp = 0; for (auto& f : boss_.fl) { if (f.alive) flowerPetals(f); f.hp = 0; f.alive = false; } } }
    void dropOnPlatformForTest();
    void beltKeyForTest();   // test: an item above the nearest moving platform (kind 2) and a trace
    void killOrigEnemiesForTest() {   // test: every active original enemy (not effects) dies as if whipped
        std::vector<size_t> ids;
        for (size_t i = 0; i < enemies_.size(); ++i)
            if (enemies_[i].alive && enemies_[i].orig && enemies_[i].oActive && !enemies_[i].oFx && !enemies_[i].oDying) ids.push_back(i);
        for (size_t i : ids) { enemies_[i].hp = 0; origKilled(enemies_[i]); }
    }
    void setRespawnForTest(bool on) { respawnEnemies_ = on; }
    void soundTestForTest(int track, int mode) { state_ = GameState::SOUND_TEST; soundTestCursor_ = track - 1; audio_.setMusicMode(mode); audio_.playTrack(AudioEngine::albumTrack(track - 1)); }
    void audioModeForTest(int m) { audio_.setMusicMode(m); if (m == 2) audio_.setSfxMode(2); syncMusic(); audio_.playTrack(TrackId::BOSS1); }
    void sfxBurstForTest() {   // test: what a collapsing hall with a boss dying in it asks for in one frame
        for (SfxId s : { SfxId::COLLAPSE, SfxId::CRUMBLE, SfxId::COLLAPSE_CRUMBLE, SfxId::SSG_12, SfxId::SSG_25, SfxId::SSG_17, SfxId::EXPLODE_SMALL,
                         SfxId::EXPLODE, SfxId::EXPLODE_CHAIN, SfxId::BREAK, SfxId::LIGHTNING, SfxId::BOSS_DEATH, SfxId::SSG_1B, SfxId::WHIP, SfxId::HIT, SfxId::PICKUP })
            audio_.playSfx(s);
    }
    void audioPumpForTest(int frames) { audio_.pumpForTest(frames); }
    void flowDumpForTest() const {
        std::printf("[flow] px=%.0f boss=%d/%d fade=%d/%d state=%d map=%d nextMap=%d cutNext=%d cutMusic=%d scene0=%s track=%d\n", player_.x, (int)boss_.active, (int)boss_.defeated, submapFade_.phase, (int)submapFade_.white, (int)state_, currentStage_,
                    nextWorldMapStage_, cutsceneNextMap_, (int)cutsceneMusic_,
                    cutsceneScript_.empty() ? "-" : cutsceneScript_[0].bgKey.c_str(), (int)audio_.currentTrack());
        std::printf("[flow2] py=%.0f camX=%.0f camY=%.0f wf=%d sx=%.0f sy=%.0f girlY=%.0f\n", player_.y, camX_, camY_, wf_.phase, wf_.sx, wf_.sy, wf_.girlY);
    }
    void openNewGameMenuForTest(int preset, int cursor) { newGame_ = game_; menuOpenFor(GameState::TITLE); applyPreset(preset); menuPush(buildNewGameMenu()); menu_.back().cursor = cursor; }
    void openMenuPathForTest(const char* path);   // e.g. "3,1": confirm row 3, then row 1 (from the root page of the state)
    void setTestHoldForTest(int mask) { testHold_ = mask; }   // 1 left, 2 right, 4 up, 8 down, 16 run
    void jumpForTest() { actionJump(); }
    void dashForTest() { actionBackdash(); }
    void dieForTest() { player_.hp = 0; }
    float slowed(float dt) const;
    bool slowHold() const;
    void giveForTest(int kind);
    void continueForTest();
    void drawStatForTest(int n);
    void candleForTest(float x);
    void stateForTest(const char* tag) const;
    void hurtForTest(int hp, int clock) { player_.hp = hp; stageTimer_ = (float)clock; }
    void setTickModeForTest(bool on) { tickModeTest_ = on; }
    bool tickModeTest_ = false;
    // test (RUSTY_OBJLOG): one text block per logic tick for tools/re/diag/compare.py. Port units: x / y in map px.
    void objLogForTest(std::FILE* f, int tick) const {
        if (!f) return;
        if (hazardForTest_) std::fprintf(f, "S %d\n", tick);   // stood in spikes / lava: useless for a recording
        hazardForTest_ = false;
        const int fr = playerBodyFrame();
        int cel = fr < 39 ? fr : (fr < 78 ? fr - 39 : fr);   // JO 25F0: the run's +12 is added when drawing (0x22B8)
        if (player_.running && cel >= 12 && cel <= 19) cel -= 12;
        if (origPhysics_ && player_.oPushCel > 0 && fr < 78 && player_.whipTimer <= 0.0f && player_.hurtTimer <= 0.0f && player_.onGround) cel = 34;   // 25F0 = 0x22; 0x2301 picks the drawn cel
        std::fprintf(f, "T %d %.2f %.2f %d %d %d %d %d %.1f %.1f %.2f %d %.2f\n", tick, player_.x, player_.y, cel, player_.oPushN, player_.hp, (int)state_, player_.oMom, camX_, camY_, player_.invulnTimer * 14.1f, player_.oWhipSlot, player_.hurtTimer * 14.1f);
        std::fprintf(f, "N %d\n", origSlotsLog_);
        for (const auto& c : candles_) if (c.placed) std::fprintf(f, "C 19 %.0f %.0f %d\n", c.x / 8.0f, c.y + 22.0f, (int)c.oSlot);
        for (const auto& w : whipRings_) if (w.placed) std::fprintf(f, "C 0F %.0f %.0f %d\n", w.x / 8.0f, w.y, (int)w.oSlot);
        for (const auto& w : springs_) if (w.placed) std::fprintf(f, "C 20 %.0f %.0f %d\n", w.x / 8.0f, w.y, (int)w.oSlot);
        for (const auto& w : traps_) if (w.placed) std::fprintf(f, "C %d %.0f %.0f %d %d\n", 100 + w.kind, w.homeX / 8.0f, w.homeY, (int)w.oSlot, (int)w.triggered);
        for (const auto& w : traps_) if (w.placed && w.kind == 7) std::fprintf(f, "O %02X 0 255 0 %.2f %.2f 255 0 0 0 %d\n", w.param ? 0x27 : 0x26, w.homeX, w.homeY, (int)w.oSlot);
        for (const auto& w : pickups_) if (w.alive && !w.persistent) std::fprintf(f, "C 4 %.0f %.0f %d\n", w.x / 8.0f, w.y, (int)w.oSlot);
        for (const auto& e : enemies_)
            if (e.alive && e.orig && e.oActive)
                std::fprintf(f, "O %02X %d %d %d %.2f %.2f %d %d %d %d %d\n", e.tid, e.ost, e.osub, e.ot, e.x, e.y, e.hp, e.oanim, e.oFx, e.oid, (int)e.oSlot);
        for (const auto& p : platforms_)
            if (p.active && p.kind >= 2) std::fprintf(f, "O %02X 0 255 0 %.2f %.2f 255 0 0 0 %d\n", p.tid, p.tickX1, p.tickY1, (int)p.oSlot);
        for (const auto& c : crates_)
            if (c.alive && c.breakT < 0) std::fprintf(f, "O 0E 0 255 0 %.2f %.2f %d 0 0 0 %d\n", c.x, c.y, c.hp, (int)c.oSlot);
        if (currentStage_ == 7 && m7Init_) {   // the shaft's floor, boulders and stones live outside enemies_
            std::fprintf(f, "O 47 0 255 0 320.00 %d.00 255 0 3 0\n", m7PrevScroll_ + 192);
            for (const auto& k : m7Rocks_) if (k.alive) std::fprintf(f, "O %02X 0 255 %d %.2f %.2f 1 0 3 0 %d\n", k.frag ? 0x48 : 0x49, k.t, k.x, k.y, (int)k.oSlot);
        }
        if (currentStage_ == 8 && boss_.active) {   // boss 5 against the screen, in columns (cartboss.py)
            std::fprintf(f, "B %.3f %d %d %d %d %d\n", boss_.b5Rel, boss_.aiState, boss_.b5T, boss_.boss5Pose, boss_.b5RiderT, boss_.hp);
            for (const auto& p : projectiles_) if (p.alive && p.kind == 18) std::fprintf(f, "S %.3f %.2f\n", (p.x - camX_) / 8.0f, p.y);
        }
        if (bossTest_) bossLogForTest(f);
        for (size_t i = 0; i < platforms_.size(); ++i)
            if (platforms_[i].active) std::fprintf(f, "P %u %d %.2f %.2f\n", (unsigned)i, platforms_[i].kind, platforms_[i].tickX1, platforms_[i].tickY1);
    }
    void whipForTest() { actionWhip(); }
    void subForTest() { actionSubweapon(); }
    int testHold_ = 0;
    void setGodModeForTest(bool on) { godModeForTest_ = on; }
    void refillVitalityForTest() { if (!player_.dying && player_.hp > 0) player_.hp = player_.maxHp; }   // DIAG -DGOD: hits still count
    void setOrigCamForTest(bool on) { origCamForTest_ = on; if (on) pickups_.clear(); }   // without the port's own relics
    void seedJoRng(const char* hex32);   // JO 0xEC3 state: 32 hex digits (DIAG test), or nullptr = clock
    int joRand(int n);
    void joMapMove(float& x, float& y, float vx, float vy, int hw, int h, bool grav, bool ghost, bool& wall, bool& ground) const;
    bool joObjGone(float x, float y) const;
    int joPlayerCol() const; int joPlayerRow() const; int joAimPlayer(float x, float y) const;
    void startBossForTest(float x, float y, bool right, int ticks);
    void bossLogForTest(std::FILE* f) const;
    bool bossTest_ = false; int bossTestTicks_ = 0;
    int origAimAt(const Enemy& e) const;   // JO API B 0x1C: angle from the object to the player (0x52B6)
    void spawnFrame(float& sx, float& sy, float& vw, float& vh) const;
    int origTouchDmg(const Enemy& e) const;
    bool origTouches(const Enemy& e, const SDL_Rect& pbox) const;
    SDL_Rect joBox(float x, float y, int hw, int h) const;
    void dropMaryKey();
    bool joTouches(const SDL_Rect& pb, const SDL_Rect& r) const;
    void warpPlayerForTest(float x, float y) { player_.x = x; player_.y = y; camX_ = std::max(0.0f, x - curViewW() * 0.5f); }
    // JO's own numbers: scroll column / row, Rusty's place on the screen (tools/re/diag/mapdiff.sh)
    void joWarpForTest(int sx, int sy, int px, int py) {
        // JO's tick 0 places the entry enemies (ENEMYn 0xB2) and runs them once where the round starts, before the jump
        if (origCamForTest_ && origPhysics_) {
            if (currentStage_ == 1) player_.oScrollX = 0;   // round 1 starts at the left edge (DIAG g1)
            if (currentStage_ == 5) origPlatTick();
            wadeTick(); origCountSlots();
            for (auto& e : enemies_) if (e.orig) updateOrigEnemy(e, 0.0f);
        }
        player_.x = player_.oTickX0 = (px + sx) * 8.0f + 32.0f; player_.y = player_.oTickY0 = (float)(py + sy + 48);
        player_.oScrollX = sx; player_.oScrPrev = -1; player_.oScrHold = 1; player_.oScrollY = sy; camX_ = std::max(0.0f, sx * 8.0f - (curViewW() - 640) * 0.5f); camY_ = (float)sy; camSnap_ = true;
        origInitSpawn_ = platInitSpawn_ = false;   // the entry pass ran where the round starts
        bool bad = false;
        for (int dy = 2; dy < 48; dy += 6) for (int dx = -20; dx <= 20; dx += 8) bad = bad || isWorldSolid(player_.x + dx, player_.y - dy);
        std::printf("[jowarp] %s\n", bad ? "inside a wall" : "free");
    }
    void triggerFxShowcaseForTest();
    void setWhipLevelForTest(int lv) { player_.whipLevel = std::clamp(lv, 1, 3); }
    void setItemsForTest(int hearts, int sub, int owl, int keys) {   // RUSTY_ITEMS
        player_.hearts = hearts; player_.sub = (SubWeapon)sub; player_.unlockedSubs |= 1u << sub; player_.hasOwl = owl != 0;
        for (int k = 0; k < 4; ++k) { player_.keysByColor[k] = std::min(keys, 9); } player_.keys = 4 * std::min(keys, 9);   // test: every kind
    }
    void pickupForTest(int kind) { Pickup pk; pk.x = player_.x; pk.y = player_.y; pk.vy = 0.0f; pk.kind = kind; pickups_.push_back(pk); stageTimer_ = 50.0f; }   // RUSTY_PICK
    void itemsDumpForTest() const {
        std::printf("[items] map %d diff %d hearts %d sub %d subs %u owl %d keys %d/%d hp %d whip %d score %d time %.0f\n", currentStage_, difficulty_, player_.hearts,
            (int)player_.sub, player_.unlockedSubs, (int)player_.hasOwl, player_.keys, player_.keysByColor[0], player_.hp, player_.whipLevel, player_.score, stageTimer_);
    }

private:
    bool loadConvertedStage(const std::string& cfgPath);
    bool loadConvertedOpeningScript(const std::string& tsvPath);
    bool loadConvertedIntroScript(const std::string& tsvPath);
    bool loadConvertedOutroScript(const std::string& tsvPath);
    bool loadCutsceneScript(const std::string& tsvPath, std::vector<CutsceneLine>& out);
    void startCutscene(const std::string& tsvFile, TrackId music, int nextMapAfter, bool showMapAfter, bool isEnding = false);
    void startWorldMapForStage(int mapNum);
    void owlTick();
    bool owlBossPrey(float& x, float& y, SDL_Rect& box) const;
    void updateCapePhysics(float dt);
    void renderFlowingCape();
    void drawPortraitFrame(int x, int y, int w, int h);
    void applyAspectLogicalSize();
    const char* aspectName() const;
    int curViewW() const;
    bool groveView() const { return currentStage_ == 11 && camX_ + (float)(curViewW() - 640) >= 14700.0f; }   // the arena of boss 7
    bool oneScreenWideMap() const;
    int lastBossColumn(int col) const;
    int wideColumn(int col, int row) const;
    int pendLinks() const { return westernMode_ && !origPhysics_ && difficulty_ != 2 ? 8 : 6; }   // the chain of a scythe pendulum: six rings in 1993
    void renderEarth();
    float slabT_ = -1.0f;                     // seconds since a script let the wall down over a doorway (kSlabs), -1 none this time
    bool slabCell(int tx, int ty) const;      // inside a wall still on its way down
    void renderSlabs();
    struct GardenPlate { int col, src, w, row, h; };   // a gap of the garden's floor and the columns whose stones close it
    std::vector<GardenPlate> plates_;
    float plateT_ = -1.0f;                    // seconds since the flowers fell and the gaps began to close, -1 not yet
    void updateGardenPlates(float dt);
    void renderGardenPlates();
    void resetStage1();
    void loadStage(int stageNum, bool atBossCheckpoint = false);
    Guest guest_;                         // the enemies of another game, running their own programs (guest_play.h)
    float guestAcc_ = 0.0f;
    Guest::Blow guestBlow_{};
    void loadGuest();
    std::vector<Heroine> girls_;          // who can play in Rusty's place (heroine_play.h)
    float girlStill_ = 0.0f;
    const Heroine* girl() const;          // null: Rusty herself
    void loadGirl();
    bool crawls() const { return guest_.on; }            // maps made for walking crouched
    bool lowCeiling() const;
    bool secondJump();
    int girlTick() const; SDL_Rect girlBlow() const; int girlCel() const;
    void renderGirl();
    float magicT_ = -1.0f; int magicTick_ = -1;          // her first bomb at work, seconds; -1: none
    struct MagicBall { float x, y; int size, wait; bool live; } magicFall_[7]{};
    bool girlCasts() const; bool castGirlMagic(); void updateGirlMagic(float dt); void girlMagicBlows(std::vector<Guest::Blow>& blows) const; bool renderGirlMagic();
    struct Fairy { bool on = false, less = false; int state = 0, n = 0, ang = 0x40, prey = -1, blow = -1; float x = 0, y = 0, wasX = 0, wasY = 0, trail[8][2] = {}; } fairy_;
    void fairyTick(bool struck); void renderFairy();
    void heroineKey(SDL_Keycode key, bool confirm); void renderHeroines();
    bool renderGuestTitle();
    SDL_Texture* selectArt_ = nullptr; SDL_Texture* titleArt_ = nullptr; SpriteBank selectBank_; int girlWas_ = 1; float guestCard_ = 0.0f;
    int landPick_ = 9; bool landChoice_ = false;      // the second half of that screen: where she goes
    bool landOpen(int n) const; int likelyLand() const; bool readyLand();
    TrackId guestTrack() const;
    void updateGuest(float dt);
    struct GuestSolid { int obj; float x, y, hw, h; bool thin; };    // as drawn now: middle, lower edge; thin: one can jump through from below
    std::vector<GuestSolid> guestSolids_;
    int rideCol_ = -9999, rideApart_ = 0, rideViewX_ = 0; float rideCamX_ = 0.0f;      // she on what carries her, held to whole dots
    float guestHoldX_ = 0.0f, guestHoldY_ = 0.0f;                                     // how far that is drawn from where it is
    int guestRide_ = -1;                  // the object she stands on
    void moveGuestSolids();
    int guestSpring() const;
    void renderGuest(int pass);
    void drawWords(int ox, int top, const std::string& txt, const std::string& name, DualTexture* left, DualTexture* right, int speaks, int chars);
    void drawPieces(const Guest& who, const SpriteBank* banks, int from, int to, float a, int pass, int vx, int vy, bool words = false);
#include "guest_show.h"
    void guestBomb();
    void dropBombs();
    void nextBomb();
    bool rustyHere() const { return guest_.on && !girl(); }      // the guest in another game, with weapons of her own
    SubWeapon rustyNext() const;
    void rustyFinds(int bomb);
    void rustyItem(SubWeapon w, float cx, float cy);
    void bombToast();
    int guestMap(int stage, int phase) const;            // the map of the engine; 0: there is none
    void guestCells();
    void guestGoes();                                    // the script sends her to another place
    void updateGuestWon(float dt);
    void holdGuestView(float dt);
    bool guestUp_ = false;                               // UP was pressed since the last tick
    bool guestWon_ = false; float guestWonT_ = 0.0f, guestWonAcc_ = 0.0f, guestCamX_ = -1.0f, guestCamY_ = -1.0f;
    int guestBombCost() const;
    void renderGuestHud();
    void renderEndless(int x, int y);     // the sign for lives that never run out
    bool buildStage5Track();
    void resetStage5Ride(bool atBoss);
    void updateStage5Track(float dt);
    void shiftWorldX(float dx);
    void loadSaveFile();
    void writeSaveFile() const;
    void saveGameToSlot(int slot);          // in the game being played: 0 = autosave, 1..5 = own saves
    bool loadGameFromSlot(int slot);
    int newestSave(int game) const;          // -1: the game slot is empty
    void stampRules(SaveSlot& s) const;
    void initAmbientMotes();

    // Emulator-style unified input actions (Keyboard + SDL_GameController)
    void actionJump();
    void actionWhip();
    void actionSubweapon();
    void actionOwlSpecial();
    void actionBackdash();

    void updateBoot(float dt);
    void updateOpening(float dt);
    void updateTitle(float dt);
    void updateIntro(float dt);
    std::string currentDialogText() const;
    bool finishDialogTypewriter();
    void letterSound(const std::string& text, int before, int now);
    bool endingOnStaffRoll() const {
        return cutscenePage_ >= 0 && cutscenePage_ < (int)cutsceneScript_.size() &&
               cutsceneScript_[cutscenePage_].bgKey.rfind("ED11", 0) == 0;
    }
    struct CreditRow { char kind = 'N'; std::string pl, en, pl2, en2; SDL_Rect src{ 0, 0, 0, 0 }; int y = 0; };   // T title, H heading, N name, I picture
    std::vector<CreditRow> credits_;      // assets/scripts/credits.tsv; y from the top of the roll
    int creditsLen_ = 0;
    // West: eight pictures behind the roll (assets/west/CR01..08); the lines go through their dark half, right before PORT, left after it
    StaffPicture staffPic_;
    int staffPicNo_ = -1;
    SDL_Texture* staffMist_ = nullptr;
    bool staffPics_ = false, creditsWest_ = false, creditsPl_ = false;
    void drawStaffPicture();
    std::vector<std::string> wrapCredit(const std::string& txt, bool bold, int width) const;
    float staffPos_ = 0.0f, staffOut_ = -1.0f;   // lines scrolled; seconds of the closing fade
    int staffCard_ = 0; float staffCardT_ = 0.0f;   // after the roll: 1 the port, 2 C-Lab; seconds of the card
    void creditText(const std::string& txt, int x, int base, bool bold, int show = 256, bool role = false);
    void creditLogo(int cx, int cy, float t);
    void staffKey();
    void loadCredits();
    int staffEnd() const { return creditsLen_; }
    int creditsPortTop_ = 0;
    void updateStaffRoll(float dt);
    void renderStaffRoll();
    void updateWorldMap(float dt);
    void updatePlaying(float dt);
    void updatePlatforms(float dt);
    void updateTrapsAndStageEvents(float dt);
    void updatePlayer(float dt);
    void updateEnemies(float dt);
    void updateBoss1(float dt);
    void updateProjectiles(float dt);
    SDL_Rect bossRect(int w, int h) const;
    void updateParticles(float dt);

    void renderBootSetup();
    void renderBootLogo();
    void renderBootUltimaChip();
    void renderBootDisclaimer();
    void renderBootCopyright();
    bool shieldHit_ = false; int blockSerial_ = -1;   // the whip met something that cannot be hurt now; one sound for a swing
    bool bossBlocks(const SDL_Rect& r, const SDL_Rect& body) const;   // r meets the boss while nothing can hurt it
    void throwRings(Projectile& pr);                  // a throw met what cannot be hurt now: one sound for a throw
    void throwHurts(Projectile& pr);                  // it did hurt: what it touches in the flash after that stays quiet
    void renderOpening();
    struct StoryLine { int card, x, base; std::string text[2]; };      // of the cards in the opening: storyCard()
    std::vector<StoryLine> storyCards_;
    bool storyCard(int picture);
    void renderTitle();
    void renderState();                       // the page of the state she is in
    // two screens (two_screens.h)
    void renderTwoScreens();
    void renderTitleSmall();
    void renderDisclaimerSmall();
    void renderSoundTestSmall();
    void renderMenuSmall(int centreX, int y0, int width, bool anchorBottom, bool centreV);
    void renderSceneWords(const std::string& name, const std::string& text);              // under TrueDots only
    void renderFootSmall(const std::vector<std::string>& lines, int gold);
    void renderCampMenuSmall();
    void renderWordsSmall(const std::string& txt, const std::string& name, DualTexture* left, DualTexture* right, bool rusty, bool narration);
    void renderPanel();
    void panelTap(int x, int y);
    int panelIn_ = 0, panelTapped_ = -1; unsigned panelKey_ = 0; float panelFlash_ = 0.0f;
    void renderSoundTest();
    void renderIntro();
    void renderWorldMap();
    void renderPlaying();
    void renderDoors();
    void renderDoorLeaf(const LockedDoor& d, float t);
    void drawKeySprite(int suit, int x, int y, uint8_t alpha);
    void drawItem(int frame, float cx, float cy, float kx, float ky, double angle);
    void renderParallaxBackground();
    bool openSky() const { return assets_.bg1SkyVar && (westernMode_ || farOn()); }      // the sky is cut out of the tiles
    bool farOn() const { return !assets_.farPlanes.empty() && consoleFx_; }
    void renderFarPlanes();
    void renderTilemap();
    void renderForegroundTiles();
    void renderStage5Cart();
    bool crateSolidAt(float wx, float wy, int skip = -1) const;
    void origPlatTick();
    void enemyDeathSfx(int tid, SfxId orig);
    static SfxId enemyBreakSfx(int act, int tid);   // UltimaChip R: the sound of the way this kind goes to pieces
    bool postMissed(Enemy& e) const;
    bool spawnWindowOk(float hx, float hy, bool portGuard = true) const;
    bool spawnWindowOnce(float hx, float hy) const;
    void platTrack(MovingPlatform& p) const;
    bool platNear(const MovingPlatform& p) const;
    int playerBodyFrame() const;
    bool outsideKeepWindow(float x, float y) const;
    float oplatAcc_ = 0.0f;
    int origTicksFrame_ = -1;   // PC-98: player ticks run this frame (-1: origPhysicsTick did not run)
    bool oJumpTick_ = false;
    void updateCrates(float dt);
    void slamDust(float x, float y, float half, int n);
    void crateTick();
    void renderCrates();
    float crateAcc_ = 0.0f;
    // ENEMY6 type 0x3F (behaviour 25, 0x34F8 / 0x350A): the water ring around Rusty's legs on maps 9 / 10
    struct WadeFx { int8_t oSlot = -1; bool spawned = false; int state = 0, sub = 0, animT = 0, col = 0, ang = 0x40; float y = 0.0f, sx = 0.0f, sy = 0.0f; };
    WadeFx wade_;
    int rollerRideIdx_ = -1;        // ENEMY8 roller Rusty stands on (index in enemies_), -1 none
    static float rollerHeight(float idx);
    bool origIsRoller(const Enemy& e) const;
    bool origIsBarrier(const Enemy& e) const;
    bool autoRun_ = false;         // option (N3DS port): run by default, the run button walks
    // JO 0x62B6: the round picture fades in (GRPEGC 0x0D) and out (0x0E) over 16 palette steps, 0.28 s each
    float clearFadeIn_ = 0.0f, clearFadeOut_ = -1.0f;
    int clearFadeState_ = 0;
    void finishStageClear();
    TrackId visualTrack(int scene) const;
    void enterRound(int next);           // the scene before a round, or its map
    // platform kinds whose objects call ENEMYn 0x1687 (rider put on the new top); 3 / 4 are solid boxes (JO 0x398C)
    static bool rides1687(int kind) { return kind == 2 || kind == 5; }
    static bool ridesByTick(int kind) { return rides1687(kind) || kind == 4; }   // PC-98: put on its top once a tick (4 = the floor lift 0x3F, held by her own probes)
    bool origBackdropOn() const;
    void renderOrigBackdrop();
    void renderWestBackdrop();
    void rideDrawOffset(float& dx, float& dy) const;
    void stepDrawOffset(float& dx, float& dy) const;
    static int platformCol(const MovingPlatform& p, float x);
    bool origBodyTouch(int col, int row, int hw, int h) const;
    bool ridePlatformOrig(const MovingPlatform& p, int idx, float oldX, float oldY);
    void carryOnPlatform(const MovingPlatform& p, float oldX, float oldY, bool vertical);
    float platformTopAt(float wx, float y0, float y1) const;
    bool origPhysics_ = false;     // option: Rusty moves with the PC-98 physics (JO 0x2D46 / 0x346F / 0x2F5A, MECHANIKA §51)
    void origScrollStep();
    void origPhysicsTick(float dt, bool left, bool right, bool up, bool run, bool down, bool jumpHeld);
    int origVStep(int v, bool& hit) const;
    int origBodyStep(int step, float py, bool air, bool& hit) const;
    int origBeltStep();
    bool respawnEnemies_ = false;  // option: killed spawn-list enemies with type bit 0x80 come back (PC-98 rule)
    bool hazardSoftRide_ = false;   // updatePlayer: riding a platform, hazard cells not solid this frame
    void wadeTick();
    void renderWade();
    int springBoost_ = 0;          // JO 2A13: jump bonus from the springboard Rusty stands on (API B 0x2B)
    void springTick();
    int crateShake_ = 0;
    bool translucentWaterTile(int tx, int ty) const;
    bool waterTileRaw(int tx, int ty) const;
    bool poolSurfaceAt(float wx, float feetY, float* surfY) const;
    int waterWaveOffset(float wy, int tx) const;
    void drawWaterTileWavy(uint8_t tid, uint16_t sky, int tx, int ty, int dx, int dy, uint8_t alpha);
    void updateWater(float dt);
    void spawnSplash(float x, float surfY, int drops, float amp, float vx);
    void renderPlayerWater();
    void renderWaterRipples();
    struct WaterRipple { float x = 0, y = 0, t = 0, amp = 1; };
    std::vector<WaterRipple> ripples_;
    bool plWet_ = false;
    float plWetSurf_ = 0.0f, wetStepT_ = 0.0f;
    void renderPlatforms();
    void renderTrapsAndStageEffects();
    void renderPlayer();
    float enemyDrawY(const Enemy& e, float a) const;
    void renderEnemies(int pass);
    void renderBoss1();
    void renderHud();
    void actionMap();
    void toggleEdition();
    void toggleCounter();
    SDL_Rect cornerMap(int vw) const;
    bool mapArmed_ = false;                   // its pad button is down
    void markSeen();
    void drawStageMap(const SDL_Rect& in, int z, bool large);
    void renderMapView(int vw);
    void renderStageClear();
    void renderOutroVs2();
    void renderCutscene();
    void renderGameOver();
    void renderPauseOverlay();
    void renderCrtScanlines(const SDL_Rect& area);

    struct TrapHit { SDL_Rect box; int dmg; float x; };
    std::vector<TrapHit> trapHits_;
    void trapTouch(const SDL_Rect& box, int dmg, float x);
    SDL_Rect getPlayerHitbox() const;
    SDL_Rect orbPickupBox() const;   // port: JO touch box raised to the top of the drawn cel (orb pickups only)
    void drawnLash(std::vector<SDL_Rect>& out) const;                   // the columns of the whip as painted, in the world
    bool lashTouches(const std::vector<SDL_Rect>& lash, const Enemy& e) const;
    SDL_Rect getWhipHitbox() const;       // JO 0x25FD (enemies, bosses)
    SDL_Rect getWhipHitboxLoose() const;  // port-only objects (candles, crates, rings)
    SDL_Rect enemyBox(const Enemy& e) const;
    bool enemyIsCrab(const Enemy& e) const;      // def HP 100 (ENEMYn 0x3AE1 pattern): a hit only stuns it
    bool enemyHittable(const Enemy& e) const;    // JO 0x4AC9: hit mask def[4] & 0x7F (or set later by its behaviour)
    bool updateOrigEnemy(Enemy& e, float dt);     // original ENEMYn behaviour (round 2 so far); false = not ported
    void origTick(Enemy& e);
    float voiceAt_[8] = {};      // when each of the quiet monster voices may be heard again
    void origSetState(Enemy& e, int st, int sub);
    int origAnimIdx(const Enemy& e, int* hold0D = nullptr) const;   // JO 0x4CA5 entry index +0x0C (+0x0D)
    bool origSpawnChild(const Enemy& owner, int tid, float x, float y, int ang, int fall, bool anySlot = false);
    void leechRide(Enemy& e, float px, float py);
    bool origOnceEnemy(const Enemy& e) const { return currentStage_ == 6 && (e.tid & 0x7F) == 0x44; }
    static int origScoreOf(int act, int tid);
    int origNextId_ = 0;
    void origKilled(Enemy& e);                    // HP reached 0: the type's death handler (def +0x14)
    void origDebris(const Enemy& e);              // ENEMY2 0x39F0: nine 0x43 fragments + SSG 0x17
    std::vector<Enemy> origPending_;              // objects spawned during the enemy loop (fragments)
    int whipCel() const;
    bool whipHitLive() const;
    bool blinkHidden() const; bool whiteFlash() const;             // JO 0x2213: 29E0 odd (not 0x14) -> no draw, no cel step this tick             // JO attack slot 0 exists (25FB 3..6, up-whip 4..6)                  // JO 25FB: 1..7
    bool isWorldSolid(float wx, float wy) const;
    float findFloorY(float wx, float startY) const;
    float findFloorOrLiftY(float wx, float startY) const;   // + the top of an active floor lift (map 4 ENEMY3 0x3F)
    void damagePlayer(int dmg, float knockDir, int from = __builtin_LINE());   // from: the line that asks (RUSTY_LOG_HURT)
    void spawnDropFromByte(float x, float y, uint8_t dropByte, int grounded = -1);   // grounded: +7 of the owner, -1 = look
    bool attachWhipRing(float ringX, float ringY);
    bool drawWhipUhr(int px, int py, int slant);   // Ultra-HiRez: the drawn whip of the current level
    bool ringInReach(const WhipRing& wr) const;   // whip ring grab test for the current whip direction
    void releaseWhipRing();
    void reopenBehindRusty();
    void reloadAfterDeath();   // checkpoint respawn that keeps the round's world state (JO 0x3B81 + 0x51FF)
    void spawnExplosion(float x, float y, int count = 1);
    void spawnHitSparks(float x, float y, int count = 8);
    void spawnBoss2Zombie(int col);
    void wyvernOrbPickup();
    void initBoss7();
    void updateBoss7(float dt);
    void renderBoss7();
    void initBoss3();
    void updateBoss3(float dt);
    void renderBoss3();
    bool whipBoss3Objs(const SDL_Rect& wbox, int dmg);
    void openDoorTiles(LockedDoor& d);
    void openDoorsTowardBoss(float fromX);
    void initBoss8();
    void updateBoss8(float dt);
    void renderBoss8();
    bool skeletonMoves() const { return currentStage_ == 14 && westernMode_ && assets_.bones && useConsoleFx(); }   // its ribs and arms are drawn as bones, not as tiles
    void renderSkeleton();
    // between the two forms of the Marquis: src/downfall_play.h
    float fallT_ = -1.0f, fallX_ = 0.0f, hallT_ = -1.0f; int hallShot_ = 0, hallWait_ = 0, hallW_ = 0, hallH_ = 0; SDL_Texture* hallTex_ = nullptr;
    int hallOX_ = 0, hallOY_ = 0; float hallPX_ = 1.0f, hallPY_ = 1.0f; bool hallGrab_ = false;      // where the hall lies in its picture, dots of the picture per square dot
    bool heightsStay() const; void dropHall(); void enterHeights(); void updateDownfall(float dt); void updateHall(float dt);
    void renderDownfall(); void renderHall(int part); void renderHallFlash(int vw); void hallCamera(float& zoom, float& roll) const;
    // after the last fight: src/last_soul_play.h
    LastSoul soul_;
    void startLastSoul(); void updateLastSoul(float dt); void renderLastSoul(); SDL_FPoint soulOrb() const;
    void soulGhost(int f, float x, float feet, float amp, float tear, float size, uint8_t alpha);
    bool marquisSigns() const { return westernMode_ && difficulty_ != 2 && !origPhysics_ && !bossTest_; }
    float skelNeck_ = 0.0f, skelFell_ = -1.0f;      // how far the shoulders have moved; since when it is dead
    void spawnBossMinion(int act, int tid, float x, float y, int ang);
    void initBoss6();
    void updateBoss6(float dt);
    void renderBoss6();
    bool hitBoss6Segment(const SDL_Rect& r);
    bool maryBoss() const { return boss_.bossId == 10 && currentStage_ == 18; }
    bool marquisBoss() const { return boss_.bossId == 11 && currentStage_ == 19; }
    void updateBoss11(float dt); void renderBoss11(); void boss11DeathTalk();
    void updateLastBoss(float dt); void renderLastBoss();
    // the last boss with the console effects: hands that live between two ticks, arms (giant_arms.h), a smooth rise
    struct GiantHand { int f = 9; float x = 0, y = 0, sx = 1, sy = 1; double ang = 0; uint8_t m = 255; };
    struct GiantArmPose { float t = 0, ox = 0, oy = 0, turn = 0, wx = 0, wy = 0, up = 0; double ang = 0; bool on = false; };
    GiantArmPose giantArm_[2];
    GiantHand giantHand(int k) const;
    void updateGiantArms(float dt);
    float giantRows() const;
    void renderGiantArm(int k, bool front);
    void renderGiantBody();
    GiantShow show_;               // his fury, the camera, the glass, the wire figures
    void updateGiantShow(float dt);
    Eclipse ecl_; bool eclSeen_ = false;     // the moon burns out before the giant comes; the second time it goes twice as fast
    bool eclipseOn() const;
    void updateEclipse(float dt); void renderEclipse(); void tintEclipse(bool tall);
    void renderGiantShots();
    void renderGiantSpectre();
    void renderGiantHoops(int part);
    void renderGiantRocks();
    bool giantFury() const { return currentStage_ == 20 && show_.on(); }
    SDL_FPoint giantPoint(float bx, float by) const;    // a dot of his body (640 x 352) on the picture, in square dots: he breathes, sways, comes near
    void renderGiantBack();        // wings, storm, light that bursts out of him: behind the body
    void renderGiantEyes();
    void renderGiantFiends();
    bool bossExtrasOn() const;
    bool bossGuarded() const;
    bool bossHeld(float dt, bool ready);
    float bossExtraFloor(float x, float top) const;
    bool bossExtra(float dt, bool ready);
    void bossExtraTick(bool ready);
    void bossExtraPuff(const BossExtras::Haz& h);
    bool bossExtraHit(const SDL_Rect& r);
    bool gearHit(const SDL_Rect& r);
    void renderBossExtras();
    void giantAttackTick();        // West: what the second half of the fight adds
    bool giantFiendHit(const SDL_Rect& r);
    void giantFiendTouch(int dmg);
    void updateGiantDeath(float dt);
    void renderGiantDeath();
    static bool giantTile(uint8_t tid);
    void initBoss10(); void updateBoss10(float dt); void renderBoss10(); void boss10StartFight(); void boss10DeathTalk();
    bool boss10TalkDone_ = false;
    // in-game talk boxes (wf_ phase 7, list 3): STORYn / ENEMYn ShowDialog before or after a fight
    const char* const* talkEn_ = nullptr; const char* const* talkPl_ = nullptr; const int* talkSpk_ = nullptr;
    int talkN_ = 0, talkAfter_ = 0;   // after: 0 spawn Gateau, 1 Mary starts the fight, 2 Mary's end goes on
    const char* talkNameEn_ = ""; const char* talkNamePl_ = "";
    void startTalk(int n, const char* const* en, const char* const* pl, const int* spk, const char* nameEn, const char* namePl, int after);
    bool gateauCodeBoss() const { return (boss_.bossId == 4 && currentStage_ == 5) || (boss_.bossId == 9 && currentStage_ == 17); }
    void initBoss4();
    void updateBoss4(float dt);
    void renderBoss4();
    bool whipBoss7(const SDL_Rect& wbox, int dmg);
    void initBoss2();
    void copyMapBlock(int sc, int sr, int w, int h, int dc, int dr);   // API A 0x0C
    void boss2ArenaTick();
    void showToast(const std::string& msg);
    bool visualAuto_ = false;   // VISUAL scenes: AUTO (original pauses) or wait for a key after each window
    void syncMusic();
    bool useConsoleFx() const { return westernMode_ && consoleFx_; }

    SDL_Renderer* r_ = nullptr;
    SDL_Texture* frame640_ = nullptr;
    static constexpr int kWideMax = 854;      // the widest view of a map on one screen: 16:9 at 480 lines
    int wideW_ = kWideMax;                    // the view of AspectMode::WIDE_FILL on this screen
    SDL_Texture* frameWide_ = nullptr;
    struct PendBlade { float x, y; float ang; };
    std::vector<PendBlade> pendBlades_;   // 1:2 mode: West pendulum blades drawn after the stretch
    void renderPendulumBlades();
    void drawBladeSquashed(float cx, float cy, float physAng);
    SDL_Texture* sheetTex_[2][3] = {}; // sheet lightning of the West backdrops: the lit piece of cloud, full and half lines
    int sheetStrike_ = -1, sheetX_ = 0, sheetY_ = 0, sheetRow_ = 0;   // which strike, its place in the plane, rows painted
    int bolt_ = 0, boltSeed_ = 0;      // map 3: steps the sky is lighter now (0..3), number of the strike
    SDL_Texture* blastTex_[2] = {};    // a burst of fire, 10 steps x 4 shapes (drawBlast)
    void drawBlast(float x, float y, float t, int shape);
    void floorBlast(float x);          // powder goes off under the floor, stones come down from the vault
    SDL_Texture* dustTex_[2] = {};     // rubble dust, 8 steps x 4 shapes: one and two lines per unit
    void drawDust(float x, float y, float t, int shape, uint8_t r, uint8_t g, uint8_t b);
    SDL_Texture* bossTmp_ = nullptr;   // the wyvern put together before it is tilted as one picture
    SDL_Texture* pendTmp_ = nullptr;   // scratch target for drawBladeSquashed
    bool backdropFull_ = false;         // 1:2 mode: the Western backdrop is drawn at full resolution under the world
    Cape cape_, capeLow_; int capeRows_ = 0;   // on 400 and on 200 lines; rows of the cel the two textures below were made for
    Cape& cape() { return uhr::on ? cape_ : capeLow_; }
    SDL_Texture* capeOf(int cel, int body, bool front, bool solid, SDL_Rect& at);
    std::vector<uint32_t> capePx_; SDL_Texture *capeTex_ = nullptr, *capeOverTex_ = nullptr; std::unordered_map<int, SDL_Texture*> ghostCape_;   // cape layers behind Rusty and over her armour
    float deathFrom_ = -1.0f;           // since when she lies on the floor, defeated (picture only)
    GameState seenState_ = GameState::BOOT_SETUP; float stateFrom_ = 0.0f;   // since when the present state lasts
    bool sceneFresh() const { return seenState_ != state_ || globalTime_ - stateFrom_ < 0.8f; }   // the whip of the fight must not skip a scene before it is seen
    float overFrom_ = -1.0f;            // since when the GAME OVER picture stands
    int overSel_ = 0;                   // its menu: continue, title
    struct CapeCacheEntry { std::array<int, 10> key{}; SDL_Texture* tex = nullptr; uint32_t used = 0; };
    std::vector<CapeCacheEntry> capeCache_; public: int capePaints_ = 0; private:
    uint32_t capeCacheTick_ = 0;
    float idleFrom_ = 0.0f;             // Ultra-HiRez: since when Rusty stands still (picture only)
    SDL_Texture* worldTex_ = nullptr;   // world layer for the PC-98 1:2 pixel mode (UI stays native on top)
    SDL_GameController* pad_ = nullptr;
    Assets assets_;
    AudioEngine audio_;
    std::string assetDir_;

    GameState state_ = GameState::TITLE;
    AspectMode aspectMode_ = AspectMode::CRT_4_3_BEZEL;
    int frame_ = 0;                          // beside a narrower picture: 0 as the edition, 1 gothic, 2 PC-98, 3 none
    bool tall_ = false;                      // a phone held upright: 4:3 over the whole width, above the buttons
    int tallH_ = 480;                        // its height with a picture 640 wide
    int tallTop() const { return (tallH_ - 480) / 4; }
    int stickDir_ = -1;                      // the pad's stick as a direction in menus
    bool westernMode_ = true;
    // F9, the dots of the game: 2 = PC-98 (a world of 200 lines, each twice as high as wide), 3 = Ultra-HiRez (West: the same view drawn
    // in 400 lines; Eastern has no such art and stays with 2).
    bool artWest_ = true, artFine_ = true;              // has the game western pictures, and those of 400 lines? (haveLook)
    int displayMode_ = 3;
    bool debugOverlay_ = false;   // F10
    FrameStats stats_;
    void renderDebugOverlay();
    // Difficulty: 0 = EASY (port default so far), 1 = NORMAL, 2 = PC-98 (original rules: spikes and pits kill,
    // JO.EXE 0x42CD / 0x5417 set vitality 29E2 to 0).
    int difficulty_ = 0;
    std::string difficultyLabel() const;
    // West on 400 lines of square pixels, with the proportions of the 1:2 mode (ultra_hirez.h); so far map 1 and Rusty
    bool ultraHiRez() const { return displayMode_ == 3 && westernMode_; }
    void syncUltraHiRezAssets();
    SDL_Texture* worldTexHi_ = nullptr;        // the world in that mode: 712 x 800, drawn with a scale of 1 x 2
    std::string displayModeLabel() const;
    void loadVideoCfg();
    void writeVideoCfg() const;
    bool ambientSfx_ = false;  // UltimaChip R: wind, the hum of the caves; an extra to switch on (user, 24.12)
    bool capeSfx_ = true;      // cape and grips
    bool stepSfx_ = false;     // footsteps: recordings of real shoes, strange beside the game's own effects (user, 23.12), so off by default
    int volMusic_ = 10, volSfx_ = 10, volAmbient_ = 10, volSoft_ = 10;   // tenths, 0..20
    struct PickFx { float x, y, t; int frame; };
    std::vector<PickFx> pickFx_;                        // a thing just taken flies into Rusty (picture only)
    void renderPickFx();
    void renderHitBoxes();
    SDL_Rect bossHitRect(int w, int h) const;                       // where a blow lands on the boss (EASY / NORMAL: the whole figure)
    bool lastBossRising() const;
    void bossChips(const SDL_Rect& blow, const SDL_Rect& body);   // F7: what flies off a struck boss, where he was struck
    void bossChipsAt(float x, float y);
    void shotTrail(const SpriteBank& bk, int f, float x, float y);  // F7: a boss's shot leaves bits of itself behind
    bool newSfxOn_ = true;     // UltimaChip R: the effects of T54; off = the calls of commit c40920c, exactly
    SfxId strikeId_ = SfxId::COUNT;           // the last soft sound of an attack (origTick) and when
    float strikeAt_ = 0.0f;
    bool newSfx() const { return newSfxOn_ && audio_.sfxUsesUltimaChip(); }
    void bossSays(SfxId id, float gain, float pitch) { if (newSfx()) audio_.playQuiet(id, gain, pitch * (0.96f + 0.02f * softRand(5))); }   // a move of a boss the game of 1993 left silent
    bool consoleFx_ = true;    // F7 toggle: SNES HDMA waves, PS1 affine scaling/rotation & particles!
    Lang lang_ = Lang::PL;
    bool crtScanlines_ = false;           // an option, off until the player wants it (T206)
    bool quit_ = false, swap_ = false;
    std::string swapTo_;
    float stageLeft_ = -1.0f;                // left end of the picture on this map, from its stage file; -1: as always
    float stageLeft() const { return stageLeft_ >= 0.0f ? stageLeft_ : currentStage_ == 1 && !origCamForTest_ ? 384.0f : 0.0f; }   // RUSTY_ORIGCAM: JO's scroll starts at 0

    int menuCursor_ = 0;
    // New Game setup (port, not in the original): a preset sets the switches below it; any switch can then be changed.
    int preset_ = 1;                // 0 easy, 1 normal, 2 hard, 3 PC-98 (classic)
    void applyPreset(int p);
    bool presetModified() const;
    void startNewGame();
    int pauseCursor_ = 0;
    // Console menus: the stack of open pages and the state that owns it (rebuilt when the state changes)
    std::vector<MenuPage> menu_;
    GameState menuOwner_ = GameState::BOOT_SETUP;
    bool menuOpenFor(GameState st);               // root page for st (title / pause / boot) if not open yet
    void menuPush(MenuPage pg) { menu_.push_back(std::move(pg)); }
    bool menuHandleKey(SDL_Keycode key, bool isConfirm);
    void renderMenu(int centreX, int y, int width, bool anchorBottom, bool centreV = false);
    MenuPage buildTitleMenu();
    MenuPage buildGamesPage();
    MenuPage buildPauseMenu();
    MenuPage buildBootMenu();
    MenuPage buildNewGameMenu();
    MenuPage buildOptionsMenu();
    MenuPage buildGameplayOptions(bool withStart);
    MenuPage buildVideoOptions();
    MenuPage buildAudioOptions();
    // Video / audio presets (port options): a preset on top sets the switches under it; any switch can then be
    // changed on its own (e.g. CD music with S-DSP effects) and the preset shows CUSTOM.
    void addVideoItems(MenuPage& pg);
    void fitLook();                                      // never a look the game has no pictures for
    const char* noData() const { return lang_ == Lang::PL ? "TA GRA NIE MA JESZCZE TYCH ZASOBÓW" : "THIS GAME HAS NO SUCH DATA YET"; }
    void addAudioItems(MenuPage& pg);
    int videoPreset() const;          // 0 PC-98 classic, 1 West '94, 2 modern, -1 custom
    void applyVideoPreset(int p);
    int audioPreset() const;          // 0 PC-98, 1 CD, 2 UltimaChip R, -1 custom
    void applyAudioPreset(int p);
    int bigWindow_ = 0;              // winsize::Big: as the player left it, for the next start
    bool scaleLater_ = false;        // WINDOW SCALE chosen while the window is big: it waits until it is a window again
    void watchWindow();
    bool watched_ = false;           // a real window, and the game is ready
    int windowScale_ = 0;             // 0 = as is, 1..4 = windowed size x the logical screen
    bool firstTime_ = false;          // another game than Rusty, started for the first time
    int sfxModeCfg_ = 0;              // rusty_video.cfg value, given to the audio engine after init
    void applyWindowScale();
    GameState lastMusicState_ = GameState::BOOT_SETUP;   // syncMusic: the state it last ran for
    MenuPage buildControlsPage();
    MenuPage buildDebugMenu();
    MenuPage buildSlotPage(bool save);        // SotN-style file cards of the game being played: load (AUTO + 1..5) or save (1..5)
    MenuPage buildGamePage(bool newGame);     // the five games: where a new one goes, or which one to load from
    MenuPage buildConfirmPage(const char* titlePl, const char* titleEn, const char* helpPl, const char* helpEn, std::function<void()> yes);
    void drawGameCard(int game, int x, int y, int w, bool sel);
    void drawSaveCard(int slot, int x, int y, int w, bool sel);
    std::string buttonBar(bool withBack, bool withSelect = true) const;
    InputMap input_;                          // per-device bindings (rusty_input.cfg)
    int rebindAct_ = -1;                      // controls page: action waiting for a key / button (-1: none)
    bool held(Act a) const { return (touch_.held >> (int)a & 1u) != 0 || input_.held(a, SDL_GetKeyboardState(nullptr), pad_); }
    TouchControls touch_;                     // phones: buttons on the screen (touch_controls.h)
    struct MenuHit { SDL_Rect r; int i; };
    std::vector<MenuHit> menuHits_;           // rows of the menu as last drawn, in the 640 / 712 frame: a tap picks one
    bool touchToFrame(float wx, float wy, int& fx, int& fy) const;
    void touchTap(float wx, float wy);
    void touchDraw();
    int subCost() const;                     // hearts the weapon in hand asks for
    MenuPage buildTouchPage();
    int controlsTab_ = platform::traits().keyboard ? 0 : 1;   // controls page tab: 0 keyboard, 1 pad
    bool padInput_ = !platform::traits().keyboard;            // last input came from a pad: hints show pad buttons
    // what stands on the buttons, for a hint
    std::string okKey() const { return padInput_ ? InputMap::padSign(SDL_CONTROLLER_BUTTON_A) : "ENTER"; }
    std::string backKey() const { return padInput_ ? InputMap::padSign(SDL_CONTROLLER_BUTTON_B) : platform::traits().pageKeys ? "BACKSPACE" : "ESC"; }
    std::string skipKey() const { return padInput_ && input_.isPad(Act::JUMP, SDL_CONTROLLER_BUTTON_B) ? InputMap::padSign(SDL_CONTROLLER_BUTTON_START) : backKey(); }   // of a scene
    std::string autoKey() const { return padInput_ ? InputMap::padSign(SDL_CONTROLLER_BUTTON_Y) : "TAB"; }
    std::string hintFor(std::string s) const; // ENTER / ESC in a text -> A / B while a pad is in use
    std::string actHint(Act a) const { return "  [" + (padInput_ ? InputMap::padName(input_.pad[(int)a]) : InputMap::scancodeName(input_.key[(int)a][0])) + "]"; }
    bool pixelPerfect_ = false;               // option: whole-number scale, 400 lines as 400 lines in the 4:3 frame; off = the picture fills the screen
    bool liftEdges_ = true;                   // option, PC-98 physics: she walks over the edge between a lift and the floor; off = it stops her like a stair, as in 1993
    bool altVisual5_ = true;                  // West, option: "The Hero of Legend" for the last form of the Marquis; off = the song of his first form goes on, as in 1993
    bool statues_ = false;                    // option: the hidden places of 1993 as statues that rise, in place of the torches
    bool spareKeys_ = false;                  // option: the second door of a kind opens even if its key went elsewhere (map 2)
    bool bossHpByLevel_ = true;               // West, option: the bosses' strength grows with the level; off = that of 1993
    int bossHp(int id, int of1993) const;
    bool extraAttacks_ = true;                // West, option: the bosses' attacks that were not there in 1993; off = only their own
    GameState soundTestReturn_ = GameState::TITLE;
    // Sound Test channel bars (live from the audio engine; level falls off between note starts)
    std::vector<ChannelState> chSnap_;
    std::vector<std::string> chGroups_;
    std::vector<float> chLevel_;
    std::vector<uint32_t> chHits_;
    void updateChannelBars(float dt);
    void renderChannelBars(int x, int y, int w, int rows);
    void saveSettings();
    int soundTestCursor_ = 0;
    int openingSlide_ = 0;
    float openingTimer_ = 0.0f;
    int openingLastTriggered_ = -1;
    int openingMidEventStage_ = 0;
    float openingFlashTimer_ = 0.0f;
    int introPage_ = 0;
    int outroPage_ = 0;
    float introCharTimer_ = 0.0f;   // typewriter: characters revealed in the current dialogue line
    int dialogKey_ = -1;
    int bootSetupCursor_ = 0;
    SDL_Texture* gateArt_[5] = {};   // the first screen: the shut gate (Western, Eastern), the light and the flame of its torches; gone once it is passed
    void dropGateArt();
    float bootTimer_ = 0.0f;
    float dusk_ = -1.0f, dawn_ = 0.0f;       // a page left with a button goes dark (>= 0: since when), and the next one may come out of the dark
    std::function<void()> duskAct_;
    void duskTo(std::function<void()> act);
    float pageDark() const;
    void renderDusk();
    bool bootJinglePlayed_ = false;
    bool bootChimePlayed_ = false;
    float worldMapTimer_ = 0.0f;
    // JO.EXE 0x5C7C round map: road overlays (MASKn / CMASKn), dithered reveal, scroll in VSyncs.
    struct WmLayer {                                     // the roads: what was there before, and the new one that comes in dot by dot
        int w = 0, h = 0, shown = -1;
        std::vector<SDL_Rect> part;                      // where the new one lies
        std::vector<uint8_t> prev, now;                  // of the edition in use
    };
    void freeWorldMap();
    void readAheadForRound();
    GameState aheadState_ = GameState::BOOT_SETUP;
    float wmOut_ = -1.0f;                                // the map goes dark before the stage is read
    WmLayer wmMap_, wmCas_;
    SDL_Texture* wmMapTex_ = nullptr; SDL_Texture* wmCasTex_ = nullptr;
    int wmMapStep_ = -1, wmCasStep_ = -1; bool wmTexWest_ = false;
    int wmRound_ = 1;          // 1..10
    int wmPhase_ = 0;          // 0 = MAP_U/MAP_D scroll + reveal, 1 = MAPCAS reveal
    float wmPhaseT_ = 0.0f;    // seconds in the current phase
    std::vector<std::pair<int,int>> wmNodes_, wmCasNodes_;  // end of each road segment (worldmap_nodes.cfg)
    SDL_Texture* wmIcons_ = nullptr;                        // plaques and the small Rusty of the round map (worldmap_icons.h)
    void loadWorldMapRound(int round);
    void finishWorldMapPhase();
    void uploadWmLayer(WmLayer& L, SDL_Texture*& tex, int step);
    bool gate121Broken_ = false;
    bool gate148Broken_ = false;

    // Multi-Stage (1..10), Optional Boss Checkpoints & Persistent 3-Slot + Auto-Save System!
    int currentStage_ = 1;
    int selectedStage_ = 1;
    int debugScene_ = 0;   // debug menu scene jump: 0 opening, 1..7 VISUAL scenes 0..6, 8 staff cards
    int maxUnlockedStage_ = 20;
    int nextWorldMapStage_ = 1;
    bool carryItems_ = false;
    int carryStageFrom_ = 1;
    bool carryFromRound_ = false;   // set on a boss clear: the cutscene / world map that follows loads the next map with items
    int carryRoundFrom_ = 1;   // next loadStage continues the game (map / round change): carry the player's items
    bool checkpointsEnabled_ = true;
    bool bossCheckpointReached_ = false;
    SaveSlot cpState_, startState_;    // what she had at the last checkpoint and at the gate of this map (pause menu)
    bool keepStart_ = false;           // a life loss is no new start of the map
    SaveSlot captureState() const;
    void applyState(const SaveSlot& s);
    void restartStage();
    void loadLastCheckpoint();
    float lastCpX_ = 0.0f, lastCpY_ = 0.0f;
    bool hasCustomStart_ = false;
    float stageStartX_ = 460.0f, stageStartY_ = 304.0f, stageStartCamX_ = 384.0f, stageStartCamY_ = 64.0f;
    SubmapWarp submapWarp_;
    BossTrigger bossTrigger_;
    std::vector<StageCheckpoint> checkpoints_;
    std::vector<LockedDoor> doors_;
    float doorHintCooldown_ = 0.0f;
    static constexpr int kGames = 5, kSaves = 6;
    int game_ = 0;                            // the game being played: every save of it, the autosave too, goes to this slot
    int newGame_ = -1;                        // chosen for a new game; its old saves go when that game starts
    int activeSaveSlot_ = 1;
    SaveSlot saves_[kGames][kSaves];          // rusty_save.dat; [game][0] = autosave, 1..5 = own saves
    SeenMap seen_[kGames][21];                // the mini map of every stage, by game: kept in rusty_save.dat too
    struct JournalLog { float time = 0.0f; int kills = 0, deaths = 0, finds = 0, score = 0; bool done = false, shut = false; };   // done: ever finished, shut: these numbers are
    JournalLog journalLog_[kGames][11];
    // ---- journal (journal.h) ----
    struct JournalPage { int entry = 0; std::vector<std::string> lines; SDL_Texture* pic = nullptr; };
    JournalPage jPage_, jOld_;
    SDL_Texture *jBook_ = nullptr, *jCover_ = nullptr, *jPen_ = nullptr, *jLeaf_ = nullptr;
    CardFont jFont_;
    GameState jBack_ = GameState::TITLE;
    bool jAll_ = false, jCompose_ = true, jFresh_ = false, jWest_ = true;
    Lang jLang_ = Lang::EN;                              // what the open book was written in
    int jPhase_ = 0, jDir_ = 1, jLetters_ = 0, jRound_ = 1;      // phase 0 opens, 1 lies open, 2 a leaf turns, 3 shuts
    float jT_ = 0.0f, jCount_ = 0.0f, jWritten_ = 0.0f, jTick_ = 0.0f;
    JournalLog* journalNow();
    std::string journalThought(int round) const;
    bool journalHas(int e) const;
    void journalLoad();
    void journalFree();
    void journalPage(int e, bool fresh);
    void openJournal(int entry, bool fresh, GameState back);
    bool openRoundJournal(int round);
    int jDue_ = 0;                               // round whose page is written after the scene now running
    bool jSceneSeen_ = false;
    void updateJournal(float dt);
    void journalKey(int dir, bool ok, bool back);
    void journalSpread(const JournalPage& lp, const JournalPage& rp, bool leafOnly);
    void renderJournal();
    // ---- small scenes between the rounds (scene_play.h) ----
    struct ScenePart { SDL_Texture* tex = nullptr; int w = 0, h = 0, x = 0, y = 0, count = 1, ticks = 1; float depth = 0.0f; bool cells = false, glow = false; std::vector<int> seq, in, out; int inTicks = 1, outTicks = 1; std::vector<std::string> when;
        float drift = 0.0f, fall = 0.0f, amp = 0.0f; int wave0 = 0, wave1 = 0; char kind = 0; SDL_Color col{};     // what moves by itself
        struct Stop { float t, x, y; bool soft; }; std::vector<Stop> way;      // GO: where it has got to by then
        std::vector<int> land; SfxId step = SfxId::COUNT; float stepGain = 0.0f, stepPitch = 1.0f; int was = -1; };     // STEPS: the cels in which a foot comes down
    static void sceneGone(const ScenePart& p, float t, int& x, int& y);
    void sceneSpecks(const ScenePart& p, int off, int top, int even);
    float scSway_ = 0.0f, scSwaySecs_ = 0.0f;
    int scPage_ = 0;
    bool sceneTurn();
    struct SceneStep { char kind; std::string pose; float secs, x; std::string text[2]; std::string who = {}, face = {}; };
    mutable SceneStep scPageNow_;                 // the page in the box, of a text with several (parted by |)
    struct SceneSpark { float x, y, vx, vy, age, life, p; int kind; };      // kind 0 spark, 1..4 smoke
    std::vector<SDL_Texture*> scTex_;
    std::vector<std::string> scNames_;
    bool scTall_ = false;
    float scFlare_ = 0.0f, scLow_ = 0.0f;         // the light of the fire: a leap, and how far it has burnt down
    bool sceneTall() const;
    SDL_Texture* scenePicture(const std::string& n);
    void sceneReload();
    SDL_Texture* scSmoke_ = nullptr;
    std::vector<ScenePart> scParts_;
    std::vector<SceneStep> scSteps_, scThink_;
    std::vector<SceneSpark> scSparks_;
    std::string scPose_, scPoseNext_;
    float scLeave_ = -1.0f;                       // she puts away what she holds: time since then, -1 = no
    bool scFire_ = false, scToTitle_ = false, scShort_ = false;      // short: any button ends it
    TrackId scTune_ = TrackId::REST;              // COUNT: none
    SfxId scAir_ = SfxId::COUNT;                  // the sound of the place
    struct SceneAir { std::vector<std::string> when; SfxId loop; float gain, drip; };
    std::vector<SceneAir> scAirs_;               // AIR lines; the one of the pose now is copied to the fields below
    float scAirGain_ = 0.0f, scDrip_ = 0.0f, scDripIn_ = 0.0f;
    void sceneCard();
    void startRoad(int nextMap);                  // the small scene on the way to the next round, if there is one, then the map of the world
    void afterStaffRoll();
    float scT_ = 0.0f, scStepT_ = 0.0f, scPoseT_ = 0.0f, scChars_ = 0.0f, scOut_ = -1.0f, scLie_ = 1.0f, scCam_[4] = {}, scFireX_ = 0.0f, scFireY_ = 0.0f, scPop_ = 0.6f, scSpark_ = 0.0f, scPuff_ = 0.0f;
    int scToll_ = 0; float scTollT_ = 0.0f, scTollGain_ = 0.0f;   // strokes of the clock still to come
    int scStep_ = 0, scThinking_ = -1, scNext_ = 1, statRound_ = 0;
    int scRound_ = 1, scAsked_ = 0;
    bool scSaved_ = false, scRead_ = false;      // done at this fire
    std::vector<uint32_t> scToldWas_, told_[kGames];         // the thoughts she has told, by game: kept in rusty_save.dat
    int thoughtFits(const std::string& conditions) const;
    int sceneThink(bool situation);
    bool sceneMenu() const;
    bool westOnlyNow();
    const SceneStep* sceneSays() const;
    void scenePose(const std::string& p, bool now = false);
    const ScenePart* sceneWay() const;
    void sceneNext();
    float sceneCam() const;
    void sceneCamTo(float x, float secs);
    void sceneKey(SDL_Keycode key, bool ok);
    MenuPage buildCampMenu();
    int campCols(int n) const;
    void renderCampMenu();
    MenuPage buildStatsPage();
    bool readScene(const std::string& name);
    bool scTitle_ = false;                        // the scene is the picture of the main menu
    bool titleScene();
    void drawTitleScene();
    void drawSceneParts(float cam, int TOP, int high, int tick);
    bool openScene(const std::string& name, int nextMap, GameState back = GameState::SCENE);   // back: where it ends, SCENE = on to the map of the world
    GameState scBack_ = GameState::SCENE;
    int debugCamp_ = 0;
    void closeScene();
    void updateScene(float dt);
    void renderScene();
    int padStyle_ = 0;                        // signs of the pad: 0 as it says itself, else platform::padStyle
    int mapView_ = 0;                         // 0 off, 1 in the corner, 2 large: the game waits
    SDL_Texture* mapTex_ = nullptr;
    bool bigMap() const { return mapView_ == 2 && state_ == GameState::PLAYING; }

    // Generic Cutscene / Ending Engine (VS3, VS4, VS5, VS6, ENDING ED01..ED11)
    std::vector<CutsceneLine> cutsceneScript_;
    int cutscenePage_ = 0;
    TrackId cutsceneMusic_ = TrackId::VISUAL3;
    int cutsceneNextMap_ = 1;
    bool cutsceneShowMapAfter_ = true;
    bool cutsceneIsEnding_ = false;

    float globalTime_ = 0.0f;
    bool ucChimePlayed_ = false;
    BootLogo bootFilm_;                    // the animated logo on the screen
    Uint32 bootFrom_ = 0;                // when the jingle of a logo began
    void bootNext();                   // from one card of the start to the next
    void renderBootFilm();
    float stageTimer_ = 0x1F3F / 14.1f;
    float freezeTimer_ = 0.0f;
    float shakeTimer_ = 0.0f;
    float stageBannerTimer_ = 0.0f;

    std::string toastText_;
    float toastTimer_ = 0.0f;

    float camX_ = 0.0f;
    float camY_ = 0.0f;
    float lookY_ = 0.0f;                     // how far the player looks up (-) or down (+) from there; for the eye only
    int viewX_ = 0;
    struct TweenXY { float x = 0, y = 0; };
    struct TweenScalars { float camX = 0, camY = 0, px = 0, py = 0, owlX = 0, owlY = 0, pivX = 0, pivY = 0, cartX = 0; int stage = -1; float look = 0; };
    float tween_ = 1.0f;
    bool tweenOk_ = false, tweenOn_ = false;
    TweenScalars twPrev_, twCur_;
    std::vector<TweenXY> twListPrev_[10], twListCur_[10];   // drawn positions: one step ago, now
    std::vector<std::array<float, 4>> twSave_[3];           // enemies, crates: x, y, prevX, prevY; items: x, y
    TweenScalars tweenScalars() const;
    void tweenSetScalars(const TweenScalars& s);
    void tweenCapture(std::vector<TweenXY> (&to)[10]) const;
    void tweenBegin();
    void tweenEnd();
    int viewY_ = 0;
    int rideRow_ = -9999;   // the screen row of her feet while a lift carries her (see renderPlaying)
    int rideView_ = 0; float rideCam_ = 0.0f;   // the row the picture stands at while a lift carries her, and the camera it was taken for
    bool bossLocked_ = false;
    bool bossPan_ = false;
    // The way into a boss fight: the song of the stage dies away while the screen darkens, then boss, song and gate in one blow.
    float bossHushT_ = -1.0f, bossHushLen_ = 0.0f;   // seconds since she stepped into the arena's zone (-1: not yet)
    float bossEnterT_ = -1.0f;                       // seconds since the blow (F7: flash, the light comes back)
    bool musicHush_ = false;                         // the silence is meant: syncMusic leaves it alone
    void hushMusic(float sec) { musicHush_ = true; audio_.fadeOutMusic(sec); }
    void renderBossEntrance(const SDL_Rect& play);
    // ENEMY1 0x2F..0x38 + 0x18 orb + JO/STORY1 stage clear, on the original 14.1 Hz tick (docs section 15).
    struct W1Bit { int tid = 0; float x = 0, y = 0, px = 0, py = 0; int t = 0; int dir = 0; int fall = 0; };
    struct WyvernFight {
        int phase = 0;   // 0 off, 1 fight, 2 dying, 3 orb, 4 KIME, 5 fade out, 6 CLEAR1 scene, 7 dialogs, 8 tail
        float acc = 0.0f;
        int t = 0;                                   // ticks in the current phase
        float sx = 0, sy = 0;                        // arena scroll origin (29F7*8, 29F9)
        float x = 0, y = 0, px = 0, py = 0;          // 0x2F wyvern (x = centre px, y = bottom px)
        int st = 0, dir = 0, fall = 0, animT = 0; bool grav = true;
        float rx = 0, ry = 0, rpx = 0, rpy = 0; int rT = 0;              // 0x31 rider
        float hx = 0, hy = 0, hpx = 0, hpy = 0;                          // 0x30 head (weak point)
        int pose = 0, k40 = 0, k41 = 0, k44 = 0, hp = 50, invul = 0, flashCol = 0, hT = 0;
        bool vis = true;
        std::vector<W1Bit> bits;                     // 0x32 bolts, 0x33..0x37 beams, 0x38 ground fire
        float ox = 0, oy = 0, opy = 0; int orbT = 0; bool orb = false;
        float ex = 0, ey = 0; int emitT = -1;        // 0x17 spark emitter
        float girlY = 100, girlPY = 100; int girlF = 0, clrC = 0;
        int dlg = 0, dlgPage = 0; float dlgChars = 0.0f;
        float fadeT = 0.0f;                          // GRPEGC 0x0E / 0x0D: 16 palette steps, 1 VSync each
        int round = 1;                               // whose STORYn +6 CLEAR scene runs after the orb
        bool orbFollow = false;                      // cs:0x1638 (set by ENEMY5 0x435A): orb keeps to the scroll
        float orbRest = 0.0f;                        // port: where the orb stops (orbSpot); 0 = the original's way
        float oOffY = 30.0f;                         // orb +0x46: y relative to the scroll
        int dlgList = 0;                             // phase 7 texts: 0 CLEARn scene, 1 boss-death talk, 2 STORY4 floor, 3 pre-fight talk
    } wf_;
    // STORYn +6 (CLEARn scene) data per round: SetScroll (col < 0 = keep), SetPlayerScreenPos, the landing y of
    // the freed girl in the 0xA6A-style handler and the ShowDialog list (speaker: true = Rusty, di 0x32).
    struct ClearSceneDef { int scrollCol = -1, scrollY = 0, playerCol = 0x10, playerY = 0xA0, girlLand = 0xAF; int nDlg = 0; const char* const* en = nullptr;
                           const char* const* pl = nullptr; const bool* rusty = nullptr; int spiralCol = 0x28, girlCol = 0x28;
                           // ENEMYn boss-death talk (API B 0x22) before the orb: rounds 4 and 9 (both Gateau)
                           int preN = 0; const char* const* preEn = nullptr; const char* const* prePl = nullptr;
                           const bool* preRusty = nullptr; const char* bossEn = nullptr; const char* bossPl = nullptr;
                           int after = 0;   // after the tally: 0 CLEARn scene, 1 STORY4 floor quake, 2 nothing (STORY9)
                           // STORYn talk before the boss spawns (rounds 4 / 9); speaker 0 boss, 1 Rusty, 2 narration
                           int introN = 0; const char* const* introEn = nullptr; const char* const* introPl = nullptr;
                           const int* introSpk = nullptr;
                         };
    static const ClearSceneDef* clearSceneDef(int round);
    // ENEMYn 0x8F8 + behaviour 19 (0x152D) for the bosses whose round has its CLEAR scene: 16 ticks of blinking
    // with SSG 0x16 every second tick, the 0x17 spark emitter, then the blow-up, the voice and the 0x18 orb.
    int bossDieT_ = -1; float bossDieAcc_ = 0.0f;
    // STORY10 0xF43 -> 0xB73: after the last core, counter cs:0x235E runs on the tick: GRCG flash (pattern table
    // 0x2360) until 0x1C, falling debris on odd ticks <= 16, white fade into BG10C at 0x1E, the 0x18 orb at 0x32.
    int r10EndT_ = -1; float r10EndAcc_ = 0.0f; int r10Flash_ = 0;
    void updateRound10End(float dt);
    int wfDlgCount() const;
    void bossBlowUpToOrb();
    void updateBossDeathOrig(float dt);
    void startPostBossOrb(int round);
    void orbSpot();
    // JO 0x2971 + 0x4446: universal stage-clear sequence after the orb (KIME pose, wait for clear.m, CLEAR.PPS
    // voice, time -> score, hearts -> score, vitality refill, 20 ticks). Ticked at 14.1 Hz by the boss code.
    struct ClearTally { int step = 0; int t = 0; int mt = 0; int timeTicks = 0; int voiceTicks = 0; } tally_;
    void startClearTally();
    bool clearTallyTick();          // true when finished
    float sfxTickAcc_ = 0.0f; int sfxTick_ = 0; int lifeBlock_ = -1;
    int tileAnimTick_ = 0; float tileAnimAcc_ = 0.0f;   // 14.1 Hz STORY tick for animated tiles
    float wyvTilt_ = 0.0f;          // F7 extras: smoothed bank angle of the wyvern assembly
    void shatterWyvern();           // F7 extras: PS1-style break-up into sprite shards
    void shatterSprite(const SpriteBank& B, int f, float left, float top, int cell, float pvx, float pvy, float spd);
    bool wyvernOn() const { return wf_.phase > 0; }
    bool wyvernLock() const { return wf_.phase >= 4 || soul_.on(); }
    // STORY API A 0x2B sets 2A31 (conveyor push + belt tile animation) on these port maps.
    bool stageHasConveyors() const { return guest_.on ? guest_.belts() : currentStage_ == 1 || currentStage_ == 2 || currentStage_ == 5 || currentStage_ == 12; }
    void startWyvernFight();
    void updateWyvern(float dt);
    void wyvernTick();
    bool wyvernHit(const SDL_Rect& r, int dmg, bool shotsOnly = false);
    void renderWyvern();
    void renderWyvernOverlay();
    void wyvernConfirm();
    std::vector<std::string> wyvernPages(int dlg) const;
    float camDzX_ = -1.0e9f, camDzY_ = -1.0e9f;
    bool camSnap_ = false;   // the next camera is taken at once, not eased   // dead-zone target that the soft camera eases toward   // STORY1 0x712: scroll auto-pans 8 px/tick to the arena before the boss starts
    float bossLockMinX_ = 11968.0f;

    Player player_;
    std::vector<Enemy> enemies_;
    bool origInitSpawn_ = true;
    bool platInitSpawn_ = true;           // the same for the platforms (they run in their own pass)
    int objBeltStep(float x, float y, int hw) const;   // JO 0x506F: belts under enemies and crates
    bool objBeltOn_ = false;      // console physics: 2A30
    bool liftsAhead_ = false;     // test every lift on the row it reaches in this tick
    float liftNextStep(const MovingPlatform& lp) const;
    int aheadPlat_ = -1; float aheadY_ = 0.0f;   // PC-98: the lift under Rusty, on the row it reaches in this tick
    template <class F> void origEachObject(F f);   // f(slot, live, gone) for everything that is an object in JO
    int origTakeSlot(bool first, bool spawn);      // ENEMYn 0x392 (first free) / 0x3D0 (8th free); -1 = none
    void origPlaceObjects();                       // the start of a pass with JO's own table
    int origSpawnOrder(float x, float y, int tid);
    struct SpawnEntry { int col = 0, row = 0, tid = 0, list = 1, idx = 0; };
    std::vector<SpawnEntry> origOrder_; int origOrderAct_ = -1;
    uint32_t origResv_ = 0;                        // places promised in this pass to objects that appear later in it
    int8_t m7FloorSlot_ = -1;
    void origFlash(Enemy& e);
    void origFlashAt(float x, float y, int8_t slot);
    void origJoinPending();      // objects made during the pass join the list
    int candleDrop(const Candle& c);
    int weaponDrop();
    void origCountSlots();        // origLiveSlots_ at the start of a pass
    int origGoneSlots_ = 0;       // of them: deleted in this pass before the handlers run
    int origSlotsLog_ = 0;        // slots taken at the start of the pass, for the test log
    int origLiveSlots_ = 0;       // object slots in use this pass (ENEMYn 0x3D0 spawns only with >= 8 of 24 free)   // JO 2A84: map start / respawn / new spawn list -> ENEMYn 0xB2 full placement pass
    std::vector<Candle> candles_;
    std::vector<MovingPlatform> platforms_;
    std::vector<WhipRing> whipRings_;
    std::vector<PushCrate> crates_;
    std::vector<SpringPad> springs_;
    std::vector<StageTrap> traps_;
    std::vector<Pickup> pickups_;

    // Phase 3A: Authentic STORY1..5.COM Stage Event States
    bool stage1GateOpened_ = false;
    float stage1GateAnim_ = 0.0f;        // 0.0 -> 1.0 over 0.90s PS1 affine double-leaf gate swing
    uint8_t stage1GateTiles_[7][6] = {}; // Saved BG1 L1 gate tiles (rows 15..21, cols 46..51)
    // Scripted map collapse (assets_.bg1Collapse), STORY1 0x8AC / STORY2 0xA7F
    bool mapCollapseRunning_ = false;
    bool mapCollapseDone_ = false;
    bool collapseKnights_ = false;   // STORY1 cs:[0x32A1]
    int mapCollapseStep_ = 0;
    float mapCollapseAcc_ = 0.0f;
    int mapQuakeIdx_ = 0;
    int quakeX_ = 0, quakeY_ = 0;
    // Last spot where Rusty stood on solid, hazard-free ground (pit recovery returns here, SotN-style).
    bool hasSafeSpot_ = false;
    float safeX_ = 0.0f, safeY_ = 0.0f;   // SetScrollOffset (API 0x2D) in screen pixels
    std::vector<uint8_t> collapsePrevTiles_;
    std::vector<uint16_t> collapsePrevSky_;   // frame shown before the last paste
    // STORYn sub-map change: PaletteFadeOut (API 0x20) -> LoadMap -> PaletteFadeIn (0x1F), 16 steps of 1 VSync each,
    // the game frozen meanwhile. F7 extra: SNES-style mosaic growing with the fade.
    struct SubmapFade { int phase = 0; float t = 0.0f; int dst = 0; int keepHp = 0; bool white = false; MapGate gate{ 0, 0, 0, 0, false, 0, -1, 0, 0, 0 }; } submapFade_;
    std::vector<MapGate> gates_;
    bool gateUp_ = true;                  // UP is still down from the last door
    float r10WhiteDelay_ = 0.0f;
    VisualScene visual_;
    TrackId visualMusic_ = TrackId::COUNT;   // COUNT: the scene keeps the music that is playing
    int visualNextMap_ = 1;
    void startVisual(int scene, TrackId music, int nextMap);
    void finishVisual();
    void leaveVisual();   // STORY10 0xF2E: 20 ticks after Monte-Carlo (human) falls, then 0xD96 to white
    SDL_Texture* mosaicTex_ = nullptr;
    void renderSubmapFade(SDL_Texture* target, int vw);
    // F7 boss extras (not in the original; hitboxes and logic untouched): every boss part goes through bossSpr -
    // with F7 it banks with the boss's speed about bossFxPiv, breathes, glows white on a hit; shots glow and spin;
    // the parts drawn last are cut into spinning shards when the boss blows up
    struct BossFxPart { const SpriteBank* bk = nullptr; int f = 0; float x = 0, y = 0; bool flip = false; };
    std::vector<BossFxPart> bossFxParts_;
    float trailClock_ = 0.0f;
    bool trailNow_ = false;   // this picture leaves bits behind the shots
    float bossFxAng_ = 0.0f, bossFxVX_ = 0.0f, bossFxLX_ = 0.0f, bossFxLY_ = 0.0f, bossFxPivX_ = 0.0f, bossFxPivY_ = 0.0f;
    bool bossFxHave_ = false;
    void updateBossFx(float dt);
    void bossFxPivot(float x, float y) { bossFxPivX_ = x; bossFxPivY_ = y; }
    float hitJolt(int tick) const;
    bool hitNegative(int tick) const { return (tick == 4 || tick == 2) && useConsoleFx() && difficulty_ != 2; }   // a blow swaps the palette: white, turned, own, turned, own
    int bossHitTick_ = -1;   // +0x17 of the part being drawn, -1: the boss's own
    void bossSpr(const SpriteBank& bk, int f, float x, float y, uint8_t mr, uint8_t mg, uint8_t mb, uint8_t al = 255,
                 bool flip = false, float tilt = 1.0f);
    void bossShot(const SpriteBank& bk, int f, float x, float y, bool spin = true, uint8_t mg = 255);
    void shatterBossParts(int sub, int cell, float push, float delay, float hold);
    void bossWholeFx(int mode, float life, float vy);
    void bossOmenFx();
    void candleBreakSfx(const Candle& c);
    void updateMachineSfx();
    void updateStatues(float dt);
    void renderStatue(const Candle& c);
    void updateSteps();
    enum class Ground { STONE, PLATE, BELT, LEATHER, HALL, WET, GRASS, GRAVEL, WOOD, CARPET };
    Ground groundUnder() const;
    int climbCel_ = -1; bool capeAir_ = false, capeRight_ = true; float capeT_ = -9.0f, capeVx_ = 0.0f;   // cape and grips, sound only
    int stepCel_ = 0, stepLast_ = 0;    // the walking cel seen last, the variant played last
    unsigned softRnd_ = 1;              // own dice: nothing in the game may depend on a sound
    int softRand(int n) { softRnd_ = softRnd_ * 1103515245u + 12345u; return (int)((softRnd_ >> 16) % (unsigned)n); }
    void candleBreakFx(const Candle& c);
    void flowerPetals(const Boss1::Flower& f);
    void shatterCel(const SpriteBank& bk, int frame, float left, float top, float px, float py, int sub, float push, int cell, float delay);
    void drawCelFx(const Particle& p, float sx, float sy, float t);
    void enemyBreakFx(const Enemy& e, int deadTid, bool shot = false);
    void crateBreakFx(float x, float y);
    void bossBreakFx();                 // the style's shards, sparks, sound and shake
    TrackId clearTrack() const;         // clear.m, or allclear.m in round 10
    void bossDeathCry(int bossId);      // port extra: the boss's own death cry (modern presentation)
    // F7 extra (not in the original), PS1 SotN style: at the last boss's death the screen is grabbed, recedes on
    // black and burns away from the edges while STORY10's own end sequence runs underneath
    static constexpr float kBurnLen = 4.6f;
    float burnT_ = -1.0f, burnFromX_ = -1.0f, burnFromY_ = 0.0f;      // where the fire starts, in parts of the picture; -1: at the edges
    int burnSfx_ = 0;
    SDL_Texture* burnTex_ = nullptr;
    SDL_Texture* burnComp_ = nullptr;   // the burning picture composed 1:1, then scaled / rotated in one copy
    int burnW_ = 0, burnH_ = 0;
    std::vector<float> burnThr_;
    struct Ember { float x = 0, y = 0, vx = 0, vy = 0, age = 0, life = 1, sz = 2; bool smoke = false; };
    std::vector<Ember> burnEmbers_;
    void updateFinaleBurn(float dt);
    void renderFinaleBurn(int vw);
    void burnOrder();                         // which cell of the picture burns when
    void resetFinaleBurn();
    float collapseFade_ = 0.0f;   // 1 -> 0: old frame dissolving into the new one (FX mode)
    float collapseTime_ = 0.0f;
    bool collapseRubble_ = false;            // the rubble of this fall rolls already
    void updateMapCollapse(float dt);
    void renderCollapseFade();
    SDL_Texture* lowCell(uint8_t tid, uint16_t sky, SDL_Rect& src) const;       // the 200-line picture of a still cell and its place on the sheet; null: nothing to draw
    void drawMapCell(uint8_t tid, uint16_t sky, int dx, int dy, uint8_t alpha = 255, int bandY = 0, int bandH = 16, int uhrCell = -1);
    void spawnCollapseBurst(const std::vector<uint8_t>& oldTiles);
    SDL_Texture* softDot_ = nullptr;
    SDL_Texture* softDot();
    void drawSoftDot(float cx, float cy, float diam, uint8_t r, uint8_t g, uint8_t b, uint8_t a, bool additive,
                     float stretch = 1.0f, double angleDeg = 0.0);
    void pasteCollapseFrame(int frame);
    struct RainStreak { int16_t x = 0, y = 0; bool on = false; };
    RainStreak rain_[30];                 // STORY2 0xBB6: the last tick's two passes of 15 streaks (map 3)
    float rainAcc_ = 0.0f;
    void updateStory2Rain(float dt);
    struct FxRainDrop { float x = 0, y = 0, len = 0, spd = 0, landY = 0; int layer = 0; };
    struct FxRainSplash { float x, y, age; };
    std::vector<FxRainDrop> fxRain_;      // modern map-3 rain (screen space, per frame)
    std::vector<FxRainSplash> fxSplash_;
    uint32_t rainSeed_ = 0x2A3F1993u;
    float rainCamX_ = 0.0f, rainCamY_ = 0.0f;
    bool rainCamInit_ = false;
    bool rainFxModern() const;
    float clearBlackHold() const;
    void updateRainFx(float dt);
    int story2LightningIdx_ = 0;
    float story2LightningTimer_ = 0.0f;
    float story2FlashTimer_ = 0.0f;
    void stormPalette(int vw, bool sky);
    void stormSheet();
    static constexpr int kCryptCol = 215;   // map 3: the way down into the catacombs starts here
    bool cryptOpen() const;
    bool cryptCell(int tx, int ty, uint8_t& tid, uint16_t& sky) const;
    float cryptDescent(float x) const;
    SDL_Texture* stormTex_ = nullptr;
    int stormW_ = 0;
    // STORY2 zone table cs:0xC (map 3, BG2N): API A 0x09 vertical scroll lock targets per x zone (not one-shot);
    // JO 0x53D0 moves the scroll 1 px per tick to the target, the vertical follow (0x33BA) is off meanwhile
    int map3LockY_ = -1;             // target in px of the 192-line view, -1 = free
    float map3ScrollY_ = 0.0f, map3PrevScrollY_ = 0.0f, map3Acc_ = 0.0f;
    bool map3Locked_ = false;
    void updateMap3ScrollLock(float dt);
    int map3ZoneLock() const;
    bool stage4FloorCollapse_ = false;
    float stage4FloorCollapseTimer_ = 0.0f;
    int stage5CartSeg_ = 0;
    float stage5CartX_ = 128.0f;
    float stage5CartPrevX_ = 128.0f;
    // Map 7 (BG5_2) shaft, STORY5 0xCB4 + ENEMY5 0x47 / 0x49 / 0x48: the screen scrolls down by itself 2 px per 3 ticks
    // (scroll y 0 -> 0x600); the floor 0x47 stays on the bottom edge of the screen (y = scroll + 0xC0); every 16 ticks
    // a boulder 0x49 may drop from the top (Random((0x96 - scroll / 16) >> 5) == 0).
    struct ShaftRock { float x = 0, y = 0, px = 0, py = 0; int fall = 0, t = 0, ang = 0, spd = 0; bool frag = false, alive = true, land = false, wall = false; int8_t oSlot = -1; float roll = 0, pRoll = 0; };   // roll: degrees turned (console effects)
    bool m7Init_ = false, m7Run_ = true;
    bool map12Lift() const { return currentStage_ == 12; }   // round 8 forced scroll
    void updateMap12Scroll(float dt);
    bool origScrollYOn() const { return player_.oScrollY >= 0 && currentStage_ != 3 && (!bossLocked_ || arenaFreeY()) && !bossPan_; }
    // two arenas keep the scroll with Rusty: STORY2 0x90E locks only the rows (API A 0x09, cx = -1), STORY6 0x84E nothing
    bool arenaFree() const { return bossLocked_ && ((currentStage_ == 2 && boss_.bossId == 2) || arenaFreeY()); }
    bool arenaFreeY() const { return bossLocked_ && currentStage_ == 10 && boss_.bossId == 6; }
    float arenaScrollY() const;   // the arena view's top row as the original counts it
    bool m12Init_ = false, m12Odd_ = false, m12Run_ = false;
    float m12Scroll_ = 0.0f, m12Prev_ = 0.0f, m12FloorY_ = 0.0f;
    float m12Acc_ = 0.0f;
    int m7Scroll_ = 0, m7PrevScroll_ = 0, m7Cnt3_ = 0, m7ObjT_ = 0, m7RockTicks_ = 0;
    void updateMap7Rocks();
    float m7Acc_ = 0.0f;
    std::vector<ShaftRock> m7Rocks_;
    float m7ScrollF() const { return (float)m7PrevScroll_ + (float)(m7Scroll_ - m7PrevScroll_) * std::clamp(m7Acc_ * 14.1f, 0.0f, 1.0f); }
    void updateMap7Shaft(float dt);
    void renderMap7Rocks();
    // Map 20 (LASBOSBG, STORY10 0xD96 / 0xD2E / 0xCB5): the last boss's backdrop is a frame animation done with the
    // scroll - SetTile stamps the demon face (20 x 12 tiles, STORY10 0x1254) into each of the first 44 640 px
    // segments, then the scroll jumps whole segments (objects rebased by ShiftWorld, so only the castles move)
    int lbSeg_ = 44, lbPhase_ = 0, lbCnt_ = 0, lbT_ = 0, lbT2_ = 0;
    float lbAcc_ = 0.0f;
    size_t lastBossFaceCell(int ty, int col) const;
    void updateLastBossBackdrop(float dt);
    // Map 6 (STORY5 0x9A5, phase 0): zones (133,10,4x2) / (133,13,4x2) set / clear cs:[0x363C]; while it is set, every
    // 64 ticks two rolling boulders ENEMY5 0x4D drop in (x 4544 y 0 rolling right, x 5664 y 320 rolling left)
    bool m6Switch_ = false;
    int m6Cnt_ = 0;
    float m6Acc_ = 0.0f;
    std::vector<ShaftRock> m6Rocks_;
    void updateMap6Boulders(float dt);
    void renderMap6Boulders();
    // BG5_3 continuous stitched track (STORY5.bin 0x12DF segment list + 0x130B strip rects, 8px column units).
    // The 44 segments (+ a 2nd copy of the 29..43 boss loop) are laid out end-to-end in ONE linear tilemap,
    // so the cart/camera scroll is continuous and the 0x2B->0x1D loop wrap happens between identical tiles.
    StageMap stage5SrcMap_;                  // pristine BG5_3.MAP (120x108) kept for rebuilds
    std::vector<uint16_t> stage5SrcSky_;
    std::vector<int> stage5LayoutSeg_;       // layout entry -> original segment index 0..43
    std::vector<float> stage5LayoutStartX_;  // layout entry -> virtual world X (px) where its strip begins
    float stage5LoopLenPx_ = 0.0f;           // pixel length of one 29..43 loop
    float stage5LoopWrapX_ = 0.0f;           // camX at which the 2nd loop copy begins (wrap point)
    int stage5LayoutIdx_ = 0;                // current layout entry (camera position)
    float stage5ScrollX_ = 0.0f;             // auto-scroll camera X (virtual track px)
    float cartSide_ = 0.0f;   // how far left of the scroll a wider view begins
    struct Stage5Obj { float x, y; int tid; float atX; };   // STORY5 0x0F53 on the track; atX = scroll when it is made
    struct Stage5Leap { static constexpr int kNew = -999; float x, y; int t; int seen = kNew; };               // ENEMY5 0x4A
    std::vector<Stage5Obj> stage5Objs_;
    size_t stage5NextObj_ = 0;
    std::vector<Stage5Leap> stage5Leaps_;
    float cartAim_ = 160.0f, cartFireAt_ = 0.0f;   // West: where on the screen she rides, the scroll of the next burst of our own
    bool cartFireOn() const { return westernMode_ && extraAttacks_ && difficulty_ != 2 && !origPhysics_ && !boss_.defeated && wf_.phase < 5; }
    int cartArchStep(size_t seg) const;
    void cartLeap(float ahead);
    void updateCartFire();
    float stage5Wheel_ = 0.0f;                              // ticks of rolling: the wheels turn with the way made
    int stage5Tick_ = 0;                                    // 0x363A / 0x363B (arch frames, mod 29 / 26)
    float stage5TickAcc_ = 0.0f, stage5MoveFrac_ = 0.0f;
    void pasteStage5Arches();
    void updateBoss5(float dt);

    // Phase 3B: STORY10.COM 0x2372 60 3D-Depth Parallax Stars for LASBOSBG (Map 20)
    struct Star3D { float x, y, depth; };
    Star3D lastBossStars_[60] = {};
    bool lastBossStarsInit_ = false;
    bool stage6BridgeTriggered_[5] = {};   // STORY6 wall-drain triggers (cs:[0x1CCE..0x1CD2])
    int stage6DrainStep_[5] = {};
    int stage6DrainTick_ = 0;
    uint32_t storyZonesFired_ = 0;   // one-shot STORY zone handlers (they clear their own entry via 0x54D)
    void updateStoryZones();
    std::vector<int> enemyOrder_, enemyOrderAt_, enemyOrderBy_;   // updateEnemies: the order of this pass
    bool inJoZone(int col, int row, int w, int h) const;   // JO 0x3C2B: 2A15 >> 2 and 2A17 >> 4, both ends of the zone within
    std::vector<Projectile> projectiles_;
    std::vector<Particle> particles_;
    std::vector<Afterimage> afterimages_;
    std::vector<AmbientMote> motes_;
    std::vector<OpeningSlide> openingScript_;
    std::vector<ScriptLine> introScript_;
    std::vector<OutroLine> outroScript_;
    Boss1 boss_;
    bool godModeForTest_ = false;
    mutable bool hazardForTest_ = false;
    bool origCamForTest_ = false;
    uint8_t joRng_[16] = {};   // JO CS:0xF0B, the 128-bit state of the original's random generator
    float victoryGirlX_ = 0.0f, victoryGirlY_ = 0.0f;
};
