#pragma once
#include <SDL.h>
#include <atomic>
#include <memory>
#include "brr.h"
#include "snes_sfx.h"
struct OggStream;   // ogg_vorbis.h
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <vector>
#include "platform.h"
#include "limiter.h"

enum class TrackId {
    NONE = 0,
    TITLE,        // OST: Rusty (Title) -> PMD: MU02.M2 (OP.COM sb.asm, act 2 + title screen)
    INTRO,        // OST: Blood Soon Castle (Intro) -> CD: Blood Soon Castle.wav | PMD: MUSS.M2 (OP.COM sa.asm, act 1)
    WORLD_MAP,    // OST: The World (Map) -> PMD: ALLMAP.M2
    STAGE1,       // OST: Queen in the Dark Night (Round 1) -> CD: Dark Night.wav | PMD: ROUND1.M2
    STAGE2,       // Round 2 -> PMD: ROUND2.M2
    STAGE3,       // Round 3 -> PMD: ROUND3.M2
    STAGE4,       // Round 4 -> PMD: ROUND4.M2
    STAGE5_2,     // OST: Hell's Strike (Round 5) -> CD: Hell's Strike.wav | PMD: ROUND5_2.M2
    STAGE6,       // Round 6 -> PMD: ROUND6.M2
    STAGE7,       // Round 7 -> PMD: ROUND7.M2
    STAGE8,       // Round 8 -> PMD: ROUND8.M2
    STAGE9,       // Round 9 -> PMD: ROUND9.M2
    STAGE10,      // Round 10 -> PMD: ROUND10.M2
    BOSS1,        // OST: I'll Destroy Your Mind! (Boss 1) -> CD: I'll Destroy Your Mind.wav | PMD: BOSS.M2
    BOSS2,        // OST: Rhythm of Dark (Boss 2 / Phase 2) -> CD: Rhythm of Dark.wav | PMD: BOSS2.M2
    LASTBOSS,     // Final Boss (Marquis de Monte-Carlo) -> PMD: LASTBOSS.M2
    VISUAL1,      // OST: Sadness (Visual Scene 1) -> PMD: VISUAL1.M2
    VISUAL2,      // VISUAL scene 1 (VS2, before round 3) -> PMD: VISUAL2.M2 (= _VISUAL2.M2)
    VISUAL3,      // VISUAL scene 3 (VS4, before round 7) -> PMD: _VISUAL3.M2
    VISUAL4,      // VISUAL scene 5 (VS6, before round 10) -> PMD: VISUAL4.M2 (= _VISUAL4.M2)
    VISUAL5,      // VISUAL scene 4 (VS5, before round 9) -> PMD: _VISUAL5.M2 (MUSS.M2 without voices)
    ENDING1,      // Ending Part 1 -> PMD: ENDING1.M2
    ENDING2,      // Ending Part 2 / Credits -> PMD: ENDING2.M2
    CLAB_LOGO,    // REAL embedded YM2608 OPNA FM + SSG + PPS boot jingle extracted from CLABLOGO.EXE!
    STAGE_CLEAR,  // OST: Dance Dance (Stage Clear) -> PMD: CLEAR.M2
    GAME_OVER,    // OST: Never Give Up (Game Over) -> PMD: GAMEOVER.M2
    EYECATCH,     // round-clear picture jingle (JO 0x62BF): EYECATCH.M2 + EC.PPS voice through PPSDRV
    STAGE5_1,     // round5.m (ROUND5.M2): STORY5 0x970, map 6's init (map 7's loads no song, so it carries on)
    STAGE10B,     // round10b.m (ROUND10B.M2): STORY10 0x8BE, map 20's init (lastboss.m only for the fight)
    REST,         // "Embers", number 30: the journal and the camp fires. Our own tune for UltimaChip R (tools/ultimachip_r/rest.py), no PMD song
    MENU,         // "Edge of the Night", number 31: the main menu of the Western edition. Our own tune (tools/ultimachip_r/menu.py)
    HERO,         // "The Hero of Legend" by MovieMovies1, number 32: the scene before round 9 in the Western edition, with the author's consent
    ALL_CLEAR,    // OST: All Over - round 10's clear music: STORY10 has no clear.m, 0x632 loads allclear.m (ALLCLEAR.M2)
    COUNT,
    LOGO_NIGHTWICK,   // behind COUNT: no songs of the game, not in the Sound Test. The jingles of the invented Western firms
    LOGO_ULTIMACHIP,
    LOGO_WESTGATE     // (tools/ultimachip_r/jingles.py), played by UltimaChip R whatever the music mode
};

