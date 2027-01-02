#include <cmath>
#include <fstream>
#include "window_size.h"
#include "game.h"
#include "image_file.h"
#include <SDL.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <memory>
#include <vector>
#include <cstdlib>
#include <algorithm>
#include <mutex>
#include "version.h"
#include "platform.h"
#include "user_file.h"

static void saveScreenshotBmp(SDL_Renderer* r, int w, int h, const std::string& path) {
    SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!surf) return;
    if (SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, surf->pixels, surf->pitch) == 0) {
        SDL_SaveBMP(surf, path.c_str());
        std::printf("[SmokeTest] Saved %s\n", path.c_str());
    }
    SDL_FreeSurface(surf);
}

// Fingers are taken in the event filter: the renderer's own event watch would squeeze their place into the picture,
// and the buttons lie beside it too. The filter can run on another thread than the game.
struct TouchEvent { int type; int64_t id; float x, y; };
static std::mutex gTouchLock;
static std::vector<TouchEvent> gTouches;
static int SDLCALL ownFilter(void*, SDL_Event* e) {
    if (e->type == SDL_KEYDOWN && e->key.keysym.sym == SDLK_F11 && platform::traits().window) { if (!e->key.repeat) ++winsize::asked; return 0; }
    if (!platform::traits().touch && !platform::traits().mapTap) return 1;
    if (e->type != SDL_FINGERDOWN && e->type != SDL_FINGERMOTION && e->type != SDL_FINGERUP) return 1;
    if (!platform::ownTouch(*e)) return 0;
    std::lock_guard<std::mutex> g(gTouchLock);
    gTouches.push_back({ e->type == SDL_FINGERDOWN ? 0 : e->type == SDL_FINGERMOTION ? 1 : 2, (int64_t)e->tfinger.fingerId, e->tfinger.x, e->tfinger.y });
    return 0;
}

