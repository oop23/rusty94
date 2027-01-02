#pragma once
// What the game may ask about the machine it runs on. The game never learns its name: it asks for an ability, and the pack
// of the machine (platforms/<name>/, added by the build) gives the answer. A new machine is a new folder there (docs/JEDNA_BAZA.md).
#include <SDL.h>
#include <cstdio>
#include <cstdint>
#include <functional>
#include <vector>

namespace platform {
struct Traits {
    bool touch = false;               // played with the fingers: buttons on the picture
    bool keyboard = true;             // keys may be named in the hints
    bool pageKeys = false;            // the program lives in a page: ESC ends the full screen and CTRL with W closes it, so other keys are named and used
    bool window = true;               // the picture lies in a window that can be sized
    bool mapTap = false;              // no buttons on the picture, but the front glass takes a tap on the mini map
    bool threads = true;              // work may go on beside the game
    bool keepsAllArt = true;          // memory for both sets of pictures (200 and 400 lines) and the whole opening; else only what is in use
    bool writesBehind = false;        // a slow card: progress is written by a thread of its own
    bool oneEdition = false;          // little memory: only the art of the edition in use, and full-screen pictures only while they are shown
    bool twoScreens = false;          // a small wide screen (400 x 240) for the game and a glass panel (320 x 240) under it for all the rest
    bool coarseEffects = false;       // slow at many small pieces: bent and waving pictures move in larger steps
    bool readsPicture = true;         // the finished picture can be read back without stopping the card
    bool steadyFrames = false;        // every picture stands for one refresh, whatever the clock says between two of them
    bool shrinksPictures = false;     // fewer lines on the screen than in a 400-line picture: take the fine ones and scale them softly
    int (*startAgain)(const char* game) = nullptr;        // runs the program anew with `--game game`, as its last thing; nullptr: no other games in the menu
    void (*turnColours)(SDL_Renderer* r, bool on) = nullptr;  // what is drawn from `on` until the end of it appears in opposite colours, all in one layer; nullptr: a second sheet does it
    bool logoFilm = false;            // too slow to draw the logos live: play the films
    int soundRate = 48000;            // of the sound device and the mixer
    int soundBlock = 1024;            // sounds mixed at a time: more for a slow processor
    const char* cores = "";           // sound cores of UltimaChip R (cores/README.md), "ym2608=fmgen dmg=direct"; not named: libsvgm's exact ones
    const char* coresLight = "ym2608=fmgen dmg=direct";   // the lighter ones for slow machines of this kind
    bool coresChoice = true;          // such machines differ, so the player may choose, and a slow one changes by itself; a console has its cores for good
    int (*fetched)(const char* path) = nullptr;           // files that come over a network when first wanted: 1 here, 0 on its way, -1 cannot be had
    int firstMusic = 1;               // before the player has chosen: 0 PC-98, 1 CD, 2 UltimaChip R
    float loudness = 1.0f;            // small speakers and earphones want more
    const char* portName = nullptr;   // a line for the credits of the opening
    size_t aheadMb = 48;              // memory for pictures and maps read ahead of their time
    Uint32 loadingEvery = 40;         // ms between two pictures of the loading screen
    Uint32 windowFlags = SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE;
    int windowW = 1280, windowH = 720;
    const char* dataFolder = "assets";
    const char* saveFolder = "";      // put before the name of a save or of the settings
};
const Traits& traits();

void start();                         // before SDL_Init: hints, clocks
bool enterDataFolder();               // after SDL_Init: `assets` must be found from here on
bool prepareData(SDL_Renderer* r, SDL_Window* w);   // the data may have to be unpacked first; false: it cannot be done (already told)
void usage(double& cpuSec, float& ramMb);           // processor time of the program, memory in use; 0 where unknown
bool polishMachine();                 // the language set in the machine

// The pad. nullptr everywhere: the usual one, A B X Y. `button` is an SDL_CONTROLLER_BUTTON_...
const int* padLayout();               // buttons in the order of enum Act (input_map.h)
const char* padSign(int button);      // its drawn sign, a letter from U+E000 on
const char* padWord(int button);      // its name
int buttonSheet(std::vector<uint32_t>& px);   // the signs, 14 x 14 dots each, side by side (ABGR); how many there are
void padSeen(SDL_GameController* pad);          // this one is in the hand now: its maker decides the signs
const char* padStyle(int n);         // signs to choose in the menu: name of the n-th (0: as the pad says), nullptr past the last
void choosePadStyle(int n);
bool ownTouch(const SDL_Event& e);    // a finger on the glass that counts

// Two screens (traits().twoScreens). Everything drawn after `upper` goes to the upper screen: measured in 400 x 240, moved and
// scaled; with `into`, to that picture instead. `panel`: to the glass below, 320 x 240. A panel not chosen keeps its picture.
void upper(SDL_Renderer* r, float x = 0.0f, float y = 0.0f, float sx = 1.0f, float sy = 1.0f, SDL_Texture* into = nullptr);
void panel(SDL_Renderer* r);
void screensDone(SDL_Renderer* r);                            // both are painted
SDL_Texture* smallTarget(SDL_Renderer* r, int w, int h);      // a picture for `into`; nullptr: no room
bool panelTouch(const SDL_Event& e, int& x, int& y);          // a finger put down on the glass: where

// The art. A pack that carries its pictures ready for the card loads them itself; nullptr: the game reads them (image_file.h)
SDL_Texture* packedPicture(SDL_Renderer* r, const char* path, bool silhouette, int* w, int* h);
SDL_Texture* layerPicture(SDL_Renderer* r, int w, int h, const uint8_t* dots, const uint32_t* palette);   // a plane of a backdrop, up to 2048 across, much of it empty; 256 colours (ABGR)
// The same plane in other colours: writes into it only the dots whose colour is another one now. `runs`: length, colour, length, colour ...
// false: not on this machine, a new plane has to be made
bool repaintLayer(SDL_Texture* t, const uint8_t* runs, size_t n, const uint32_t* was, const uint32_t* now);
bool pictureBack(SDL_Texture* t, std::vector<uint32_t>& px);  // the dots of a picture on the card (ABGR), where that is cheap
// Large planes lying over one another: between the two calls only what will be seen of them needs to be drawn
void layersBegin(SDL_Renderer* r);
void layersEnd(SDL_Renderer* r);
// The thread that reads ahead asks for a file to be kept in memory as it lies on the disk, for packedPicture; false: this pack has no such files
bool keepFile(const char* path);
void forgetFiles();
bool swapLast(SDL_Texture* was, SDL_Texture* now, const SDL_FRect& at);          // the piece drawn last comes from another sheet instead

// threads: called once from a thread that has begun such work; and how long one has worked (for usage())
enum class Work { SOUND, BACKGROUND };
void ownThread(Work w);
void worked(double seconds);

// a picture to paint into, as big as the pages of the journal
SDL_Texture* pageTarget(SDL_Renderer* r, int w, int h);
// around every picture of the loading screen; false: not now, somebody else is painting
bool beginLoadingPicture(SDL_Renderer* r);
void endLoadingPicture(SDL_Renderer* r);

// what the test recorder writes its pictures into: the input of another program; nullptr where there is none
std::FILE* pipeTo(const char* command);
void pipeEnd(std::FILE* f);

// calls `frame` until it returns false. A browser takes only this: there the program may not turn in a loop of its own.
void run(const std::function<bool()>& frame);
int finish(int code);                 // the last thing the program does; its result is what main returns
}