enum class SfxId {
    WHIP = 0,          // Real PC-98 PMD eff #13 (syuba)
    HIT,               // Real PC-98 PMD eff #75 (Punch)
    JUMP,              // Real PC-98 PMD eff #31 (poyon)
    SUBWEAPON,         // Real PC-98 PMD eff #14 (syu)
    MAGIC,             // Real PC-98 PMD eff #102 (Magic / Stopwatch)
    PICKUP,            // Real PC-98 PMD eff #51 (TYARIN)
    POWERUP,           // Real PC-98 PMD eff #34 (1UP)
    HURT,              // Real PC-98 PMD eff #111 (Damage 1)
    BREAK,             // Real PC-98 PMD eff #86 (Sekizou Break)
    EXPLODE,           // Real PC-98 PMD eff #61 (HADE BOMB)
    LIGHTNING,         // Real PC-98 PMD eff #54 (KAMINARI)
    LOGO_CHIME,        // Real PC-98 PMD eff #62 (JARARAN)
    ADPCM_DRUM,        // Real YM2608 ADPCM-A Bass Drum + Cymbal hit!
    CLAB_BOOT,         // Real 4-bit PCM boot jingle extracted straight from CLABLOGO.EXE!
    OP_CLIMAX_PCM,     // Real embedded 4-bit PCM sound extracted from OP.COM (0x4A40 @ 8022 Hz, Scene A9!)
    STAGE_CLEAR_VOICE, // Real PC-98 CLEAR.PPS voice (attenuated cleanly!)
    MENU_MOVE,         // Real PC-98 PMD eff #35 (PI)
    MENU_OK,           // Real PC-98 PMD eff #36 (pikon)
    RUSTY_CRASH_RING,  // GAMES.PPS #0 - JO.EXE 0x2c27 (API 0x0F dl=0): Star Ring item crash shout
    RUSTY_CRASH_SHIELD,// GAMES.PPS #1 - JO.EXE 0x2bf2 (dl=1): Shield item crash shout
    RUSTY_CRASH_TIME,  // GAMES.PPS #2 - JO.EXE 0x2ca3 (dl=2): Time-stop item crash shout
    RUSTY_DEATH,       // GAMES.PPS #3 - JO.EXE 0x3a90 (dl=3): death scream when HP [0x29e2] hits 0
    BOSS_DEATH,        // GAMES.PPS #4 @ pitch -50 (ENEMYn.COM 0x1574, dx=0xCE04): boss blow-up
    BOSS_DEATH_LOW,    // GAMES.PPS #4 @ pitch -100 (dx=0x9C04): last boss / flagged bosses
    // ---- UltimaChip R only (assets/sfx_snes, SNES Castlevania driver renders). In FM / CD mode each
    //      falls back to the original PC-98 effect it replaces (see kSfxFallback), or stays silent. ----
    EXPLODE_SMALL,     // enemy defeated            (fallback EXPLODE)
    EXPLODE_CHAIN,     // boss death chain blasts   (fallback EXPLODE)
    COLLAPSE,          // building / floor collapse (fallback EXPLODE)
    CRUMBLE,           // rubble, bridge planks     (fallback BREAK)
    THUNDER,           // scenery lightning strike  (fallback LIGHTNING)
    GATE_OPEN,         // key door unlocked         (fallback POWERUP)
    GATE_SWING,        // Stage 1 iron gate swings  (fallback POWERUP)
    BOSS_GATE,         // boss arena closes         (silent in FM / CD)
    BOSS_BLAST,        // boss defeated             (fallback EXPLODE)
    BOSS_STOMP,        // boss lands from a leap    (fallback EXPLODE)
    LAND,              // player lands from a fall  (silent in FM / CD)
    ENEMY_HURT,        // monster takes a hit       (fallback HIT)
    BOSS_HURT,         // boss takes a hit          (fallback HIT)
    // ---- Rusty's own PMD SSG effects (PMD.COM 4.3e(Rusty) table, JO API B 0x0C number; tools/render_rusty_sfx) ----
    SSG_07,            // stage clear (API B 0x05)
    SSG_0B,            // object hit (JO 0x4AC9)
    SSG_14,            // ENEMY1 wyvern beam
    SSG_15,            // ENEMY1 ground fire
    SSG_16,            // boss dying rumble (behaviour 19)
    SSG_18,            // orb hum (0x1593)
    SSG_1B,            // small object destroyed (0xA04)
    SSG_13,            // score / item / time / tally tick, dialogue letter (JO 0x4485, 0x61D6)
    SSG_1A,            // whip ring hit (JO 0x4BB5)
    SSG_20,            // heart / weapon item
    SSG_26,            // time stop tick (JO 0x4297, every 16 ticks)
    SSG_27,            // time running out (JO 0x42B7, timer <= 0x320, every 16 ticks)
    SSG_2B,            // vitality +1 (item, tally refill)
    SSG_2D,            // extra life (item, every 100000 points: JO 0x5B54)
    SSG_1E,            // STORY6 wall drain starts pouring (0x71C..0x7A8)
    SSG_11,            // STORY5 door slams shut behind Rusty (AddDoor 0x708 / 0x72C)
    SSG_17,            // object shatters into pieces (ENEMY2 0x39F0)
    SSG_19,            // enemy shot fired (ENEMY4 0x381A)
    SSG_2C,            // ENEMY4 eye vanishes (0x9D2)
    SSG_1F,            // ENEMY5 gunner shot (0x3EC6)
    SSG_28,            // ENEMY6 ghost fades in / out (0x39E0)
    SSG_25,            // ENEMY7 swordsman sword wave (0x34C0)
    SSG_12,            // crate 0x0E lands hard (ENEMYn 0x10D0)
    SSG_21,            // ENEMY3 boss throws two 0x31 (0x3ADA)
    SSG_0D,            // ENEMY4 boss ball 0x31 bounces (0x3CBC)
    SSG_1C,            // ENEMY8 dragon breathes a fireball 0x4B (0x3CFC)
    SSG_29,            // ENEMY7 flower opens (0x36AD, t 0x14)
    COLLAPSE_CRUMBLE,  // rubble steps of a map collapse: PMD eff #86 in FM / CD, the CRUMBLE sample in UltimaChip R
    // ---- UltimaChip R only: enemy death cries by family (assets/sfx_snes/DEATH_*.wav), played at a per-type pitch
    //      by Game::enemyDeathSfx; FM / CD keep the original PMD effect. ----
    DEATH_BONE, DEATH_FLESH, DEATH_BEAST, DEATH_GHOST, DEATH_FLYER, DEATH_ARMOR, DEATH_STONE, DEATH_WATER, DEATH_FIRE,
    SSG_10,            // Rusty skids when turning at speed (JO 0x2DDB, PC-98 physics option)
    // ---- port extra: a death cry per boss id 1..12 (tools/gen_boss_death_cries.py -> sfx_pc98/boss_cry_NN.wav),
    //      played over GAMES.PPS #4 in the modern presentation only ----
    BOSS_CRY_1, BOSS_CRY_2, BOSS_CRY_3, BOSS_CRY_4, BOSS_CRY_5, BOSS_CRY_6,
    BOSS_CRY_7, BOSS_CRY_8, BOSS_CRY_9, BOSS_CRY_10, BOSS_CRY_11, BOSS_CRY_12,
    BOSS_DEATH_FULL,   // GAMES.PPS #4 unpitched (ENEMY7 0x3787, dx=4): one flower of boss 7 destroyed
    // ---- UltimaChip R only (T54, picked by the user from SNES drivers): how things go to pieces, and magic; silent in FM / CD ----
    BREAK_BONES, BREAK_SKULLS, BREAK_STONE, BREAK_SPLAT, BREAK_SMASH, BOSS_RUIN_A, BOSS_RUIN_B, ICE, CHARGE,
    HISS, BREAK_GHOST, BEAST_A, BEAST_B, SPARK, KNOCK_OFF, BREAK_THING,
    LOOP_DRAG, LOOP_LIFT, LOOP_WIND, LOOP_CAVE_A, LOOP_CAVE_B,   // machines and places: runMachine, never playSfx
    BREAK_ARMOR, CLINK, PETALS_1, PETALS_2, PETALS_3, PETALS_4,
    STEP_PLATE_1, STEP_PLATE_2, STEP_PLATE_3, STEP_PLATE_4, STEP_BELT_1, STEP_BELT_2, STEP_BELT_3, STEP_BELT_4,
    STEP_LEATHER_1, STEP_LEATHER_2, STEP_LEATHER_3, STEP_LEATHER_4, STEP_GRASS_1, STEP_GRASS_2, STEP_GRASS_3, STEP_GRASS_4,
    STEP_GRAVEL_1, STEP_GRAVEL_2, STEP_GRAVEL_3, STEP_GRAVEL_4,
    STEP_CARPET_1, STEP_CARPET_2, STEP_CARPET_3, STEP_CARPET_4, STEP_WOOD_1, STEP_WOOD_2, STEP_WOOD_3, STEP_WOOD_4,
    STEP_WET_1, STEP_WET_2, STEP_WET_3, STEP_WET_4, STEP_HALL_1, STEP_HALL_2, STEP_HALL_3, STEP_HALL_4,
    CLIMB_ROPE_1, CLIMB_ROPE_2, CLIMB_ROPE_3, CLIMB_ROPE_4, CLIMB_CHAIN_1, CLIMB_CHAIN_2, CLIMB_CHAIN_3, CLIMB_CHAIN_4, CLIMB_POLE_1, CLIMB_POLE_2, CLIMB_POLE_3, CLIMB_POLE_4,
    LAND_STONE, LAND_BELT, LAND_GRASS, LAND_GRAVEL, LAND_WOOD, LAND_CARPET, CAPE_1, CAPE_2, GATE_CREAK, DOOR_KEY, SHOT_END,
    LOOP_FIRE, FIRE_POP_1, FIRE_POP_2, FIRE_POP_3, FIRE_POP_4,   // the camp fire: runMachine and playQuiet, heard in every effects mode
    WHIP_BLOCK,        // the whip meets what cannot be hurt now: a flash of invulnerability, a shell (port extra, tools/sfc_sfx/whip_block.py)
    BOOK_OPEN, BOOK_FLIP, BOOK_CLOSE,   // the journal, UltimaChip R only (paper recordings, mixed as PCM)
    LOOP_RAIN,         // rain of a scene on the road: runMachine (tools/build_rain_sound.py)
    GIANT_ROAR, GIANT_GROWL, GIANT_GLASS, GIANT_SLAM, GIANT_LASER, GIANT_FIRE, GIANT_WARP, GIANT_BOOM, GIANT_INHALE, GIANT_MOON, GIANT_SOUL,   // the last boss, UltimaChip R only (tools/build_giant_sounds.py)
    WAIL_F, HOOK_OUT, LANCE_RUSH, SPRING_DRAW, SPRING_SHOT, BLOCK_SLAM, BLAST_NEAR, BLAST_DEEP, ROCK_FALL, ROCK_BURST, ROCK_CHIP,
    GATEAU_OUT, GATEAU_IN, GATEAU_FLEE, GATEAU_KNIFE, GATEAU_SPELL, JET_FIRE,
    WATER_LEAP, DRAGON_CALL, DRAGON_SPIT, FLOWER_BURST, FLOWER_DEATH, BODY_FALL, CENTAUR_DEATH,
    IMP_DEATH, BELL_FM, BELL_STRIKE, BELL_GEARS, WING_BEAT, BAT_CRY, WRAITH_AIR, GRAVE_RISE, SPIDER_HOP, BONE_RATTLE, WATER_DRIP,   // monsters and machines silent in 1993, UltimaChip R only (tools/build_stage_sounds.py)
    SOUL_RISE, SOUL_CALL, SOUL_DIVE, SOUL_BREAK, ORB_FIRE,   // the soul of the Marquis, UltimaChip R only (tools/build_soul_sounds.py)
    COUNT
};

