// VISUAL.COM scene player (own RE of the interpreter at VISUAL 0x40A6, EN 1.0.2).
// Plays assets/scripts/visual_scN.tsv, exported from the scene bytecode by tools/re/visual_decode.py --export,
// with the Polish lines from visual_scN_pl.tsv. Timing is counted in PC-98 VSyncs (56.42 Hz) like the original:
//   WAIT n = n VSyncs (op 05, 0x4501), text = 5 VSyncs per character ([0x409E]),
//   FADEIN / FADEOUT = 16 palette levels, 4 VSyncs each (0x44A1), WAITVOICE until the PPS voice ends (op 16).
// Layout: picture 640x336 (MAG at its own or the script's position), text rows 336..400 (LINE k = row 336 + 16k).
#pragma once
#include <SDL.h>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "assets.h"

class AudioEngine;

class VisualScene {
public:
    void dumpGroupsForTest() const { for (size_t i = 0; i < groups_.size(); ++i) if (!groups_[i].en.empty()) std::fprintf(stderr, "[vgrp] %u %s | %s | %s\n", (unsigned)i, groups_[i].nameEn.c_str(), groups_[i].en.c_str(), groups_[i].pl.c_str()); }
    // told: scene 6 tells its story under the pictures, sentence by sentence, instead of on one page of text (West edition)
    bool load(const std::string& scriptsDir, int scene, bool told = false);
    bool running() const { return running_; }
    int scene() const { return scene_; }
    void update(float dt, AudioEngine& audio);
    // fx: F7 console extras (portrait fade-in / dimming transitions, quake on the floor-collapse rumble)
    void render(SDL_Renderer* r, Assets& assets, const std::string& baseDir, bool western, bool pl, bool fx) const;
    // RPG-style advance (port): first press shows the whole window, the next one goes on to the next window.
    // ESC / Enter skip the scene in Game (the original skips it on attack / jump).
    void advance(AudioEngine& audio);
    // Window frame shared by every dialogue scene of the port (portraits, text boxes).
    static void drawFrame(SDL_Renderer* r, int x, int y, int w, int h, bool western, uint8_t alpha = 195);
    // port: RPG-style "next" marker (bobbing triangle) at the bottom right of a text box once its page is fully shown
    static void drawKeyTags(SDL_Renderer* r, const BitmapFont& font, int y, const std::string& autoKey, const std::string& skipKey, bool autoOn, bool pl, int right = 632);
    // The words of a scene on the small screen (TrueDots): a box at its foot as high as they need, letters dot for dot
    struct Words { std::string text, name; int reveal = -1; bool next = false; DualTexture* face = nullptr; std::string before = {}; };
    static int drawWords(SDL_Renderer* r, const BitmapFont& font, const Words& w, bool western);      // the first line of the box
    static void drawNextIcon(SDL_Renderer* r, int x, int y, bool western);
    // a whole-screen picture on its way in or out (k 0 = gone, 1 = whole); kind as in visual_scene.cpp, -1 = the plain fade
    static void release();                    // gives back what its transitions paint into
    static void drawChange(SDL_Renderer* r, SDL_Texture* picture, int kind, float k);
    void stop() { running_ = false; }
    bool endedOnStaff() const { return staff_; }
    // Port: AUTO keeps the original pauses after each window; manual (default) waits for a key at the end of a window
    // and shows a blinking end marker like a jRPG.
    void setPolish(bool pl) { pl_ = pl; }
    void setAuto(bool on) { auto_ = on; }
    void setKeys(const std::string& autoKey, const std::string& skipKey) { autoKey_ = autoKey; skipKey_ = skipKey; }   // key / pad button that toggles AUTO (dynamic hint)
    bool autoMode() const { return auto_; }   // scene 6 reached the staff roll (native 0x406)

private:
    struct Op { int op = 0; int a = 0, b = 0, c = 0; std::string s; };
    struct Slot { std::string img; int x = 0, y = 0; bool shown = false; bool dim = false; int z = 0;
                  float showT = 99.0f, dimT = 99.0f;      // VSyncs since SHOW / DIM (fx transitions)
                  bool relit = false;                     // shown again out of the dim: only the mesh goes
                  std::string was; int wasX = 0, wasY = 0; bool wasDim = false; };   // who stood in this place: goes dark before the new one comes
    struct Group { std::string en, pl, nameEn, namePl, enWest, plWest; };
    enum : int { O_BG, O_SLOT, O_FADEIN, O_FADEOUT, O_SHOW, O_STAMP, O_DIM, O_COLOUR, O_LINE, O_TEXT, O_CLEAR,
                 O_WAIT, O_WAITVOICE, O_VOICE, O_SFX, O_BLACK, O_END,
                 O_UNTIL, O_NARRLINE, O_NARR, O_STAFF,
                 O_PAL, O_ANI, O_CHAN, O_FALL };   // palette of the picture, .ani file (op 0E), animation channel (op 0F poke)   // scene 6: VSync clock, text page (native 0x3CA), staff roll
    struct NarrLine { std::string en, enWest, pl, plWest; };
    void tellUnderPictures();
    bool told_ = false;
    bool step(AudioEngine& audio);   // runs one op; false when it blocks