int main(int argc, char** argv) {
    std::printf("[Rusty] version %s, commit %s, built %s\n", RUSTY_VERSION, RUSTY_GIT, __DATE__);
    bool smokeTest = false;
    bool godMode = false;
    struct StageShot { int stage; int frames; std::string path; };
    std::vector<StageShot> stageShots; // --shot-stage <map 1..20> <frames @60Hz> <out.bmp> (repeatable)
    std::string firstGame;
    std::string recordOpening;         // --record-opening <out.mkv>: whole opening at 60 Hz, 30 fps video via ffmpeg
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--record-opening") == 0 && i + 1 < argc) { recordOpening = argv[++i]; smokeTest = true; continue; }
        if (std::strcmp(argv[i], "--smoke-test") == 0) smokeTest = true;
        else if (std::strcmp(argv[i], "--game") == 0 && i + 1 < argc) firstGame = argv[++i];       // a folder in assets/games
        else if (std::strcmp(argv[i], "--god") == 0) godMode = true;
        else if (std::strcmp(argv[i], "--shot-stage") == 0 && i + 3 < argc) {
            stageShots.push_back({ std::atoi(argv[i + 1]), std::atoi(argv[i + 2]), argv[i + 3] });
            i += 3;
        }
    }
    if (!stageShots.empty()) smokeTest = true;

    if (smokeTest) {
        const char* drv = std::getenv("RUSTY_DRIVER");             // test: the real renderer of the game
        SDL_SetHint(SDL_HINT_RENDER_DRIVER, drv ? drv : "software");
    }

    platform::start();
    Uint32 initFlags = SDL_INIT_VIDEO | (smokeTest ? 0u : (SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER));
    if (SDL_Init(initFlags) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return platform::finish(1);
    }

    platform::enterDataFolder();
    const platform::Traits& machine = platform::traits();
    const bool touch = machine.touch;
    gamedir::root = machine.dataFolder;
    if (!gamedir::choose(firstGame)) std::fprintf(stderr, "no game %s\n", firstGame.c_str());
    if ((touch || machine.mapTap || machine.window) && !smokeTest) SDL_SetEventFilter(ownFilter, nullptr);

    // Crisp nearest-neighbor pixel-art scaling (true 90s 16-bit SNES/PS1 clarity!)
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");

    Uint32 winFlags = smokeTest ? (Uint32)SDL_WINDOW_HIDDEN : machine.windowFlags;
    int winW = smokeTest ? 854 : machine.windowW;
    int winH = smokeTest ? 480 : machine.windowH;

    SDL_Window* win = SDL_CreateWindow(
        gamedir::now.id.empty() ? "Rusty '94 West" : gamedir::now.title.c_str(),
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        winW, winH, winFlags
    );
    if (!win) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return platform::finish(1);
    }
    {   // window / taskbar icon: assets/rusty_icon_48.rgba (tools/build_portraits_rgba.py)
        static ImageFile ic;
        if (loadImage(machine.dataFolder + std::string("/rusty_icon_48.rgba"), ic) && ic.w <= 256 && ic.h <= 256) {
            const uint32_t iw = ic.w, ih = ic.h;
            std::vector<uint8_t>& px = ic.px;
            {
                if (SDL_Surface* s = SDL_CreateRGBSurfaceWithFormatFrom(px.data(), (int)iw, (int)ih, 32, (int)iw * 4, SDL_PIXELFORMAT_ABGR8888)) {
                    SDL_SetWindowIcon(win, s);
                    SDL_FreeSurface(s);
                }
            }
        }
    }

    Uint32 renFlags = smokeTest ? SDL_RENDERER_SOFTWARE : (SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    SDL_Renderer* ren = SDL_CreateRenderer(win, -1, renFlags);
    if (!ren) {
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!ren) {
        std::fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(win);
        SDL_Quit();
        return platform::finish(1);
    }

    if (!platform::prepareData(ren, win)) {
        SDL_Quit();
        return platform::finish(1);
    }

    std::unique_ptr<Game> owned(new Game);         // hundreds of kilobytes: too much for the stack of a console
    Game& game = *owned;
    if (touch) game.touchEnable(true);
    if (!game.init(ren, machine.dataFolder, machine.dataFolder + std::string("/cd_audio"), smokeTest)) {
        std::fprintf(stderr, "Game init failed!\n");
        if (!smokeTest) {   // an edited picture saved badly must not end in a silent exit
            const std::string msg = damagedImage.empty() ? "The game's data is incomplete: check the assets folder.\nBrakuje danych gry: sprawdz folder assets."
                                                         : "This picture cannot be read / Nie da sie odczytac obrazu:\n" + damagedImage;
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Rusty", msg.c_str(), win);
        }
        SDL_DestroyRenderer(ren);
        SDL_DestroyWindow(win);
        SDL_Quit();
        return platform::finish(1);
    }

    if (smokeTest) {
        auto snap = [&](const std::string& path) {
            int lw = 854, lh = 480;
            game.getLogicalSize(lw, lh);
            if (const char* ws = std::getenv("RUSTY_WIN")) std::sscanf(ws, "%dx%d", &lw, &lh);   // test: another window size
            SDL_SetWindowSize(win, lw, lh);
            game.render();
            if (touch) SDL_RenderSetLogicalSize(ren, 0, 0);   // the bars beside the picture too
            SDL_GetWindowSize(win, &lw, &lh);                         // it does not go below the size of the picture
            saveScreenshotBmp(ren, lw, lh, path);
        };

        if (!recordOpening.empty()) {
            // Deterministic capture for side-by-side checks against the original OP.COM recording.
            game.setAspectMode(AspectMode::CRT_4_3_BEZEL);
            game.setLang(Lang::EN);
            game.setEdition(true);
            game.setStateForTest(GameState::OPENING);
            game.setOpeningSlideForTest(0);
            int lw = 854, lh = 480;
            game.getLogicalSize(lw, lh);
            SDL_SetWindowSize(win, lw, lh);
            std::string cmd = "ffmpeg -loglevel error -y -f rawvideo -pix_fmt bgra -s " + std::to_string(lw) + "x" +
                              std::to_string(lh) + " -r 30 -i - -c:v libx264 -crf 14 -preset veryfast \"" + recordOpening + "\"";
            FILE* ff = platform::pipeTo(cmd.c_str());
            std::vector<uint8_t> px((size_t)lw * lh * 4);
            for (int f = 0; f < 60 * 400 && game.stateForTest() == GameState::OPENING; ++f) {
                game.update(1.0f / 60.0f);
                if (f % 2) continue;
                game.render();
                SDL_RenderReadPixels(ren, nullptr, SDL_PIXELFORMAT_ARGB8888, px.data(), lw * 4);
                fwrite(px.data(), 1, px.size(), ff);
            }
            platform::pipeEnd(ff);
            game.shutdown(); SDL_DestroyRenderer(ren); SDL_DestroyWindow(win); SDL_Quit();
            return platform::finish(0);
        }

        if (!stageShots.empty()) {
            game.setAspectMode(AspectMode::CRT_4_3_BEZEL);
            game.setLang(Lang::PL);
            game.setEdition(true);
            game.setGodModeForTest(godMode);
            for (const auto& sh : stageShots) {
                // 1..20 = map, 0 = Wyvern arena; negative = UI screens:
                // -1 title, -2 VS1 intro, -3 game over, -4 stage clear, -5 ending, -6 boot setup, -7 pause, -8 opening, -9 VS2 outro
                if (sh.stage == 0) game.warpToBossForTest();
                else if (sh.stage > 0) game.loadStageForTest(sh.stage);
                else if (sh.stage == -1) {
                    game.setStateForTest(GameState::TITLE);
                    if (const char* ng = std::getenv("RUSTY_NEWGAME")) {   // test: "preset,cursor"
                        int p = 1, c = 0; std::sscanf(ng, "%d,%d", &p, &c); game.openNewGameMenuForTest(p, c);
                    }
                    if (const char* mp = std::getenv("RUSTY_MENU")) game.openMenuPathForTest(mp);   // test: "row,row,...,cursor"
                }
                else if (sh.stage == -2) { game.setStateForTest(GameState::INTRO); game.setIntroPageForTest(0); }
                else if (sh.stage == -3) { game.loadStageForTest(1); game.setStateForTest(GameState::GAME_OVER); }
                else if (sh.stage == -4) { const char* cm = std::getenv("RUSTY_CLEAR_MAP"); game.loadStageForTest(cm ? std::atoi(cm) : 1); game.setStateForTest(GameState::STAGE_CLEAR); }
                else if (sh.stage == -5) game.startEndingForTest();
                else if (sh.stage == -13) game.startStaffForTest(std::getenv("RUSTY_STAFF_AT") ? (float)std::atof(std::getenv("RUSTY_STAFF_AT")) : 0.0f);   // staff roll, lines scrolled
                else if (sh.stage == -11) game.warpToStage5BossForTest();
                else if (sh.stage <= -50 && sh.stage >= -56) game.startVisualForTest(-50 - sh.stage);   // VISUAL.COM scene 0..6
                else if (sh.stage <= -20 && sh.stage >= -40) game.warpToMapBossForTest(-20 - sh.stage);
                else if (sh.stage <= -200 && sh.stage >= -210) game.startWorldMapRoundForTest(-200 - sh.stage);   // round map
                else if (sh.stage <= -341 && sh.stage >= -350) game.openSceneForTest(-340 - sh.stage);   // rest at the fire 1..4
                else if (sh.stage <= -300 && sh.stage >= -331) game.openJournalForTest((-300 - sh.stage) % 20, sh.stage > -320);   // journal: entry; from -320 on as opened in the menu
                else if (sh.stage <= -100) { game.startEndingForTest(); game.setCutscenePageForTest(-100 - sh.stage); }
                else if (sh.stage == -6) { game.setStateForTest(GameState::BOOT_SETUP); if (const char* mp = std::getenv("RUSTY_MENU")) game.openMenuPathForTest(mp); }
                else if (sh.stage == -7) { game.loadStageForTest(1); game.setStateForTest(GameState::PAUSED); if (const char* mp = std::getenv("RUSTY_MENU")) game.openMenuPathForTest(mp); }
                else if (sh.stage == -8) {   // RUSTY_OPENING_SLIDE: start at that slide (timer 2 s)
                    game.setStateForTest(GameState::OPENING);
                    game.setOpeningSlideForTest(std::getenv("RUSTY_OPENING_SLIDE") ? std::atoi(std::getenv("RUSTY_OPENING_SLIDE")) : 0);
                }
                else if (sh.stage == -10) game.startVictoryForTest();
                else if (sh.stage == -9) { game.setStateForTest(GameState::OUTRO_VS2); game.setOutroPageForTest(0); }
                else if (sh.stage == -12) game.setStateForTest(GameState::BOOT_ULTIMACHIP);
                else if (sh.stage == -14) game.setStateForTest(GameState::BOOT_DISCLAIMER);
                else if (sh.stage == -19) game.setStateForTest(GameState::BOOT_COPYRIGHT);
                else if (sh.stage == -16) game.setStateForTest(GameState::BOOT_NIGHTWICK);
                else if (sh.stage == -17) game.setStateForTest(GameState::BOOT_WESTGATE);
                else if (sh.stage == -42 || sh.stage == -43) game.startShow(sh.stage == -42 ? "OP" : "ED");      // the scenes of another game
                else if (sh.stage == -41) game.chooseHeroine();
                else if (sh.stage == -18) game.setStateForTest(GameState::BOOT_LOGO);
                else if (sh.stage == -15) {   // test: RUSTY_SOUNDTEST="track,mode" (mode 0 FM, 1 CD, 2 UltimaChip R)
                    int tr = 5, md = 2;
                    if (const char* st = std::getenv("RUSTY_SOUNDTEST")) std::sscanf(st, "%d,%d", &tr, &md);
                    game.soundTestForTest(tr, md);
                }
                if (const char* ed = std::getenv("RUSTY_WEST")) game.setEdition(std::atoi(ed) != 0);   // test: edition
                if (const char* lg = std::getenv("RUSTY_LANG")) game.setLang((Lang)(std::atoi(lg) % 3));   // test: 0 English, 1 Polish, 2 Japanese
                if (const char* am = std::getenv("RUSTY_AUDIOMODE")) game.audioModeForTest(std::atoi(am));   // test: 0 FM, 1 CD, 2 UltimaChip R
                if (std::getenv("RUSTY_GOD")) game.setGodModeForTest(true);   // test: no damage
                game.seedJoRng(std::getenv("RUSTY_JORNG"));   // test: the DIAG.RNG state of the recording
                if (std::getenv("RUSTY_ORIGCAM")) game.setOrigCamForTest(true);   // test: spawn windows on JO's scroll (DIAG compare)
                if (const char* rs = std::getenv("RUSTY_RESPAWN")) game.setRespawnForTest(std::atoi(rs) != 0);
                if (const char* wl = std::getenv("RUSTY_WHIPLV")) game.setWhipLevelForTest(std::atoi(wl));   // test: level of the whip
                if (const char* it = std::getenv("RUSTY_ITEMS")) {   // test: "hearts,sub,owl,keys"
                    int a = 0, b = 0, c = 0, d = 0; std::sscanf(it, "%d,%d,%d,%d", &a, &b, &c, &d); game.setItemsForTest(a, b, c, d);
                }
                if (const char* pk = std::getenv("RUSTY_PICK")) game.pickupForTest(std::atoi(pk));   // test: an item of this kind on Rusty
                const int warpFrame = std::getenv("RUSTY_WARP_FRAME") ? std::atoi(std::getenv("RUSTY_WARP_FRAME")) : 0;
                auto doWarp = [&]() {
                    if (const char* w = std::getenv("RUSTY_WARP")) {   // "x,y" in map pixels (RUSTY_WARP_FRAME: at frame N)
                        float wx = 0, wy = 0;
                        if (std::sscanf(w, "%f,%f", &wx, &wy) == 2) game.warpPlayerForTest(wx, wy);
                    }
                };
                if (warpFrame <= 0) doWarp();
                if (const char* jw = std::getenv("RUSTY_JOWARP")) {   // test: "scroll column,row,screen column,row"
                    int a = 0, b = 0, c = 0, d = 0;
                    if (std::sscanf(jw, "%d,%d,%d,%d", &a, &b, &c, &d) == 4) {
                        game.joWarpForTest(a, b, c, d);
                    }
                }
                if (const char* ba = std::getenv("RUSTY_BOSSAT")) {   // test: "x,y,right,ticks" (tools/re/diag/bossdiff.py)
                    float bx = 0, by = 0; int br = 1, bt = 0;
                    if (std::sscanf(ba, "%f,%f,%d,%d", &bx, &by, &br, &bt) >= 2) game.startBossForTest(bx, by, br != 0, bt);
                }
                if (std::getenv("RUSTY_RINGSCAN")) { game.ringScanForTest(true); game.ringScanForTest(false); }   // test: whip ring reach
                const char* ce = std::getenv("RUSTY_CONFIRM_EVERY");   // test: press Return every N frames
                const int confirmEvery = ce ? std::atoi(ce) : 0;
                const char* ka = std::getenv("RUSTY_KILL_AT");          // test: kill the boss at frame N
                const int killAt = ka ? std::atoi(ka) : -1;
                // test: RUSTY_HOLD = held-key mask, RUSTY_WHIP_AT = "f1,f2,..", RUSTY_SNAPS = "f1,f2,.." extra shots
                auto parseList = [](const char* v) { std::vector<int> o; if (v) { const char* p = v; while (*p) { o.push_back(std::atoi(p)); while (*p && *p != ',') ++p; if (*p) ++p; } } return o; };
                const std::vector<int> whipAt = parseList(std::getenv("RUSTY_WHIP_AT"));
                const std::vector<int> subAt = parseList(std::getenv("RUSTY_SUB_AT"));   // test: sub-weapon at frames
                const std::vector<int> jumpAt = parseList(std::getenv("RUSTY_JUMP_AT"));   // test: jump at frames
                const std::vector<int> dashAt = parseList(std::getenv("RUSTY_DASH_AT"));   // test: backdash at frames
                const std::vector<int> flowAt = parseList(std::getenv("RUSTY_FLOW_AT"));
                const std::vector<int> snapsAt = parseList(std::getenv("RUSTY_SNAPS"));
                if (const char* as = std::getenv("RUSTY_ASPECT")) game.setAspectMode(std::atoi(as) ? AspectMode::WIDE_FILL : AspectMode::CRT_4_3_BEZEL);
                if (const char* h = std::getenv("RUSTY_HOLD")) game.setTestHoldForTest(std::atoi(h));
                const char* hf = std::getenv("RUSTY_HOLD_FROM");   // test: start holding RUSTY_HOLD only from frame N
                const int holdFrom = hf ? std::atoi(hf) : 0;
                const int holdMask = std::getenv("RUSTY_HOLD") ? std::atoi(std::getenv("RUSTY_HOLD")) : 0;
                if (holdFrom > 0) game.setTestHoldForTest(0);
                const std::vector<int> upAt = parseList(std::getenv("RUSTY_UP_AT"));       // test: a short press of UP at frames
                // test: RUSTY_TICKMODE = one 14.1 Hz logic tick per frame; RUSTY_DEMO = JO demo-format input (DIAG.IN:
                // a nonzero key byte is one tick, 00 n = n idle ticks, FF = end; 1 up 2 down 4 left 8 right 0x10 jump
                // 0x20 attack); RUSTY_DEMO_FROM = frame the script starts; RUSTY_OBJLOG = per-tick state log.
                const bool tickMode = std::getenv("RUSTY_TICKMODE") != nullptr;
                game.setTickModeForTest(tickMode);
                std::vector<uint8_t> demoKeys;   // expanded: one byte per tick
                if (const char* dm = std::getenv("RUSTY_DEMO")) {
                    if (std::FILE* df = std::fopen(dm, "rb")) {
                        int c;
                        while ((c = std::fgetc(df)) != EOF && c != 0xFF) {
                            if (c == 0) { int n = std::fgetc(df); if (n == EOF) break; demoKeys.insert(demoKeys.end(), (size_t)n, (uint8_t)0); }
                            else demoKeys.push_back((uint8_t)c);
                        }
                        std::fclose(df);
                    }
                }
                const int demoFrom = std::getenv("RUSTY_DEMO_FROM") ? std::atoi(std::getenv("RUSTY_DEMO_FROM")) : 0;
                std::FILE* objLog = std::getenv("RUSTY_OBJLOG") ? std::fopen(std::getenv("RUSTY_OBJLOG"), "w") : nullptr;
                uint8_t demoPrev = 0;
                std::vector<uint8_t> rngRec;   // test: RUSTY_JORNGFILE = DIAG.RNG, RUSTY_JORNGFROM = its record of frame 0 (star fields draw too)
                if (const char* rf = std::getenv("RUSTY_JORNGFILE")) if (std::FILE* f = std::fopen(rf, "rb")) { int c; while ((c = std::fgetc(f)) != EOF) rngRec.push_back((uint8_t)c); std::fclose(f); }
                const int rngFrom = std::getenv("RUSTY_JORNGFROM") ? std::atoi(std::getenv("RUSTY_JORNGFROM")) : 0;
                const bool perf = std::getenv("RUSTY_PERF") != nullptr;   // test: draw every frame, print the CPU time of update / render
                std::vector<double> perfU, perfR;
                const int drawEvery = std::getenv("RUSTY_DRAW_EVERY") ? std::atoi(std::getenv("RUSTY_DRAW_EVERY")) : 0;   // test: a picture every n frames, for RUSTY_UNSEEN
                for (int i = 0; i < sh.frames; ++i) {
                    if (const size_t ro = (size_t)(rngFrom + i) * 16; ro + 16 <= rngRec.size()) {
                        char hx[33]; for (int k = 0; k < 16; ++k) std::snprintf(hx + k * 2, 3, "%02x", rngRec[ro + k]);
                        game.seedJoRng(hx);
                    }
                    if (std::getenv("RUSTY_VITKEEP")) game.refillVitalityForTest();   // test: as DIAG -DGOD
                    if (objLog) game.objLogForTest(objLog, i);   // state after i ticks, before tick i's keys
                    if (!demoKeys.empty() && i >= demoFrom) {
                        const size_t k = (size_t)(i - demoFrom);
                        const uint8_t key = k < demoKeys.size() ? demoKeys[k] : 0;
                        game.setTestHoldForTest(((key & 1) ? 4 : 0) | ((key & 2) ? 8 : 0) | ((key & 4) ? 1 : 0) | ((key & 8) ? 2 : 0));
                        if ((key & 0x10) && !(demoPrev & 0x10)) game.jumpForTest();
                        if ((key & 0x20) && !(demoPrev & 0x20)) game.whipForTest();
                        demoPrev = key;
                    }
                    for (int f : whipAt) if (f == i) game.whipForTest();
                    for (int f : subAt) if (f == i) game.subForTest();
                    for (int f : jumpAt) if (f == i) game.jumpForTest();
                    for (int f : dashAt) if (f == i) game.dashForTest();
                    for (int f : upAt) { if (f == i) game.setTestHoldForTest(holdMask | 4); if (f + 4 == i) game.setTestHoldForTest(holdMask); }
                    if (warpFrame > 0 && i == warpFrame) doWarp();
                    if (holdFrom > 0 && i == holdFrom) game.setTestHoldForTest(holdMask);
                    if (const char* hu = std::getenv("RUSTY_HOLD_UNTIL")) if (i == std::atoi(hu)) game.setTestHoldForTest(0);   // test: release at frame N
                    if (const char* te = std::getenv("RUSTY_TRACE_EVERY"); te && std::atoi(te) > 0 && i % std::atoi(te) == 0) game.traceForTest(i);
                    for (int f : snapsAt) if (f == i) snap(sh.path + "_" + std::to_string(i) + ".bmp");
                    for (int f : flowAt) if (f == i) game.flowDumpForTest();   // test: RUSTY_FLOW_AT = "f1,f2,.."
                    if (i == killAt) game.killBossForTest();
                    if (const char* tn = std::getenv("RUSTY_TONES_AT")) if (i == std::atoi(tn)) game.switchTonesForTest();
                    if (const char* rl = std::getenv("RUSTY_RELOAD_AT"); rl && i == std::atoi(rl)) {   // test: the same map loaded again (new game)
                        game.mapStateForTest(i); game.loadStageForTest(sh.stage); game.mapStateForTest(i);
                    }
                    if (const char* ms = std::getenv("RUSTY_MAPSTATE_AT"); ms && i == std::atoi(ms)) game.mapStateForTest(i);
                    if (const char* oa = std::getenv("RUSTY_ORB_AT"); oa && i >= std::atoi(oa)) game.touchOrbForTest();   // test: stand in the orb
                    if (const char* ra = std::getenv("RUSTY_RESPAWN_AT"); ra && i == std::atoi(ra)) game.reloadAfterDeathForTest();   // test: life loss
                    if (const char* st = std::getenv("RUSTY_STAND")) game.standForTest(i, (uint32_t)std::atoi(st));
                    if (const char* br = std::getenv("RUSTY_BOSSRUSH")) game.bossRushForTest(std::atoi(br), i);   // test: 0 whip, 1..3 sub-weapon, 9 owl
                    if (std::getenv("RUSTY_CAMPAIGN")) game.campaignForTest(i);
                    if (const char* mk = std::getenv("RUSTY_MONKEY")) {   // test: a seed; random keys, and now and then another place of the map (tools/test_monkey.py)
                        static uint32_t r = (uint32_t)std::atoi(mk) * 2654435761u + 1;
                        auto pick = [&](int n) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return (int)(r % (uint32_t)n); };
                        static int until = 0;
                        if (i >= until) { static const int kHold[12] = { 2, 2, 2, 18, 18, 1, 17, 4, 8, 10, 6, 0 }; game.setTestHoldForTest(kHold[pick(12)]); until = i + 5 + pick(50); }
                        if (!pick(25)) game.jumpForTest();
                        if (!pick(20)) game.whipForTest();
                        if (!pick(60)) game.subForTest();
                        if (!pick(90)) game.dashForTest();
                        if (!pick(400)) game.giveForTest(pick(14));
                        if (!pick(300)) game.monkeyWarpForTest((uint32_t)pick(1 << 30));
                        if (!pick(2500) && game.playingForTest()) game.bossRushForTest(0, 5);   // the boss of this map
                        if (!pick(game.playingForTest() ? 200 : 12)) {
                            static const SDL_Scancode kKeys[16] = { SDL_SCANCODE_RETURN, SDL_SCANCODE_RETURN, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_TAB,
                                SDL_SCANCODE_F2, SDL_SCANCODE_F3, SDL_SCANCODE_F4, SDL_SCANCODE_F5, SDL_SCANCODE_F6, SDL_SCANCODE_F7, SDL_SCANCODE_F9, SDL_SCANCODE_SPACE };
                            SDL_Event ev{}; ev.type = SDL_KEYDOWN; ev.key.keysym.scancode = kKeys[pick(16)]; ev.key.keysym.sym = SDL_GetKeyFromScancode(ev.key.keysym.scancode);
                            if (std::getenv("RUSTY_MONKEYLOG")) { std::printf("[monkey] %d %s in %s\n", i, SDL_GetScancodeName(ev.key.keysym.scancode), game.screenForTest().c_str()); std::fflush(stdout); }
                            game.handleEvent(ev);
                        }
                        if (game.shouldQuit()) break;
                        if (!game.placedForTest()) { std::printf("[monkey] %d Rusty is nowhere\n", i); return 9; }
                    }
                    if (const char* ls = std::getenv("RUSTY_LOADSLOT_AT"); ls && i == std::atoi(ls)) game.loadSlotForTest();   // test: slot 0 as it is in RUSTY_SAVE
                    if (const char* ml = std::getenv("RUSTY_MENULOAD_AT"); ml && i == std::atoi(ml)) game.menuLoadForTest(std::strchr(ml, ',') ? std::atoi(std::strchr(ml, ',') + 1) : 0);   // "frame,0 checkpoint / 1 whole map"
                    if (const char* rs = std::getenv("RUSTY_ROUNDSAVE_AT"); rs && i == std::atoi(rs)) game.roundSaveForTest();
                    if (const char* sl = std::getenv("RUSTY_SAVELOAD_AT"); sl && i == std::atoi(sl)) game.saveLoadForTest();
                    if (const char* ke = std::getenv("RUSTY_KILL_ENEMIES_AT"); ke && i == std::atoi(ke)) game.killOrigEnemiesForTest();
                    if (const char* dp = std::getenv("RUSTY_DROP_ON_PLAT_AT"); dp && i == std::atoi(dp)) game.dropOnPlatformForTest();
                    if (const char* bk = std::getenv("RUSTY_BELTKEY_AT"))   // test: "f1,f2,.." key on the nearest belt
                        for (const char* p = bk; p && *p; p = std::strchr(p, ',') ? std::strchr(p, ',') + 1 : nullptr)
                            if (std::atoi(p) == i) game.beltKeyForTest();
                    if (const char* pa = std::getenv("RUSTY_PAUSE_AT")) if (i == std::atoi(pa)) game.setStateForTest(GameState::PAUSED);   // test: the pause menu over the game (tools/test_pause.py)
                    if (const char* ca = std::getenv("RUSTY_CONTINUE_AT")) if (i == std::atoi(ca)) game.continueForTest();
                    if (const char* ds = std::getenv("RUSTY_DRAWS"); ds && i == 5) game.drawStatForTest(std::atoi(ds));
                    if (const char* cv = std::getenv("RUSTY_CANDLE"))
                        for (const char* q = cv; *q; ) {
                            char* e1; const int f = (int)std::strtol(q, &e1, 10); const int x = *e1 == ':' ? (int)std::strtol(e1 + 1, &e1, 10) : 0;
                            if (i == f) game.candleForTest((float)x);
                            q = *e1 ? e1 + 1 : e1;
                        }
                    if (const char* gv = std::getenv("RUSTY_GIVE"))   // test: "frame:kind,..", the state before and 40 frames after
                        for (const char* q = gv; *q; ) {
                            char* e1; const int f = (int)std::strtol(q, &e1, 10); const int k = *e1 == ':' ? (int)std::strtol(e1 + 1, &e1, 10) : 0;
                            char tag[32]; std::snprintf(tag, sizeof(tag), "kind %d", k);
                            if (i == f) { game.hurtForTest(3, 100); game.stateForTest((std::string("before ") + tag).c_str()); game.giveForTest(k); }
                            if (i == f + 40) game.stateForTest((std::string("after ") + tag).c_str());
                            q = *e1 ? e1 + 1 : e1;
                        }
                    if (const char* st = std::getenv("RUSTY_STATE_EVERY")) if (i % std::max(1, std::atoi(st)) == 0) game.stateForTest(std::to_string(i).c_str());
                    if (const char* da = std::getenv("RUSTY_DIE_AT")) if (i == std::atoi(da)) game.dieForTest();   // test: Rusty falls at frame N
                    if (const char* ka = std::getenv("RUSTY_KILL_AT")) if (i == std::atoi(ka)) game.killAllForTest();   // test: every monster and crate bursts
                    if (const char* ca = std::getenv("RUSTY_CLEAR_AT")) if (i == std::atoi(ca)) game.setStateForTest(GameState::STAGE_CLEAR);   // test: stage clear at frame N
                    if (const char* ks = std::getenv("RUSTY_KEYS")) {   // test: "frame:scancode,..." real key presses
                        for (const char* p = ks; p && *p;) {
                            int fr = 0, scn = 0;
                            if (std::sscanf(p, "%d:%d", &fr, &scn) == 2 && fr == i) {
                                SDL_Event ev{}; ev.type = SDL_KEYDOWN; ev.key.keysym.scancode = (SDL_Scancode)scn;
                                ev.key.keysym.sym = SDL_GetKeyFromScancode((SDL_Scancode)scn);
                                game.handleEvent(ev);
                            }
                            p = std::strchr(p, ','); if (p) ++p;
                        }
                    }
                    if (const char* sb = std::getenv("RUSTY_SFXBURST"); sb && i >= std::atoi(sb) && i < std::atoi(sb) + 60 && i % 6 == 0) game.sfxBurstForTest();
                    if (sh.stage == -15 || std::getenv("RUSTY_PUMP")) game.audioPumpForTest(800);   // headless: render the music so the bars move
                    if (std::getenv("RUSTY_SCREENS")) { static std::string was; if (const std::string now = game.screenForTest(); now != was) std::printf("[Screen] %d %s\n", i, (was = now).c_str()); }   // test: tools/test_ok_back.py
                    if (const char* pt = std::getenv("RUSTY_PADTEST"))   // test: "frame:b:button,frame:x:value,frame:k:0": pad button, stick sideways / up-down (y), the phone's back
                        for (const char* p = pt; p && *p;) {
                            int fr, v; char k;
                            if (std::sscanf(p, "%d:%c:%d", &fr, &k, &v) == 3 && fr == i) {
                                SDL_Event ev{};
                                if (k == 'b' || k == 'u') { ev.type = k == 'b' ? SDL_CONTROLLERBUTTONDOWN : SDL_CONTROLLERBUTTONUP; ev.cbutton.which = 999; ev.cbutton.button = (Uint8)v; }
                                else if (k == 'k') { ev.type = SDL_KEYDOWN; ev.key.keysym.sym = SDLK_AC_BACK; }
                                else { ev.type = SDL_CONTROLLERAXISMOTION; ev.caxis.which = 999; ev.caxis.axis = k == 'x' ? SDL_CONTROLLER_AXIS_LEFTX : SDL_CONTROLLER_AXIS_LEFTY; ev.caxis.value = (Sint16)v; }
                                game.handleEvent(ev);
                                if (game.shouldQuit()) { std::printf("[PadTest] quit at %d\n", i); break; }
                            }
                            p = std::strchr(p, ','); if (p) ++p;
                        }
                    if (touch) {   // test: RUSTY_TOUCHES = "frame:type:id:x:y,.." fingers, x and y of the window (0..1)
                        int ow = 0, oh = 0; SDL_GetRendererOutputSize(ren, &ow, &oh);
                        for (const char* p = std::getenv("RUSTY_TOUCHES"); p && *p; p = std::strchr(p, ',') ? std::strchr(p, ',') + 1 : nullptr) {
                            int fr = 0, ty = 0, id = 0; float tx = 0, ty2 = 0;
                            if (std::sscanf(p, "%d:%d:%d:%f:%f", &fr, &ty, &id, &tx, &ty2) == 5 && fr == i) game.touchFinger(ty, id, tx * ow, ty2 * oh);
                        }
                        if (const char* te = std::getenv("RUSTY_TOUCH_EDIT")) if (i == std::atoi(te)) game.touchEditForTest();
                        game.touchPump(1.0f / 60.0f);
                    }
                    const Uint64 pt0 = perf ? SDL_GetPerformanceCounter() : 0;
                    game.update(tickMode ? (1.0f / 14.1f) * 1.00001f : 1.0f / 60.0f);
                    if (const char* tw = std::getenv("RUSTY_TWEEN")) game.setTween((float)std::atof(tw));   // test: pictures between two steps
                    if (const char* hz = std::getenv("RUSTY_HZ")) {   // test: what a display of so many Hz shows during this step
                        const double f = std::atof(hz) / 60.0;
                        for (long k = (long)std::ceil(i * f - 1e-9); k < (i + 1) * f - 1e-9; ++k) game.tweenLogForTest((float)(k / f - i));
                    }
                    if (drawEvery > 0 && i % drawEvery == 0) game.render();
                    if (perf) {
                        const Uint64 pt1 = SDL_GetPerformanceCounter();
                        game.render(); SDL_RenderFlush(ren);
                        const double fq = (double)SDL_GetPerformanceFrequency();
                        perfU.push_back(1000.0 * (pt1 - pt0) / fq); perfR.push_back(1000.0 * (SDL_GetPerformanceCounter() - pt1) / fq);
                        SDL_RenderPresent(ren);
                    }
                    if ((confirmEvery > 0 && i % confirmEvery == confirmEvery - 1) || (std::getenv("RUSTY_CAMPAIGN") && !game.playingForTest() && i % 60 == 59) ||
                        (std::getenv("RUSTY_AUTOTALK") && game.talkingForTest() && !game.pausedForTest() && i % 20 == 19)) {   // test: confirm only in talks
                        SDL_Event ev{}; ev.type = SDL_KEYDOWN; ev.key.keysym.sym = SDLK_RETURN; ev.key.keysym.scancode = SDL_SCANCODE_RETURN;
                        if (game.visualForTest()) { ev.key.keysym.sym = SDLK_BACKSPACE; ev.key.keysym.scancode = SDL_SCANCODE_BACKSPACE; }   // a scene is skipped
                        if (std::getenv("RUSTY_PAGEKEY")) { ev.key.keysym.sym = SDLK_a; ev.key.keysym.scancode = SDL_SCANCODE_A; }   // test: the jump key, pages without skipping
                        game.handleEvent(ev);
                    }
                }
                if (perf && std::getenv("RUSTY_PERF_OVER"))                          // test: every frame dearer than so many ms
                    for (size_t k = 30; k < perfR.size(); ++k) if (perfR[k] > std::atof(std::getenv("RUSTY_PERF_OVER"))) std::printf("[Slow] %d %.1f\n", (int)k, perfR[k]);
                if (perf && perfU.size() > 40) {   // the first 30 frames load and upload
                    auto stat = [](std::vector<double> v, double& avg, double& p99, double& mx, int& at) {
                        const auto it = std::max_element(v.begin() + 30, v.end()); at = (int)(it - v.begin()); mx = *it;
                        v.erase(v.begin(), v.begin() + 30); avg = 0; for (double d : v) avg += d; avg /= v.size();
                        std::sort(v.begin(), v.end()); p99 = v[v.size() * 99 / 100]; };
                    double ua, u9, um, ra, r9, rm; int uk, rk; stat(perfU, ua, u9, um, uk); stat(perfR, ra, r9, rm, rk);
                    double cpu, ram = 0; { float mb = 0; platform::usage(cpu, mb); ram = mb; }
                    std::printf("[Perf] stage %d update %.2f p99 %.2f max %.2f@%d | render %.2f p99 %.2f max %.2f@%d ms | first %.0f | ram %.0f MB | capes painted %d\n",
                                sh.stage, ua, u9, um, uk, ra, r9, rm, rk, perfR[0], ram, game.capePaints_);
                }
                if (objLog) std::fclose(objLog);
                if (std::getenv("RUSTY_DBG")) game.debugDumpForTest();
                if (std::getenv("RUSTY_FLOW")) game.flowDumpForTest();
                if (std::getenv("RUSTY_ITEMS")) game.itemsDumpForTest();
                snap(sh.path);
            }
            game.shutdown();
            SDL_DestroyRenderer(ren);
            SDL_DestroyWindow(win);
            SDL_Quit();
            return platform::finish(0);
        }

        // 0. Pre-Logo Boot Setup Menu (Soundtrack + Visual Style + Language)
        game.setAspectMode(AspectMode::CRT_4_3_BEZEL);
        game.setLang(Lang::PL);
        game.setEdition(true);
        game.setStateForTest(GameState::BOOT_SETUP);
        snap("extracted/preview_west/shot_00_boot_setup.bmp");

        // 1. Real CLABLOGO.EXE Boot Logo with PC-98 Horizontal Sine-Wave Ripple + Jingle -> PCM!
        game.setStateForTest(GameState::BOOT_LOGO);
        for (int i = 0; i < 36; ++i) game.update(1.0f / 60.0f);
        snap("extracted/preview_west/shot_00_clab_wave.bmp");

        // 2. Polish Translated Intro Story Card (OP_07)
        game.setStateForTest(GameState::OPENING);
        game.setOpeningSlideForTest(2);
        for (int i = 0; i < 40; ++i) game.update(1.0f / 60.0f);
        snap("extracted/preview_west/shot_02_intro_pl_card.bmp");

        // 3. Title Screen with Save/Load Slots + 20-Map Select + Optional Boss Checkpoints!
        game.setStateForTest(GameState::TITLE);
        snap("extracted/preview_west/shot_01_title_saves_stages.bmp");

        // 4. Map 2 (Zero Invisible Walls!) & Ending Scene (ED07) dynamically loaded & Westernized!
        game.loadStageForTest(2);
        for (int i = 0; i < 12; ++i) game.update(1.0f / 60.0f);
        snap("extracted/preview_west/shot_07_map02_fixed.bmp");

        game.loadStageForTest(20);
        for (int i = 0; i < 10; ++i) game.update(1.0f / 60.0f);
        snap("extracted/preview_west/shot_08_map20_final.bmp");

        game.startEndingForTest();
        snap("extracted/preview_west/shot_09_ending_ed01.bmp");

        game.shutdown();
        SDL_DestroyRenderer(ren);
        SDL_DestroyWindow(win);
        SDL_Quit();
        return platform::finish(0);
    }

    // Fixed-timestep 60 Hz main loop (true Castlevania: Dracula X SNES smoothness!)
    constexpr double STEP = 1.0 / 60.0;
    Uint64 prev = SDL_GetPerformanceCounter();
    double freq = (double)SDL_GetPerformanceFrequency();
    double accum = 0.0, behind = 0.0;
    double statT = 0.0, statWork = 0.0, statWorst = 0.0, cpuPrev = 0.0;
    int statN = 0;
    { float mb; platform::usage(cpuPrev, mb); }

    platform::run([&] {
        if (const char* sw = std::getenv("RUSTY_SWAP")) {          // test: "60:totsugeki": after so many frames that game is chosen
            static int left = std::atoi(sw);
            if (--left == 0) if (const char* id = std::strchr(sw, ':'); id && gamedir::now.id != id + 1) game.changeGame(id + 1);
            if (left == -60) { std::printf("[Swap] in \"%s\"\n", gamedir::now.id.c_str()); return false; }
        }
        if (game.shouldQuit()) return false;
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            game.handleEvent(e);
        }
        winsize::serve(win);
        if (touch || machine.mapTap) {
            std::vector<TouchEvent> t;
            { std::lock_guard<std::mutex> g(gTouchLock); t.swap(gTouches); }
            int ow = 0, oh = 0; SDL_GetRendererOutputSize(ren, &ow, &oh);
            for (const auto& f : t) if (touch) game.touchFinger(f.type, f.id, f.x * ow, f.y * oh); else game.mapTap(f.x * ow, f.y * oh);
        }

        Uint64 now = SDL_GetPerformanceCounter();
        double dt = (double)(now - prev) / freq;
        prev = now;
        statT += dt; statWorst = std::max(statWorst, dt); ++statN;
        if (statT >= 0.5) {   // F10 overlay
            Game::FrameStats fs;
            double cpu; platform::usage(cpu, fs.ramMb);
            fs.fps = (float)(statN / statT); fs.frameMs = (float)(1000.0 * statT / statN); fs.worstMs = (float)(1000.0 * statWorst);
            fs.workMs = (float)(1000.0 * statWork / statN); fs.cpuPct = (float)(100.0 * (cpu - cpuPrev) / statT);   // of one core
            game.setFrameStats(fs);
            if (std::getenv("RUSTY_STATLOG")) {   // test: the overlay's numbers in the log
                std::printf("[Stats] fps=%.1f frame=%.2f worst=%.2f work=%.2f cpu=%.0f ram=%.0f\n", fs.fps, fs.frameMs, fs.worstMs, fs.workMs, fs.cpuPct, fs.ramMb);
                std::fflush(stdout);
            }
            cpuPrev = cpu; statT = statWork = statWorst = 0.0; statN = 0;
        }
        const double raw = dt;
        if (dt > 0.08) dt = 0.08;
        // VSync snap: a frame time within 7 % of 1/2, 1, 2 or 3 steps is taken as exactly that. The measured time
        // jitters around 16.7 ms (and a 59.94 Hz display runs 0.1 % slow), so without this the fixed 60 Hz step
        // now and then gives a frame 0 or 2 updates: a periodic hitch most visible on slow movers (the stompers).
        for (double k : { 0.5, 1.0, 2.0, 3.0 })
            if (std::fabs(dt - k * STEP) < 0.07 * STEP) { dt = k * STEP; break; }
        game.touchPump((float)dt);
        if (machine.steadyFrames) {
            // One picture = one step; a second step only when the game is really behind, by more than the queue of the
            // card can hide. Measured time gave a picture 0 or 2 steps now and then: a jerk at a full 60 FPS.
            behind = raw > 0.25 ? 0.0 : std::clamp((behind + raw - STEP) * 0.995, -STEP, 6.0 * STEP);
            accum = STEP;
            for (int extra = 0; behind > 2.5 * STEP && extra < 3; ++extra) { accum += STEP; behind -= STEP; }
        } else accum += dt;

        while (accum >= STEP * 0.999999) {
            game.update((float)STEP);
            accum -= STEP;
        }

        // above 60 Hz (more refreshes than steps) the picture is drawn between the last two steps
        game.setTween(!machine.steadyFrames && dt < 0.9 * STEP ? (float)(accum / STEP) : 1.0f);
        game.render();
        const double work = (double)(SDL_GetPerformanceCounter() - now) / freq;   // update + render, without the VSync wait
        statWork += work; platform::worked(work);
        SDL_RenderPresent(ren);
        return true;
    });

    // another game was chosen: everything of this one is put away first, then the program starts again with the other
    const std::string* other = game.otherGame();
    const std::string next = other ? *other : std::string();
    const bool again = other != nullptr;
    game.shutdown();
    owned.reset();
    userfile::flush();
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    if (again) return platform::finish(machine.startAgain(next.c_str()));
    return platform::finish(0);
}