// One music channel for the Sound Test bars: name ("FM1", "SSG-A", "V3", "NOISE"...), the chip it belongs to,
// how many notes started on it so far (a change = a new note), whether it is sounding and its volume 0..1.
struct ChannelState {
    std::string name;
    int group = 0;
    uint32_t hits = 0;
    bool on = false;
    float vol = 1.0f;
};

class AudioEngine {
public:
    bool init(const std::string& cdAudioDir, const std::string& pc98MusicDir,
              const std::string& pc98SfxDir, bool headless = false);
    void shutdown();

    void playTrack(TrackId id, bool now = true, float level = 1.0f);   // now: at this very moment, even if the picture has to wait for the file; level: a strong song under a quiet scene
    void stopMusic();
    void fadeOutMusic(float sec);              // API A 0x13 / API B 0x09 of 1993: down to silence, then the song stops
    void changeTrack(TrackId id, float sec);   // fade the song that plays, then start the next one
    void tickMusic(float dt);                  // once a frame: runs the fades by the clock of the game
    bool musicFading() const { return fadeLen_ > 0.0f; }
    void setCdMode(bool enabled);
    bool isCdMode() const { return useCdMode_.load(); }
    bool cdJinglePlaying();   // a one-shot CD track (clear, all clear) still streaming
    // Music modes: 0 = YM2608 FM (PMD), 1 = PS1 CD audio, 2 = UltimaChip R (SVGM: original YM2608
    // stream + new S-DSP / DMG parts).
    void setMusicMode(int mode);
    void wantMusic(int mode) { setMusicMode(mode == 1 && !cdAny_ ? 2 : mode); }   // as a save or the installer says; without the CD songs UltimaChip R, whatever played before
    int musicMode() const { return ucMode_.load() ? 2 : (useCdMode_.load() ? 1 : 0); }
    bool musicThere(int mode) const { return mode == 0 || (mode == 1 ? cdAny_ : ucAny_); }   // has this game songs of that kind?
    void cycleMusicMode() { setMusicMode((musicMode() + 1) % 3); }   // FM -> CD -> UltimaChip R
    const char* musicModeShort() const { int m = musicMode(); return m == 2 ? "ULTIMACHIP R" : (m == 1 ? "CD" : "YM2608"); }
    // Sound effect engine (port option): 0 = AUTO (CD or UltimaChip R music -> S-DSP effects, PC-98 music -> PC-98 effects),
    // 1 = PC-98 (the original PMD SSG / FM effects), 2 = UltimaChip R (S-DSP; effects it lacks play the PC-98 one)
    // volumes in tenths, 10 = as mixed: music, effects, the places (wind, caves), and Rusty's own soft sounds (steps, landings, cape, grips)
    void setVolumes(int music, int sfx, int ambient, int move) { volMusic_.store(music * 0.1f); volSfx_.store(sfx * 0.1f); volAmbient_.store(ambient * 0.1f); volSoft_.store(move * 0.1f); }
    std::atomic<float> volMusic_{1.0f}, volSfx_{1.0f}, volAmbient_{1.0f}, volSoft_{1.0f};
    void setSfxMode(int m) { sfxMode_.store(m < 0 ? 0 : (m > 2 ? 2 : m)); }
    int sfxMode() const { return sfxMode_.load(); }
    bool sfxUsesUltimaChip() const { int m = sfxMode_.load(); return m == 2 || (m == 0 && musicMode() != 0); }   // nothing chosen yet: the PC-98 effects only with the PC-98 music
    bool isPlayingUltimaChipNow() const { return activeUsingSvgm_.load(); }
    void setUltimaChipDir(const std::string& d) { ucDir_ = d; }
    // Sound cores of UltimaChip R (cores/cores.h): 0 the machine's own, lighter when it cannot keep up, 1 the exact ones whatever they cost,
    // 2 the light ones. What plays starts anew.
    void setCoreChoice(int choice);
    int coreChoice() const { return coreChoice_; }
    std::string cores();
    bool isPlayingCdNow() const { return activeUsingCd_.load(); }
    bool isFallbackFm() const { return useCdMode_.load() && !activeUsingCd_.load() && currentTrack_ != TrackId::NONE; }
    TrackId currentTrack() const { return currentTrack_; }
    const char* trackName(TrackId id) const;
    const char* songName(TrackId id, bool polish) const;      // the same for the player: another game names its tunes in game.cfg (song1=FILE|name|name)
    static const char* pmdFileName(TrackId id);
    bool hasCdTrack(TrackId id) const;
    static int albumSize();
    static TrackId albumTrack(int i); // the songs in the order of the album, 0 is number 1: the list of the Sound Test
    bool hasTune(TrackId id) const;   // is there a file of this tune for the music mode in use?