    std::vector<Op> ops_;
    std::vector<Group> groups_;
    std::vector<int> textOffset_;    // per op: where a TEXT segment starts inside its group's full English text
    SDL_Color pal_[16]{};
    std::string bg_;
    int bgX_ = 0, bgY_ = 0;
    std::vector<std::string> stamps_;   // STAMP: slot pictures drawn into the picture (VS3 floor frames)
    std::vector<std::pair<int, int>> stampPos_;
    Slot slots_[8];
    int zTop_ = 0;
    size_t pc_ = 0;
    int scene_ = 0;
    bool running_ = false;
    bool black_ = false;             // BLACK (native 0x140): picture cleared
    // blocking state
    float waitV_ = 0.0f;             // VSyncs left
    float doneV_ = 0.0f;             // clockV_ when the window's typing last finished
    bool endHeld_ = false;           // the reading pause before END was given
    bool waitVoice_ = false;
    int fadeDir_ = 0;                // +1 fading in, -1 fading out
    float fadeLevel_ = 0.0f;         // 0 black .. 1 full
    // text
    int colour_ = 15;
    int shownGroup_ = -1;
    int lastGroup_ = -1;             // the group the last CLEAR wiped (fully shown)
    int prevGroup_ = -1;             // hi-res box: same speaker's previous group kept above the current one
    float shownEn_ = 0.0f;           // characters drawn (types faster than the script's revealEn_)
    float revealEn_ = 0.0f;          // characters of the group's English text on screen
    int typeEnd_ = 0;                // typing target
    int ff_ = 0;                     // advance(): 1 = finish this window, 2 = go on to the next one
    float quakeV_ = 0.0f;            // VSyncs of quake left (fx)
    float fallLen_ = 0.0f, fallT_ = 0.0f;   // FALL (VISUAL native 0x140): VSyncs long / elapsed, 0 = off
    int fallSlot_ = -1;
    float charV_ = 5.0f;             // VSyncs a character takes in the script (its lips and pauses go by that)
    bool pl_ = true;
    float winV_ = 0.0f, picV_ = 0.0f;   // clockV_ when the window opened / the picture was fully lit
    float restV_ = 0.0f;             // what the script may still pause after a line (reset by VOICE / TEXT)
    int heldGroup_ = -1;             // the window whose reading time was given (AUTO)
    int picN_ = 0;                   // pictures shown so far: picks the transition (F7), one kind per change of picture
    bool silent_ = false;            // scene 6: nothing is told under this picture: no text box, picture in the middle (West)
    bool ownClock_ = false;          // scene 6: the pictures go by what is told under them, not by op 18
    float voiceEndV_ = 0.0f;         // clockV_ at which the voice of the window falls silent
    void paceVoice(AudioEngine& audio, int voice);
    void paceEnding();
    float readNeed(int group) const;   // VSyncs the text of a window needs to be read, in the language on screen
    float clockV_ = 0.0f;            // VSyncs since the scene started (the 0x315A counter op 18 waits on)
    float untilV_ = -1.0f;           // UNTIL: blocked until clockV_ reaches it
    std::vector<NarrLine> narrLines_;
    std::vector<int> narrPage_;      // NARRLINE indices on the page
    int narrState_ = 0;              // NARR: 1 dimming to half (0xF8), 2 page shown until narrUntil_, 3 fading to black
    float narrT_ = 0.0f, narrUntil_ = 0.0f;
    bool staff_ = false;
    // Animation channels (VISUAL 0x4501, once per VSync): 4 x { on, countdown, pointer into the SEQMEM blob };
    // a sequence is (frame, VSyncs) pairs, FF + word = jump. Frames come from the .ani file (0x43D4) and are pasted
    // opaque into VRAM at the last drawn picture (0x33FB -> [0x3421]). Drawn in the PC-98 edition, and in WEST for banks with repainted frames (assets/west/ANI); otherwise the
    // western pictures are repainted and the original mouths would not fit them.
    struct Chan { bool on = false; int cd = 0; int ptr = 0; };
    struct AniFrame { int dx = 0, dy = 0, w = 0, h = 0; std::vector<uint8_t> idx; };
    struct Patch { int frame = 0; int owner = -1; int x = 0, y = 0; };
    std::vector<std::vector<SDL_Color>> pals_;
    std::string assetsDir_;
    std::vector<AniFrame> aniFrames_;
    int seqBase_ = 0;
    std::vector<uint8_t> seqMem_;
    Chan chans_[4];
    float animAcc_ = 0.0f;
    int baseX_ = 0, baseY_ = 0, baseOwner_ = -1;   // [0x3421]: picture the frames are relative to (-1 = background)
    std::vector<Patch> patches_;
    mutable std::vector<SDL_Texture*> aniTex_;   // per frame, built with the current palette
    mutable bool aniTexDirty_ = true;
    // WEST edition: repainted frames from assets/west/ANI/<bank>.meta (frame dx dy w h file, RGBA files). A bank
    // with a manifest gets its patches in the western pictures too; frames without an override are not drawn.
    struct AniWest { int dx = 0, dy = 0, w = 0, h = 0; std::vector<uint8_t> rgba; };
    std::vector<AniWest> aniWest_;
    bool aniHasWest_ = false;
    mutable std::vector<SDL_Texture*> aniWestTex_;
    void loadAni(const std::string& name);
    void tickChannels();
    void pastePatch(int frame);
    void drawPatches(SDL_Renderer* r, int owner, int ox, int oy, uint8_t alpha, bool western) const;
    void drawAniFrame(SDL_Renderer* r, int frame, int x, int y, bool western) const;   // frame at x / y, no dx / dy
    void drawFall(SDL_Renderer* r, Assets& assets, const std::string& baseDir, bool western) const;
    bool auto_ = false;
    std::string autoKey_ = "TAB", skipKey_ = "ESC";
    bool waitKey_ = false;           // manual: window complete, waiting for a key (end marker shown)
    int ackGroup_ = -1;              // group the player already confirmed
    bool groupComplete() const;
    bool windowEndsAt(size_t i) const;
};