    void playSfx(SfxId id, float pitchMul = 1.0f, float gain = 1.0f);
    void playOther(int n);      // effect n of the sound driver of another game (sfx_pc98/eff_NN.wav), the same in every mode
    void playQuiet(SfxId id, float gain, float pitchMul = 1.0f);   // UltimaChip R: on the voices no effect uses
    void runMachine(SfxId loop, float gain);   // UltimaChip R: call every frame while it moves
    void playVoice(int voiceId);   // Real PC-98 VOICES.PPL SSGPCM dubbing clip (0..36)!
    void stopVoice();
    // For the F10 overlay: effects sounding now, the loudest output sample of the last second (0..1, 1 = full scale)
    // and how far the limiter is pulling down (dB, 0 = untouched).
    int sfxPlaying() const { return statSfx_.load(); }
    float outputPeak() const { return statPeak_.load(); }
    float limiterDb() const { return statLimit_.load(); }
    void stopAllSfx();   // cuts every playing effect / PCM sample (PC-98 pool and S-DSP voices)
    bool isVoicePlaying() const { return voicePlaying_.load(); }
    float voiceSeconds(int voiceId);   // how long somebody really speaks in a clip (its silent tail left out), 0 = no clip
    // Live channel view of the music now playing (YM2608 FM / UltimaChip R); empty for CD audio or silence.
    void channelSnapshot(std::vector<ChannelState>& out, std::vector<std::string>& groups);
    void pumpForTest(int frames) {   // headless runs; RUSTY_PCMDUMP = file the mixed 48 kHz stereo s16 is appended to
        std::vector<int16_t> b((size_t)frames * 2); mix(b.data(), frames);
        if (const char* p = std::getenv("RUSTY_PCMDUMP")) if (std::FILE* f = std::fopen(p, "ab")) { std::fwrite(b.data(), 2, b.size(), f); std::fclose(f); }
    }
    float sfxSeconds(SfxId id) const {
        const WavData& w = sfxBanks_[(int)id];
        return w.packed.empty() ? (float)w.samples.size() / (2.0f * (float)platform::traits().soundRate) : (float)w.packed.frames / (float)w.packed.rate;
    }

private:
    struct WavData {
        std::vector<int16_t> samples;  // interleaved stereo 48kHz
        brr::Sound packed;             // or this, from the pack of a machine with little memory: unpacked while it sounds
        bool loaded = false;
        std::string filename;
    };

    struct ActiveSfx {
        int slot = -1;
        size_t cursor = 0;
        brr::Player packed;
        float gain = 0.7f;
        bool active = false;
        int prio = 0;
        bool extra = false;   // port additions (boss cries, jingles) on a channel of their own
        int fade = 0;         // > 0: cut off by another effect, this many frames of fade left
        bool cd = false;   // CD mode: the AI-restored take (sfxCdBanks_)
        bool other = false;   // slot counts in otherSfx_
    };

    static void SDLCALL audioCallback(void* userdata, Uint8* stream, int len);
    void mix(int16_t* out, int frames);
    void startPmdLocked(TrackId id);
    bool loadWavInto(const std::string& path, WavData& dst);
    bool loadSfxInto(const std::string& path, WavData& dst);   // an effect: stays packed where the pack has it so
    int readCd(int16_t* out, int frames);
    double cdStep_ = 1.0, cdPhase_ = 0.0;   // the track's own dots of time for one of the card's
    std::vector<int16_t> cdRaw_;
    int cdHeld_ = 0;
    bool resampleInto(const int16_t* src, size_t inFrames, int freq, WavData& dst);   // stereo s16 -> SR
    // PS1-style CD tracks (assets/cd_audio/*.ogg): path per track; the playing one streams from memory
    std::string cdPath_[(int)TrackId::COUNT];
    OggStream* cdStream_ = nullptr;
    TrackId cdStreamId_ = TrackId::NONE;
    bool cdStreamEnded_ = false;
    std::vector<int16_t> cdBuf_;
    int64_t cdPos_ = 0;              // frames streamed since the CD track started
    WavData clabVoiceCd_;           // CD mode: the restored C-Lab voice over the CD logo jingle
    std::vector<WavData> sfxCdBanks_;   // CD mode: restored voice effects (assets/sfx_cd, tools/restore_voices_sidon.py)
    WavData ecVoice_;                // EYECATCH.M's EC.PPS voice, laid over the CD eyecatch (tools/make_ec_voice.py)
    std::vector<float> cdOverBuf_;
    OggStream* openCdStream(TrackId id) const;   // reads the file (call outside mtx_)
    int songSource(TrackId id) const;            // 0 no file, 1 a CD song, 2 a song for UltimaChip R
    void prepareSong(TrackId id);                // its file is read by a thread of its own
    std::vector<uint8_t> takeSong();
    void dropSong();
    void startTrack(TrackId id, std::vector<uint8_t> bytes);
    SDL_Thread* songThread_ = nullptr;
    TrackId songId_ = TrackId::NONE;
    int songFrom_ = 0;
    std::string songPath_;
    std::vector<uint8_t> songRead_, songBytes_;  // of the thread; for startSvgmLocked
    std::atomic<bool> songDone_{ false };
    bool songLate_ = false;                      // the old song is over and the new one not read yet
    void installCdStreamLocked(TrackId id, OggStream* s);

struct AudioMutex {      // SDL's own: std::mutex is not to be had on every machine
    SDL_mutex* m = nullptr;
    AudioMutex() { m = SDL_CreateMutex(); }
    ~AudioMutex() { if (m) SDL_DestroyMutex(m); }
    std::atomic<int> waiting{ 0 };
    void lock() { if (!m) return; ++waiting; SDL_LockMutex(m); --waiting; }
    // for the thread of the sound: busy with a heavy song it would take the lock again before the game, which has waited for it, wakes up
    void lockLast() { for (int i = 0; i < 6 && waiting.load() > 0; ++i) SDL_Delay(1); if (m) SDL_LockMutex(m); }
    void unlock() { if (m) SDL_UnlockMutex(m); }
    bool try_lock() { return m ? (SDL_TryLockMutex(m) == 0) : true; }
};

    SDL_AudioDeviceID dev_ = 0;
    AudioMutex mtx_;
    AudioMutex sfxCmdMtx_;
    struct PendingSfxCmd {
        enum Kind : uint8_t { PLAY = 0, QUIET = 1, MACHINE = 2, OTHER = 3 } kind = PLAY;
        SfxId id = SfxId::WHIP;
        float a = 1.0f;   // pitchMul (PLAY/QUIET) or gain (MACHINE)
        float b = 1.0f;   // gain (QUIET)
    };
    std::vector<PendingSfxCmd> pendingSfx_;
    std::vector<PendingSfxCmd> drainSfx_;
    void playSfxLocked(SfxId id, float pitchMul, float gain);
    void playQuietLocked(SfxId id, float gain, float pitchMul);
    void runMachineLocked(SfxId loop, float gain);
    void drainPendingSfxLocked();
    std::atomic<bool> audioThreadPinned_{false};
    std::string pc98MusicDir_;
    std::string voicesDir_;
    WavData sfxBanks_[(int)SfxId::COUNT];
    std::vector<WavData> otherSfx_;            // effects of another game by the number its programs call them by
    void playOtherLocked(int n);
    WavData activeVoice_;
    size_t voiceCursor_ = 0;
    std::atomic<bool> voicePlaying_{false};
    std::vector<int16_t> pmdBuf_;

    TrackId currentTrack_ = TrackId::NONE;
    double musicClock_ = 0.0;                // seconds of the game, for RUSTY_MUSICLOG
    float fadeT_ = 0.0f, fadeLen_ = 0.0f;    // the running fade (main thread); 0 = none
    TrackId fadeNext_ = TrackId::NONE;       // what starts when it is over
    void endFade(bool snap);
    std::atomic<float> fadeGain_{1.0f};      // where the mixer's music gain goes
    std::atomic<float> songLevel_{1.0f};     // how loud this song was asked for
    std::atomic<bool> fadeSnap_{false};      // a new song: its first sample at full level
    float fadeNow_ = 1.0f;                   // the gain of the last sample (audio thread)
    bool pmdInitialized_ = false;
    bool pmdPlaying_ = false;
    float pmdLevel_ = 1.0f;          // what this tune needs to be as loud as the others (songLevel)

    bool cdAny_ = true, ucAny_ = true;
    mutable std::atomic<int> cdWait_{0};         // a CD song still on its way (platform::Traits::fetched): silence until it is here
    std::atomic<bool> useCdMode_{true};
    std::atomic<bool> ucMode_{false};
    std::atomic<int> sfxMode_{0};
    std::unique_ptr<SnesSfx> snesSfx_;   // UltimaChip R: SFX on S-DSP BRR voices + echo
    std::vector<float> sfxBus_;
    std::atomic<bool> activeUsingSvgm_{false};
    std::string ucDir_ = "assets/ultimachip_r";
    int coreChoice_ = 0;
    void useCoresLocked(bool light);
    float busy_ = 0.0f;                      // part of its time the sound takes, over the last seconds (audio thread)
    std::atomic<bool> tooSlow_{false};
    struct svgm_player* svgm_ = nullptr;
    std::vector<uint8_t> svgmData_;
    std::vector<int16_t> svgmBuf_;
    bool startSvgmLocked(TrackId id);
    void stopSvgmLocked();
    static const char* svgmFileName(TrackId id);
    // Sound Test channel view: filled by the SVGM write tap (audio thread, under mtx_) or from PMD notes.
    static void svgmWriteTap(void* user, uint32_t chip, uint16_t reg, uint8_t val, uint64_t frame);
    void setupChannelViewLocked();
    void decodeYm2608Locked(int base, uint16_t reg, uint8_t val);
    static void pmdRegTap(unsigned addr, unsigned data);
    bool pmdView_ = false;   // chan_ holds the YM2608 (PMD) layout fed by pmd_reg_tap
    std::vector<ChannelState> chan_;
    std::vector<std::string> chanGroups_;
    int ucChipType_[8] = {}, ucBase_[8] = {}, ucChips_ = 0;
    uint8_t ssgMix_ = 0x3F;
    int8_t dspVol_[8][2] = {};
    std::atomic<bool> activeUsingCd_{false};
    std::vector<ActiveSfx> sfxPool_;
    PeakLimiter fxLimiter_{ 0.60f, 90.0f }, outLimiter_{ 0.92f, 160.0f };
    std::atomic<int> statSfx_{0};
    std::atomic<float> statPeak_{0.0f}, statLimit_{0.0f};
};
