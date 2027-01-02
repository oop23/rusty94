#include "audio.h"
#include "platform.h"
#include "image_file.h"
#include "svgm.h"
#include "cores.h"
#include <fstream>
#include "pmdmini.h"
#include "ogg_vorbis.h"
namespace { class AudioEngine* gPmdTapOwner = nullptr; }   // receiver of pmd_reg_tap (Sound Test bars)
extern "C" int pps_load(char*);
extern "C" void setppsuse(bool);
extern "C" void music_start();
extern "C" { void setfmvoldown(int); void setssgvoldown(int); void setrhythmvoldown(int); }
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

static const double SR = platform::traits().soundRate;   // the rate of the machine's sound card: every sound is brought to it

const char* AudioEngine::trackName(TrackId id) const {
    switch (id) {
        case TrackId::TITLE:       return "Rusty [Title]";
        case TrackId::INTRO:       return "Blood Soon Castle [Intro]";
        case TrackId::WORLD_MAP:   return "The World [Map]";
        case TrackId::STAGE1:      return "Queen in the Dark Night [Stage 1]";
        case TrackId::STAGE2:      return "Silent Cemetery [Stage 2]";
        case TrackId::STAGE3:      return "Mysterious Chapel [Stage 3]";
        case TrackId::STAGE4:      return "Dead End [Stage 4]";
        case TrackId::STAGE5_2:    return "Hell's Strike [Stage 5-2]";
        case TrackId::STAGE6:      return "Water Gate [Stage 6]";
        case TrackId::STAGE7:      return "Red Sunset [Stage 7]";
        case TrackId::STAGE8:      return "Tower of the Destiny [Stage 8]";
        case TrackId::STAGE9:      return "Stone Washer [Stage 9]";
        case TrackId::STAGE10:     return "Castle [Stage 10-1]";
        case TrackId::BOSS1:       return "I'll Destroy Your Mind! [Boss]";
        case TrackId::BOSS2:       return "Rhythm of Dark [Boss Phase 2]";
        case TrackId::LASTBOSS:    return "Final Battle [Final Boss]";
        case TrackId::VISUAL1:     return "Sadness [Visual 1]";
        case TrackId::VISUAL2:     return "Encounter [Visual 2]";
        case TrackId::VISUAL3:     return "Light Room [Visual 3]";
        case TrackId::VISUAL4:     return "Shooting Star [Visual 4]";
        case TrackId::VISUAL5:     return "_VISUAL5 [Visual 5]";
        case TrackId::ENDING1:     return "As if in a Dream [Ending 1]";
        case TrackId::ENDING2:     return "Rising Sun [Ending 2]";
        case TrackId::CLAB_LOGO:   return "C-Lab Boot Jingle [YM2608 FM+PPS]";
        case TrackId::STAGE_CLEAR: return "Dance Dance [Stage Clear]";
        case TrackId::GAME_OVER:   return "Never Giveup [Game Over]";
        case TrackId::EYECATCH:    return "Eyecatch [Round Clear Picture]";
        case TrackId::REST:        return "Embers [Rest]";
        case TrackId::MENU:        return "Edge of the Night [Menu]";
        case TrackId::HERO:        return "The Hero of Legend [Final Form]";
        case TrackId::ALL_CLEAR:   return "All Over [Round 10 Clear]";
        case TrackId::STAGE5_1:    return "Earth Hole [Stage 5-1]";
        case TrackId::STAGE10B:    return "An Altar [Stage 10-2]";
        default:                   return "None";
    }
}

const char* AudioEngine::songName(TrackId id, bool polish) const {
    for (int n = 1; ; ++n) {
        const std::string key = "song" + std::to_string(n), l = gamedir::line(key);
        if (l.empty()) break;
        const size_t a = l.find('|'), b = l.find('|', a + 1);
        const char* fn = pmdFileName(id);
        if (!fn || a == std::string::npos || b == std::string::npos || l.compare(0, a, fn) != 0) continue;
        static std::map<std::string, std::string> kept;                 // the callers keep the pointer
        std::string& s = kept[key + (polish ? "p" : "e")];
        s = polish ? l.substr(b + 1) : l.substr(a + 1, b - a - 1);
        return s.c_str();
    }
    return trackName(id);
}

const char* AudioEngine::pmdFileName(TrackId id) {
    switch (id) {
        // Verified by chroma match vs the UltimaChip R / OST tracks: MUSS.M2 = Blood Soon Castle (intro act 1,
        // OP.COM sa.asm), MU02.M2 = Rusty (title theme, OP.COM sb.asm act 2 -> title screen).
        case TrackId::TITLE:       return "MU02.M2";
        case TrackId::INTRO:       return "MUSS.M2";
        case TrackId::WORLD_MAP:   return "ALLMAP.M2";
        case TrackId::STAGE1:      return "ROUND1.M2";
        case TrackId::STAGE2:      return "ROUND2.M2";
        case TrackId::STAGE3:      return "ROUND3.M2";
        case TrackId::STAGE4:      return "ROUND4.M2";
        case TrackId::STAGE5_2:    return "ROUND5_2.M2";
        case TrackId::STAGE6:      return "ROUND6.M2";
        case TrackId::STAGE7:      return "ROUND7.M2";
        case TrackId::STAGE8:      return "ROUND8.M2";
        case TrackId::STAGE9:      return "ROUND9.M2";
        case TrackId::STAGE10:     return "ROUND10.M2";
        case TrackId::BOSS1:       return "BOSS.M2";
        case TrackId::BOSS2:       return "BOSS2.M2";
        case TrackId::LASTBOSS:    return "LASTBOSS.M2";
        case TrackId::VISUAL1:     return "VISUAL1.M2";
        case TrackId::VISUAL2:     return "VISUAL2.M2";
        case TrackId::VISUAL3:     return "_VISUAL3.M2";   // VISUAL op 0x10 with VOICES.PPL loaded (VS4)
        case TrackId::VISUAL4:     return "VISUAL4.M2";
        case TrackId::VISUAL5:     return "_VISUAL5.M2";
        case TrackId::ENDING1:     return "ENDING1.M2";
        case TrackId::ENDING2:     return "ENDING2.M2";
        case TrackId::CLAB_LOGO:   return "CLABLOGO.M";
        case TrackId::STAGE_CLEAR: return "CLEAR.M2";
        case TrackId::GAME_OVER:   return "GAMEOVER.M2";
        case TrackId::EYECATCH:    return "EYECATCH.M2";
        case TrackId::ALL_CLEAR:   return "ALLCLEAR.M2";
        case TrackId::STAGE5_1:    return "ROUND5.M2";
        case TrackId::STAGE10B:    return "ROUND10B.M2";
        case TrackId::REST:        return "EMBERS.M2";   // our own song: tools/ultimachip_r/rest_m2.py
        case TrackId::MENU:        return "EDGE.M2";
        case TrackId::HERO:        return "HERO.M2";     // compiled from the author's MML: tools/pmd_compile.ps1
        default:                   return nullptr;
    }
}

bool AudioEngine::hasCdTrack(TrackId id) const {
    int idx = (int)id;
    if (idx < 0 || idx >= (int)TrackId::COUNT) return false;
    return !cdPath_[idx].empty();
}

// the number stands in front of the name of the UltimaChip R file. Visual 5 has no song of its own and no number: _VISUAL5 is
// the one of the intro, set for a machine with voices
static const std::vector<TrackId>& album(const char* (*file)(TrackId)) {
    static const std::vector<TrackId> order = [file] {
        std::vector<std::pair<int, TrackId>> v;
        std::vector<TrackId> own;                                       // another game has a list of its own
        for (int n = 1; ; ++n) {
            const std::string l = gamedir::line("song" + std::to_string(n));
            if (l.empty()) break;
            for (int t = 1; t < (int)TrackId::COUNT; ++t) if (const char* fn = AudioEngine::pmdFileName((TrackId)t); fn && l.compare(0, l.find('|'), fn) == 0) { own.push_back((TrackId)t); break; }
        }
        if (!own.empty()) return own;
        for (int t = 1; t < (int)TrackId::COUNT; ++t) {
            const char* fn = file((TrackId)t);
            if ((TrackId)t != TrackId::VISUAL5) v.push_back({ fn ? std::atoi(fn) : 1000 + t, (TrackId)t });
        }
        std::sort(v.begin(), v.end());
        std::vector<TrackId> o;
        for (const auto& e : v) o.push_back(e.second);
        return o;
    }();
    return order;
}

int AudioEngine::albumSize() { return (int)album(svgmFileName).size(); }

TrackId AudioEngine::albumTrack(int i) { return i >= 0 && i < albumSize() ? album(svgmFileName)[i] : TrackId::NONE; }

bool AudioEngine::hasTune(TrackId id) const {
    const int mode = musicMode();
    if (mode == 1) return hasCdTrack(id);
    const char* fn = mode == 2 ? svgmFileName(id) : pmdFileName(id);
    return fn && std::ifstream(gamedir::at((mode == 2 ? ucDir_ : pc98MusicDir_) + "/" + fn), std::ios::binary).good();
}

bool AudioEngine::loadWavInto(const std::string& path, WavData& dst) {
    if (loadTick) loadTick();
    SDL_AudioSpec spec{};
    Uint8* buf = nullptr;
    Uint32 len = 0;
    if (SDL_LoadWAV(gamedir::at(path).c_str(), &spec, &buf, &len) == nullptr) {
        // a pack for a small machine has the same sound as NAME.brr or NAME.ogg
        const size_t dot = path.rfind('.');
        if (dot == std::string::npos) return false;
        if (brr::Sound p; p.read(path.substr(0, dot) + ".brr")) {
            std::vector<int16_t> all; brr::Player r;
            for (int v; r.next(p, 65536, v);) all.insert(all.end(), 2, (int16_t)v);
            dst.filename = path;
            return resampleInto(all.data(), all.size() / 2, (int)p.rate, dst);
        }
        int rate = 0;
        OggStream* o = oggOpenFile(path.substr(0, dot) + ".ogg", rate);
        if (!o) return false;
        std::vector<int16_t> all;
        for (size_t had = 0;;) {
            all.resize(had + 8192);
            const int n = oggRead(o, all.data() + had, 4096);
            had += (size_t)std::max(0, n) * 2;
            if (n <= 0) { all.resize(had); break; }
        }
        oggClose(o);
        dst.filename = path;
        return resampleInto(all.data(), all.size() / 2, rate, dst);
    }
    // Step 1: Convert format & channels ONLY at native spec.freq (avoiding SDL2 AudioCVT's power-of-2 rate bug!)
    SDL_AudioCVT cvt;
    if (SDL_BuildAudioCVT(&cvt, spec.format, spec.channels, spec.freq,
                          AUDIO_S16LSB, 2, spec.freq) < 0) {
        SDL_FreeWAV(buf);
        return false;
    }
    std::vector<uint8_t> tmp((size_t)len * (size_t)(cvt.len_mult > 0 ? cvt.len_mult : 1));
    std::memcpy(tmp.data(), buf, len);
    cvt.buf = tmp.data();
    cvt.len = (int)len;
    if (cvt.needed) SDL_ConvertAudio(&cvt);
    SDL_FreeWAV(buf);

    size_t byteLen = cvt.needed ? (size_t)cvt.len_cvt : (size_t)len;
    const int16_t* src = reinterpret_cast<const int16_t*>(cvt.buf);
    size_t inFrames = byteLen / (2 * sizeof(int16_t));
    if (!resampleInto(src, inFrames, spec.freq, dst)) return false;
    dst.filename = path;
    return true;
}

bool AudioEngine::resampleInto(const int16_t* src, size_t inFrames, int freq, WavData& dst) {
    if (inFrames == 0 || freq <= 0) return false;
    SDL_AudioSpec spec{};
    spec.freq = freq;

    // Step 2: Exact arbitrary-ratio linear resampler (3976Hz / 5964Hz / 8000Hz / 8022Hz / 44100Hz -> 48000Hz, 0% pitch drift!)
    if (spec.freq == (int)SR) {
        dst.samples.assign(src, src + inFrames * 2);
    } else {
        size_t outFrames = (size_t)std::llround((double)inFrames * (SR / (double)spec.freq));
        if (outFrames == 0) return false;
        dst.samples.resize(outFrames * 2);
        double step = (double)spec.freq / SR;
        for (size_t i = 0; i < outFrames; ++i) {
            double pos = (double)i * step;
            size_t idx0 = (size_t)pos;
            if (idx0 >= inFrames) idx0 = inFrames - 1;
            size_t idx1 = (idx0 + 1 < inFrames) ? (idx0 + 1) : idx0;
            float frac = (float)(pos - (double)idx0);
            float l = src[idx0 * 2]     * (1.0f - frac) + src[idx1 * 2]     * frac;
            float r = src[idx0 * 2 + 1] * (1.0f - frac) + src[idx1 * 2 + 1] * frac;
            dst.samples[i * 2]     = (int16_t)std::clamp((int)std::lround(l), -32768, 32767);
            dst.samples[i * 2 + 1] = (int16_t)std::clamp((int)std::lround(r), -32768, 32767);
        }
    }
    dst.loaded = !dst.samples.empty();
    return dst.loaded;
}

bool AudioEngine::loadSfxInto(const std::string& path, WavData& dst) {
    const size_t dot = path.rfind('.');
    brr::Sound p;
    if (dot == std::string::npos || !p.read(path.substr(0, dot) + ".brr")) return loadWavInto(path, dst);
    if (loadTick) loadTick();
    dst = WavData{};
    dst.packed = std::move(p); dst.loaded = true; dst.filename = path;
    return true;
}

// For the packs: lines "rate from to", from = raw s16 of one channel, to = NAME.brr (tools/pack_common.py).
static void packSounds(const char* list) {
    std::FILE* f = std::fopen(list, "r");
    char from[512], to[512]; unsigned rate = 0;
    while (f && std::fscanf(f, "%u %511s %511s", &rate, from, to) == 3) {
        std::FILE* in = std::fopen(from, "rb");
        if (!in) continue;
        std::vector<int16_t> pcm; int16_t part[4096];
        for (size_t n; (n = std::fread(part, 2, 4096, in)) > 0;) pcm.insert(pcm.end(), part, part + n);
        std::fclose(in);
        brr::Sound s; s.rate = rate; s.frames = (uint32_t)pcm.size(); s.data = brr::encode(pcm);
        if (!pcm.empty()) s.write(to);
    }
    if (f) std::fclose(f);
}

bool AudioEngine::init(const std::string& cdAudioDir, const std::string& pc98MusicDir,
                       const std::string& pc98SfxDir, bool headless) {
    pc98MusicDir_ = pc98MusicDir;
    cores::data = pc98MusicDir + "/";
    setCoreChoice(0);
    voicesDir_ = pc98SfxDir + "/../voices";
    pendingSfx_.reserve(64);
    drainSfx_.reserve(64);

    // 1. Initialize REAL Yamaha YM2608 (OPNA + ADPCM Rhythm + PPSDRV) Emulator!
    pmd_init_in(pc98MusicDir.c_str());                       // the drums of the YM2608 lie with the songs
    gPmdTapOwner = this;
    pmd_reg_tap = &AudioEngine::pmdRegTap;
    pmd_setrate((int)SR);
    // BOOT.COM starts the driver as PMDB2 /ds16 /df24 /dr8: FM about 8 dB down, SSG 3, rhythm 1.5. Without it the drums
    // drowned. Every level now equals the register logs of a real PC-98; kPmdGain gives the loudness back.
    setfmvoldown(24); setssgvoldown(16); setrhythmvoldown(8);
    pmdInitialized_ = true;
    pmdBuf_.resize(8192);
    std::printf("[YM2608 OPNA] Hardware FM/SSG/ADPCM/PPS emulator initialized @ %d Hz\n", (int)SR);

    // 2. PS1-style CD tracks: Ogg Vorbis in assets/cd_audio, streamed while they play (26 tracks decoded up front
    //    would take ~850 MB). A track without a file plays as FM.
    {
        struct CdMap { TrackId id; const char* file; };
        static const CdMap cdEntries[] = {
            { TrackId::INTRO, "blood_soon_castle.ogg" },     { TrackId::TITLE, "title.ogg" },
            { TrackId::WORLD_MAP, "the_world.ogg" },
            { TrackId::STAGE1, "dark_night.ogg" },           { TrackId::STAGE2, "silent_cemetery.ogg" },
            { TrackId::STAGE3, "mysterious_chapel.ogg" },    { TrackId::STAGE4, "dead_end.ogg" },
            { TrackId::STAGE5_1, "earth_hole.ogg" },          { TrackId::STAGE5_2, "hells_strike.ogg" },       { TrackId::STAGE6, "water_gate.ogg" },
            { TrackId::STAGE7, "red_sunset.ogg" },           { TrackId::STAGE8, "tower_of_the_destiny.ogg" },
            { TrackId::STAGE9, "stone_washer.ogg" },         { TrackId::STAGE10, "castle.ogg" },           { TrackId::STAGE10B, "an_altar.ogg" },
            // VS5 (_VISUAL5.M2) has no CD arrangement - the OST never had it. The original plays MUSS.M (Blood Soon
            // Castle) in its place when VOICES.PPL is missing (VISUAL 0x429E): the CD mode takes that branch.
            { TrackId::VISUAL5, "blood_soon_castle.ogg" },
            { TrackId::BOSS1, "ill_destroy_your_mind.ogg" }, { TrackId::BOSS2, "rhythm_of_dark.ogg" },
            { TrackId::LASTBOSS, "final_battle.ogg" },       { TrackId::STAGE_CLEAR, "dance_dance_clear.ogg" },
            { TrackId::REST, "embers.ogg" }, { TrackId::MENU, "edge_of_the_night.ogg" }, { TrackId::HERO, "hero_of_legend.ogg" }, { TrackId::ALL_CLEAR, "all_over.ogg" },          { TrackId::GAME_OVER, "game_over.ogg" },
            { TrackId::EYECATCH, "eye_catch.ogg" },          { TrackId::CLAB_LOGO, "clab_logo.ogg" },          { TrackId::VISUAL1, "sadness.ogg" },
            { TrackId::VISUAL2, "encounter.ogg" },           { TrackId::VISUAL3, "light_room.ogg" },
            { TrackId::VISUAL4, "shooting_star.ogg" },       { TrackId::ENDING1, "as_if_in_a_dream.ogg" },
            { TrackId::ENDING2, "rising_sun_sprincul_dance.ogg" },
        };
        int n = 0;
        for (const auto& e : cdEntries) {
            const std::string full = gamedir::at(cdAudioDir + "/" + e.file);
            if (std::FILE* f = std::fopen(full.c_str(), "rb")) { std::fclose(f); cdPath_[(int)e.id] = full; ++n; }
        }
        std::printf("[PS1 CD Audio] %d tracks in %s (Ogg Vorbis, streamed)\n", n, cdAudioDir.c_str());
        cdAny_ = n > 0;
        ucAny_ = !gamedir::maps() || std::ifstream(gamedir::at(ucDir_ + "/" + svgmFileName(TrackId::STAGE1)), std::ios::binary).good();
        const int first = cdAny_ ? platform::traits().firstMusic : ucAny_ ? 2 : 0;
        useCdMode_ = first == 1; ucMode_ = first == 2;
    }

    // 3. Load ALL 100% genuine PC-98 YM2608 PMD SFX + ADPCM Rhythm + CLEAR.PPS!
    struct SfxMap { SfxId id; std::string path; };
    const SfxMap sfxEntries[] = {
        { SfxId::WHIP,              pc98SfxDir + "/pmd_whip.wav" },
        { SfxId::HIT,               pc98SfxDir + "/pmd_hit.wav" },
        { SfxId::JUMP,              pc98SfxDir + "/pmd_jump.wav" },
        { SfxId::SUBWEAPON,         pc98SfxDir + "/pmd_subweapon.wav" },
        { SfxId::MAGIC,             pc98SfxDir + "/pmd_magic.wav" },
        { SfxId::PICKUP,            pc98SfxDir + "/pmd_pickup.wav" },
        { SfxId::POWERUP,           pc98SfxDir + "/pmd_1up.wav" },
        { SfxId::HURT,              pc98SfxDir + "/pmd_hurt.wav" },
        { SfxId::BREAK,             pc98SfxDir + "/pmd_break.wav" },
        { SfxId::EXPLODE,           pc98SfxDir + "/pmd_explode.wav" },
        { SfxId::LIGHTNING,         pc98SfxDir + "/pmd_lightning.wav" },
        { SfxId::LOGO_CHIME,        pc98SfxDir + "/pmd_logo.wav" },
        { SfxId::ADPCM_DRUM,        pc98MusicDir + "/2608_TOP.WAV" },
        { SfxId::CLAB_BOOT,         pc98SfxDir + "/clab_boot.wav" },
        { SfxId::OP_CLIMAX_PCM,     pc98SfxDir + "/op_climax_pcm.wav" },
        { SfxId::STAGE_CLEAR_VOICE, pc98SfxDir + "/clear_00.wav" },
        { SfxId::MENU_MOVE,         pc98SfxDir + "/pmd_menu_move.wav" },
        { SfxId::MENU_OK,           pc98SfxDir + "/pmd_menu_ok.wav" },
        { SfxId::RUSTY_CRASH_RING,  pc98SfxDir + "/game_00.wav" },
        { SfxId::RUSTY_CRASH_SHIELD,pc98SfxDir + "/game_01.wav" },
        { SfxId::RUSTY_CRASH_TIME,  pc98SfxDir + "/game_02.wav" },
        { SfxId::RUSTY_DEATH,       pc98SfxDir + "/game_03.wav" },
        { SfxId::BOSS_DEATH,        pc98SfxDir + "/game_04_p50.wav" },
        { SfxId::BOSS_DEATH_LOW,    pc98SfxDir + "/game_04_p100.wav" },
        { SfxId::BOSS_DEATH_FULL,   pc98SfxDir + "/game_04.wav" },
        { SfxId::SSG_07,            pc98SfxDir + "/rusty_eff_07.wav" },
        { SfxId::SSG_0B,            pc98SfxDir + "/rusty_eff_0B.wav" },
        { SfxId::SSG_14,            pc98SfxDir + "/rusty_eff_14.wav" },
        { SfxId::SSG_15,            pc98SfxDir + "/rusty_eff_15.wav" },
        { SfxId::SSG_16,            pc98SfxDir + "/rusty_eff_16.wav" },
        { SfxId::SSG_18,            pc98SfxDir + "/rusty_eff_18.wav" },
        { SfxId::SSG_1B,            pc98SfxDir + "/rusty_eff_1B.wav" },
        { SfxId::SSG_13,            pc98SfxDir + "/rusty_eff_13.wav" },
        { SfxId::SSG_1A,            pc98SfxDir + "/rusty_eff_1A.wav" },
        { SfxId::SSG_20,            pc98SfxDir + "/rusty_eff_20.wav" },
        { SfxId::SSG_26,            pc98SfxDir + "/rusty_eff_26.wav" },
        { SfxId::SSG_27,            pc98SfxDir + "/rusty_eff_27.wav" },
        { SfxId::SSG_2B,            pc98SfxDir + "/rusty_eff_2B.wav" },
        { SfxId::SSG_2D,            pc98SfxDir + "/rusty_eff_2D.wav" },
        { SfxId::SSG_1E,            pc98SfxDir + "/rusty_eff_1E.wav" },
        { SfxId::SSG_11,            pc98SfxDir + "/rusty_eff_11.wav" },
        { SfxId::SSG_17,            pc98SfxDir + "/rusty_eff_17.wav" },
        { SfxId::SSG_19,            pc98SfxDir + "/rusty_eff_19.wav" },
        { SfxId::SSG_2C,            pc98SfxDir + "/rusty_eff_2C.wav" },
        { SfxId::SSG_1F,            pc98SfxDir + "/rusty_eff_1F.wav" },
        { SfxId::SSG_28,            pc98SfxDir + "/rusty_eff_28.wav" },
        { SfxId::SSG_25,            pc98SfxDir + "/rusty_eff_25.wav" },
        { SfxId::SSG_12,            pc98SfxDir + "/rusty_eff_12.wav" },
        { SfxId::SSG_21,            pc98SfxDir + "/rusty_eff_21.wav" },
        { SfxId::SSG_0D,            pc98SfxDir + "/rusty_eff_0D.wav" },
        { SfxId::SSG_1C,            pc98SfxDir + "/rusty_eff_1C.wav" },
        { SfxId::SSG_29,            pc98SfxDir + "/rusty_eff_29.wav" },
        { SfxId::SSG_10,            pc98SfxDir + "/rusty_eff_10.wav" },
    };
    int loadedSfx = 0;
    for (const auto& e : sfxEntries) {
        if (loadSfxInto(e.path, sfxBanks_[(int)e.id])) loadedSfx++;
    }
    if (!gamedir::now.id.empty())
        for (int n = 0; n < 256; ++n) {
            char nm[16]; std::snprintf(nm, sizeof(nm), "/eff_%02X.wav", n);
            WavData w;
            if (!loadSfxInto(pc98SfxDir + nm, w)) break;
            otherSfx_.push_back(std::move(w));
        }
    if (!otherSfx_.empty()) {   // from 0x100 on: what its heroines shout, four of each
        otherSfx_.resize(0x100);
        for (int n = 0; n < 64; ++n) {
            WavData w;
            if (!loadSfxInto(pc98SfxDir + "/voice_" + std::to_string(n / 4) + "_" + std::to_string(n % 4) + ".wav", w)) break;
            // the disks of 1994 end most of them in the middle of a syllable: the last 40 ms die away, so that it does not snap
            const size_t all = w.samples.size() / 2, tail = std::min<size_t>(all, 1920);
            for (size_t i = 0; i < tail; ++i) for (int c = 0; c < 2; ++c) { int16_t& v = w.samples[(all - 1 - i) * 2 + c]; v = (int16_t)(v * (int)i / (int)tail); }
            otherSfx_.push_back(std::move(w));
        }
    }
    for (int b = 0; b < 12; ++b) {   // port extra: boss death cries (tools/gen_boss_death_cries.py)
        char nm[32];
        std::snprintf(nm, sizeof(nm), "/boss_cry_%02d.wav", b + 1);
        if (loadSfxInto(pc98SfxDir + nm, sfxBanks_[(int)SfxId::BOSS_CRY_1 + b])) loadedSfx++;
    }
    loadSfxInto(pc98SfxDir + "/whip_block.wav", sfxBanks_[(int)SfxId::WHIP_BLOCK]);
    static const char* kBook[3] = { "/book_open", "/book_flip", "/book_close" };   // the journal: paper
    for (int b = 0; b < 3; ++b) loadSfxInto(pc98SfxDir + kBook[b] + ".wav", sfxBanks_[(int)SfxId::BOOK_OPEN + b]);
    std::printf("[PC-98 SFX] Loaded %d authentic YM2608 PMD/ADPCM/PPS SFX banks\n", loadedSfx);

    // UltimaChip R: effects for the S-DSP voice pool. assets/sfx_snes/<SLOT>.wav are the user-picked
    // Super Castlevania IV / Dracula X effects rendered from those games' own sound drivers
    // (tools/sfc_sfx/install_sfx.py); slots without one get their PC-98 effect BRR-encoded.
    snesSfx_ = std::make_unique<SnesSfx>();
    int brrCount = 0;
    int preBrr = snesSfx_->loadBrrPack(pc98SfxDir + "/../snes_brr.bin");
    if (preBrr > 0) {
        brrCount = preBrr;
        std::printf("[UltimaChip R] Loaded %d pre-encoded BRR SFX from snes_brr.bin \n", brrCount);
    } else
    {
    static const char* kSnesName[(int)SfxId::COUNT] = {
        nullptr /* WHIP: PC-98 original, user choice */, "HIT", "JUMP", "SUBWEAPON", nullptr, "PICKUP", "POWERUP", "HURT", "BREAK", "EXPLODE",
        "LIGHTNING", nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, "MENU_OK",
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        "EXPLODE_SMALL", "EXPLODE_CHAIN", "COLLAPSE", "CRUMBLE", "THUNDER", "GATE_OPEN", "GATE_SWING",
        "BOSS_GATE", "BOSS_BLAST", "BOSS_STOMP", "LAND", "ENEMY_HURT", "BOSS_HURT",
    };
    static_assert((int)SfxId::BOSS_HURT == 36 && (int)SfxId::LAND == 34 && (int)SfxId::MENU_OK == 17, "kSnesName order");
    const std::string snesDir = pc98SfxDir + "/../sfx_snes/";
    for (int i = 0; i < (int)SfxId::COUNT; ++i) {
        if (i >= (int)SfxId::BOSS_CRY_1 && i <= (int)SfxId::BOSS_CRY_12) continue;
        if (i >= (int)SfxId::LOOP_FIRE && i <= (int)SfxId::FIRE_POP_4) {
            const int k = i - (int)SfxId::LOOP_FIRE; WavData fw;
            if (loadWavInto(snesDir + (k ? "FIRE_POP_" + std::to_string(k) : std::string("LOOP_FIRE")) + ".wav", fw)) {
                if (!k) snesSfx_->encodeLoop(i, fw.samples);
                else if (snesSfx_->encode(i, fw.samples, 3.2f, 16000)) brrCount++;
            }
            continue;
        }
        if (i == (int)SfxId::WHIP_BLOCK) { WavData bw; if (loadWavInto(snesDir + "WHIP_BLOCK.wav", bw) && snesSfx_->encode(i, bw.samples, 3.2f, 16000)) brrCount++; continue; }
        if (i == (int)SfxId::LOOP_RAIN) { WavData rw; if (loadWavInto(snesDir + "LOOP_RAIN.wav", rw)) snesSfx_->encodeLoop(i, rw.samples); continue; }
        if (i >= (int)SfxId::GIANT_ROAR && i <= (int)SfxId::ORB_FIRE) {
            static const char* kGiant[51] = { "GIANT_ROAR", "GIANT_GROWL", "GIANT_GLASS", "GIANT_SLAM", "GIANT_LASER", "GIANT_FIRE", "GIANT_WARP", "GIANT_BOOM", "GIANT_INHALE", "GIANT_MOON", "GIANT_SOUL",
                                                 "WAIL_F", "HOOK_OUT", "LANCE_RUSH", "SPRING_DRAW", "SPRING_SHOT", "BLOCK_SLAM", "BLAST_NEAR", "BLAST_DEEP",
                                                 "ROCK_FALL", "ROCK_BURST", "ROCK_CHIP",
                                                 "GATEAU_OUT", "GATEAU_IN", "GATEAU_FLEE", "GATEAU_KNIFE", "GATEAU_SPELL", "JET_FIRE",
                                                 "WATER_LEAP", "DRAGON_CALL", "DRAGON_SPIT", "FLOWER_BURST", "FLOWER_DEATH", "BODY_FALL", "CENTAUR_DEATH",
                                                 "IMP_DEATH", "BELL_FM", "BELL_STRIKE", "BELL_GEARS",
                                                 "WING_BEAT", "BAT_CRY", "WRAITH_AIR", "GRAVE_RISE", "SPIDER_HOP", "BONE_RATTLE", "WATER_DRIP",
                                                 "SOUL_RISE", "SOUL_CALL", "SOUL_DIVE", "SOUL_BREAK", "ORB_FIRE" };
            WavData gw; if (loadWavInto(snesDir + kGiant[i - (int)SfxId::GIANT_ROAR] + ".wav", gw) && snesSfx_->encode(i, gw.samples, 3.2f, i == (int)SfxId::BELL_FM ? 8000 : 16000)) brrCount++;
            continue;
        }
        if (i >= (int)SfxId::BOOK_OPEN) continue;   // long: mixed as PCM, kept out of ARAM
        WavData hw;
        static const char* kDeathName[9] = { "DEATH_BONE", "DEATH_FLESH", "DEATH_BEAST", "DEATH_GHOST", "DEATH_FLYER",
                                             "DEATH_ARMOR", "DEATH_STONE", "DEATH_WATER", "DEATH_FIRE" };
        static const char* kBreakName[16] = { "BREAK_BONES", "BREAK_SKULLS", "BREAK_STONE", "BREAK_SPLAT", "BREAK_SMASH", "BOSS_RUIN_A", "BOSS_RUIN_B", "ICE", "CHARGE",
                                               "HISS", "BREAK_GHOST", "BEAST_A", "BEAST_B", "SPARK", "KNOCK_OFF", "BREAK_THING" };
        if (i >= (int)SfxId::LOOP_DRAG && i <= (int)SfxId::LOOP_CAVE_B) {
            static const char* kLoop[5] = { "LOOP_DRAG", "LOOP_LIFT", "LOOP_WIND", "LOOP_CAVE_A", "LOOP_CAVE_B" };
            if (loadWavInto(snesDir + kLoop[i - (int)SfxId::LOOP_DRAG] + ".wav", hw)) snesSfx_->encodeLoop(i, hw.samples);
            continue;
        }
        if (i >= (int)SfxId::STEP_CARPET_1 && i <= (int)SfxId::SHOT_END) {
            static const char* kKind[7] = { "STEP_CARPET", "STEP_WOOD", "STEP_WET", "STEP_HALL", "CLIMB_ROPE", "CLIMB_CHAIN", "CLIMB_POLE" };
            static const char* kOne[11] = { "LAND_STONE", "LAND_BELT", "LAND_GRASS", "LAND_GRAVEL", "LAND_WOOD", "LAND_CARPET", "CAPE_1", "CAPE_2", "GATE_CREAK", "DOOR_KEY", "SHOT_END" };
            const int four = i - (int)SfxId::STEP_CARPET_1;
            const std::string nm = four < 28 ? std::string(kKind[four / 4]) + "_" + char('1' + four % 4) : kOne[four - 28];
            if (loadWavInto(snesDir + nm + ".wav", hw) && snesSfx_->encode(i, hw.samples, 3.2f, 16000)) brrCount++;
            continue;
        }
        if (i >= (int)SfxId::BREAK_ARMOR && i <= (int)SfxId::STEP_GRAVEL_4) {   // 16 kHz: they are soft, and the RAM is small
            static const char* kKind[5] = { "PLATE", "BELT", "LEATHER", "GRASS", "GRAVEL" };
            const int st = i - (int)SfxId::STEP_PLATE_1, pe = i - (int)SfxId::PETALS_1;
            const std::string nm = st >= 0 ? std::string("STEP_") + kKind[st / 4] + "_" + char('1' + st % 4) : pe >= 0 ? std::string("PETALS_") + char('1' + pe)
                                 : i == (int)SfxId::CLINK ? "CLINK" : "BREAK_ARMOR";
            if (loadWavInto(snesDir + nm + ".wav", hw) && snesSfx_->encode(i, hw.samples, 3.2f, 16000)) brrCount++;
            continue;
        }
        const char* snesName = i >= (int)SfxId::BREAK_BONES && i <= (int)SfxId::BREAK_THING ? kBreakName[i - (int)SfxId::BREAK_BONES]
                             : i == (int)SfxId::COLLAPSE_CRUMBLE ? "CRUMBLE"
                             : (i >= (int)SfxId::DEATH_BONE && i <= (int)SfxId::DEATH_FIRE) ? kDeathName[i - (int)SfxId::DEATH_BONE]
                             : (i < 37 ? kSnesName[i] : nullptr);
        if (snesName && loadWavInto(snesDir + snesName + ".wav", hw)) {
            // the rubble is longer than the chip takes (3.2 s): a house keeps 3 s of it, a single stone the first 1.3 s; both die away
            if (const float most = i == (int)SfxId::CRUMBLE ? 1.3f : 3.0f; hw.samples.size() / 2 > (size_t)(most * 48000.0f)) {
                const size_t n = (size_t)(most * 48000.0f), out = n * 2 / 5;
                hw.samples.resize(n * 2);
                for (size_t k = 0; k < out * 2; ++k) hw.samples[n * 2 - 1 - k] = (int16_t)(hw.samples[n * 2 - 1 - k] * (float)k / (float)(out * 2));
            }
            if (snesSfx_->encode(i, hw.samples, 3.2f)) brrCount++;
            else std::printf("[UltimaChip R] %s does not fit: the PC-98 effect plays instead\n", snesName);
        } else if (!sfxBanks_[i].samples.empty()) {
            if (snesSfx_->encode(i, sfxBanks_[i].samples)) brrCount++;
        }
    }
    std::printf("[UltimaChip R] %d SFX BRR-encoded for the S-DSP (echo EDL 6)\n", brrCount);
    if (const char* list = std::getenv("RUSTY_PACK_SOUNDS")) packSounds(list);
    if (const char* to = std::getenv("RUSTY_WRITE_BRR")) snesSfx_->saveBrrPack(to);   // for the packs of machines too slow to encode
    }

    // FM / CD modes: the game's own effects. Rusty ships its own PMD.COM (ver.4.3e(Rusty)) with its own 47-entry
    // SSG effect table; JO / ENEMYn play them by number (API B 0x0C -> int 60h AH=3). The old pmd_*.wav came from
    // PMDWIN's later table and were picked by name. Done after the BRR pass, so UltimaChip R keeps its own set.
    struct Pc98Override { SfxId id; const char* eff; };
    static const Pc98Override kPc98Override[] = {
        { SfxId::WHIP, "0C" },          // JO 0x2B0E: attack button
        { SfxId::JUMP, "10" },          // JO 0x2DDD: take-off
        { SfxId::HIT, "0B" },           // JO 0x4BC8: object hit
        { SfxId::ENEMY_HURT, "0B" },
        { SfxId::BOSS_HURT, "0B" },
        { SfxId::BREAK, "1C" },         // ENEMYn 0x999: hidden item spot hit (the port's candles replace it)
        { SfxId::CRUMBLE, "1C" },
        { SfxId::EXPLODE_SMALL, "1B" }, // ENEMYn 0x9B9 / 0xA04: enemy destroyed
        { SfxId::EXPLODE, "2C" },       // ENEMYn 0x9D2: big blast (0x82D)
        { SfxId::EXPLODE_CHAIN, "16" }, // ENEMYn 0x152D: boss parts dying
        { SfxId::PICKUP, "20" },        // ENEMYn 0xAE8..0xC17: heart / weapon items
        { SfxId::POWERUP, "2D" },       // ENEMYn 0xB75: 1UP
        { SfxId::MENU_MOVE, "23" },     // JO 0x362..0x712: menu cursor
        { SfxId::MENU_OK, "2E" },       // JO 0x407 / 0x7A1: menu confirm
    };
    int overridden = 0;
    for (const auto& o : kPc98Override) {
        WavData w;
        if (loadSfxInto(pc98SfxDir + "/rusty_eff_" + o.eff + ".wav", w)) { sfxBanks_[(int)o.id] = std::move(w); ++overridden; }
    }
    // Building / floor collapse keeps the big PMD blast (eff #61 HADE BOMB) the user picked, not Rusty's eff 0x2C
    // that EXPLODE (its fallback) now plays. UltimaChip R has its own COLLAPSE sample, encoded above.
    loadSfxInto(pc98SfxDir + "/pmd_explode.wav", sfxBanks_[(int)SfxId::COLLAPSE]);
    loadWavInto(pc98SfxDir + "/ec_voice.wav", ecVoice_);
    // CD mode: the voices restored with Sidon (48 kHz, clean, dry). The originals stay for FM / PC-98.
    {
        const std::string cdDir = pc98SfxDir + "/../sfx_cd/";
        sfxCdBanks_.assign((size_t)SfxId::COUNT, WavData{});
        static const std::pair<SfxId, const char*> kCd[] = {
            { SfxId::STAGE_CLEAR_VOICE, "clear_00" }, { SfxId::OP_CLIMAX_PCM, "op_climax_pcm" },
            { SfxId::RUSTY_CRASH_RING, "game_00" },   { SfxId::RUSTY_CRASH_SHIELD, "game_01" },
            { SfxId::RUSTY_CRASH_TIME, "game_02" },   { SfxId::RUSTY_DEATH, "game_03" },
            { SfxId::CLAB_BOOT, "clab_boot" },
            { SfxId::BOSS_DEATH, "game_04_p50" }, { SfxId::BOSS_DEATH_LOW, "game_04_p100" }, { SfxId::BOSS_DEATH_FULL, "game_04" },   // Adobe take, PPS pitch
        };
        for (const auto& e : kCd) loadSfxInto(cdDir + e.second + ".wav", sfxCdBanks_[(size_t)e.first]);
        WavData ec;
        if (loadWavInto(cdDir + "ec_voice.wav", ec)) ecVoice_ = std::move(ec);   // the CD eyecatch only uses it
        loadWavInto(cdDir + "clab_boot.wav", clabVoiceCd_);
    }
    // Same for the rubble steps of a collapse: PMD eff #86 (Sekizou Break). Other crumbles keep eff 0x1C.
    loadSfxInto(pc98SfxDir + "/pmd_break.wav", sfxBanks_[(int)SfxId::COLLAPSE_CRUMBLE]);
    // JO 0x3D68..0x3DF2: the player losing vitality plays no effect.
    sfxBanks_[(int)SfxId::HURT] = WavData{};
    std::printf("[PC-98 SFX] %d effects from Rusty's own PMD effect table\n", overridden);

    if (headless) return true;

    SDL_AudioSpec want{}, have{};
    want.freq = (int)SR;
    want.format = AUDIO_S16LSB;
    want.channels = 2;
    want.samples = (Uint16)platform::traits().soundBlock;
    want.callback = &AudioEngine::audioCallback;
    want.userdata = this;

    dev_ = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (dev_ == 0) {
        std::fprintf(stderr, "Audio init warning: %s\n", SDL_GetError());
        return false;
    }
    SDL_PauseAudioDevice(dev_, 0);
    return true;
}

OggStream* AudioEngine::openCdStream(TrackId id) const {
    const int idx = (int)id;
    cdWait_ = 0;
    if (idx <= 0 || idx >= (int)TrackId::COUNT || cdPath_[idx].empty()) return nullptr;
    if (const auto here = platform::traits().fetched) {
        const int is = here(cdPath_[idx].c_str());
        if (is <= 0) { if (is == 0) cdWait_ = idx; return nullptr; }
    }
    int rate = 0;
    OggStream* s = oggOpenFile(cdPath_[idx], rate);
    return s;
}

void AudioEngine::installCdStreamLocked(TrackId id, OggStream* s) {
    if (cdStream_) oggClose(cdStream_);
    cdStream_ = s;
    cdStep_ = s ? oggRate(s) / SR : 1.0;
    cdPhase_ = 0.0; cdHeld_ = 0;
    cdStreamId_ = s ? id : TrackId::NONE;
    cdStreamEnded_ = false;
    cdPos_ = 0;
}

// The CD track at the rate of the sound card (tracks of another rate are drawn out along straight lines)
int AudioEngine::readCd(int16_t* out, int frames) {
    if (cdStep_ == 1.0) return oggRead(cdStream_, out, frames);
    const int want = (int)(cdPhase_ + frames * cdStep_) + 2;
    if ((int)cdRaw_.size() < want * 2) cdRaw_.resize((size_t)want * 2);
    while (cdHeld_ < want) {
        const int n = oggRead(cdStream_, cdRaw_.data() + cdHeld_ * 2, want - cdHeld_);
        if (n <= 0) break;
        cdHeld_ += n;
    }
    int done = 0;
    double pos = cdPhase_;
    for (; done < frames && (int)pos + 1 < cdHeld_; ++done, pos += cdStep_) {
        const int k = (int)pos;
        const int f = (int)((pos - k) * 4096.0);
        const int16_t* s = cdRaw_.data() + k * 2;
        out[done * 2] = (int16_t)(s[0] + (((s[2] - s[0]) * f) >> 12));
        out[done * 2 + 1] = (int16_t)(s[1] + (((s[3] - s[1]) * f) >> 12));
    }
    const int used = std::min((int)pos, cdHeld_);
    std::copy(cdRaw_.begin() + used * 2, cdRaw_.begin() + cdHeld_ * 2, cdRaw_.begin());
    cdHeld_ -= used;
    cdPhase_ = pos - used;
    if (done == 0) { cdHeld_ = 0; cdPhase_ = 0.0; }        // the end: the next round starts clean
    return done;
}

void AudioEngine::shutdown() {
    dropSong();
    if (dev_ != 0) {
        SDL_CloseAudioDevice(dev_);
        dev_ = 0;
    }
    std::lock_guard<AudioMutex> lock(mtx_);
    stopSvgmLocked();
    installCdStreamLocked(TrackId::NONE, nullptr);
    if (pmdPlaying_) {
        pmd_stop();
        pmdPlaying_ = false;
    }
}

// The tunes of the PC-98 were set against its effects, each to its own measure, and most came out 3 to 9 dB under the CD. Raised to
// about -16.5 LUFS, none lowered; the calm ones of the scenes only a little. Measured over their first minute, `level ROUND1.M2=2.11`
// in game.cfg does the same for another game.
static float songLevel(const char* file) {
    static const struct { const char* file; float by; } kUp[] = {
        { "ALLMAP.M2", 1.04f }, { "BOSS2.M2", 1.15f }, { "EDGE.M2", 1.41f }, { "EMBERS.M2", 1.4f }, { "ENDING1.M2", 1.5f }, { "ENDING2.M2", 1.19f }, { "GAMEOVER.M2", 1.04f },
        { "HERO.M2", 1.4f }, { "MU02.M2", 1.3f }, { "MUSS.M2", 1.33f }, { "ROUND1.M2", 1.5f }, { "ROUND10.M2", 1.05f }, { "ROUND2.M2", 1.62f }, { "ROUND3.M2", 1.6f },
        { "ROUND5.M2", 1.58f }, { "ROUND5_2.M2", 1.02f }, { "ROUND6.M2", 1.16f }, { "VISUAL1.M2", 1.5f }, { "VISUAL2.M2", 1.5f }, { "_VISUAL3.M2", 1.5f }, { "VISUAL4.M2", 1.5f }, { "_VISUAL5.M2", 1.5f } };
    if (!gamedir::now.id.empty()) { const float v = (float)std::atof(gamedir::line(std::string("level ") + file).c_str()); return v > 0.0f ? std::min(v, 3.0f) : 1.0f; }
    for (const auto& u : kUp) if (!std::strcmp(u.file, file)) return u.by;
    return 1.0f;
}

void AudioEngine::startPmdLocked(TrackId id) {
    if (!pmdInitialized_) return;
    if (pmdPlaying_) {
        pmd_stop();
        pmdPlaying_ = false;
    }
    const char* fn = pmdFileName(id);
    if (!fn) return;
    if (id == TrackId::MENU && !std::ifstream(gamedir::at(pc98MusicDir_ + "/" + fn), std::ios::binary)) fn = pmdFileName(TrackId::TITLE);   // no version yet: the title theme stands in
    std::string full = gamedir::at(pc98MusicDir_ + "/" + fn);
    std::string pcmdir = pc98MusicDir_;
    if (pmd_play(full.c_str(), const_cast<char*>(pcmdir.c_str())) == 0) {
        // The PPS file in PPSDRV (int 64h AH=4) when the song starts; its SSG rhythm part plays those samples:
        //  - drums.pps: JO before almost every song (0x011F, 0x02BB, 0x44E5, 0x5CDE, 0x5E21), OP.COM, and STORYn
        //    before clear.m (STORY1 0x609);
        //  - games.pps: STORYn before the round music (STORY1 0x83D), the effects bank, so the round / boss songs
        //    run with it;
        //  - ec.pps: JO 0x62F4 before eyecatch.m (the voice); clablogo.pps: CLABLOGO.EXE (the C-Lab voice).
        // Without a PPS the rhythm fell back to the thinner SSG drums. pps_load stops the song: restarted.
        const char* ppsFile = "DRUMS.PPS";
        switch (id) {
            case TrackId::EYECATCH:  ppsFile = "EC.PPS"; break;
            case TrackId::CLAB_LOGO: ppsFile = "CLABLOGO.PPS"; break;
            case TrackId::STAGE1: case TrackId::STAGE2: case TrackId::STAGE3: case TrackId::STAGE4:
            case TrackId::STAGE5_2: case TrackId::STAGE6: case TrackId::STAGE7: case TrackId::STAGE8:
            case TrackId::STAGE9: case TrackId::STAGE10: case TrackId::BOSS1: case TrackId::BOSS2:
            case TrackId::LASTBOSS: case TrackId::STAGE5_1: case TrackId::STAGE10B:
                ppsFile = std::getenv("RUSTY_ROUNDPPS") ? std::getenv("RUSTY_ROUNDPPS") : "GAMES.PPS"; break;
            default: break;
        }
        std::string pps = gamedir::at(pc98MusicDir_ + "/" + ppsFile);
        if (std::getenv("RUSTY_NOPPS")) setppsuse(false);   // test: the old behaviour
        else { pps_load(const_cast<char*>(pps.c_str())); setppsuse(true); music_start(); }
        pmdPlaying_ = true;
        pmdLevel_ = songLevel(fn);
        std::printf("[YM2608 OPNA] Playing PC-98 PMD: %s (%s)\n", fn, trackName(id));
    }
}

const char* AudioEngine::svgmFileName(TrackId id) {
    // UltimaChip R album (arranged from register logs of the PC-98 songs).
    switch (id) {
        case TrackId::CLAB_LOGO:   return "01 C-Lab Logo.svgm";
        case TrackId::LOGO_NIGHTWICK: return "00 Nightwick Software.svgm";
        case TrackId::LOGO_WESTGATE:  return "00 WestGate PC Works.svgm";
        case TrackId::LOGO_ULTIMACHIP: return "00 UltimaChip R.svgm";
        case TrackId::VISUAL5:                                         // MUSS.M with other drums (see the CD list)
        case TrackId::INTRO:       return "02 Blood Soon Castle [Intro].svgm";
        case TrackId::TITLE:       return "03 Rusty [Title].svgm";
        case TrackId::WORLD_MAP:   return "04 The World.svgm";
        case TrackId::STAGE1:      return "05 Queen in the Dark Night [Round 1].svgm";
        case TrackId::STAGE2:      return "06 Silent Cemetery [Round 2].svgm";
        case TrackId::STAGE3:      return "07 Mysterious Chapel [Round 3].svgm";
        case TrackId::STAGE4:      return "08 Dead End [Round 4].svgm";
        case TrackId::STAGE5_1:    return "09 Earth Hole [Round 5-1].svgm";
        case TrackId::STAGE5_2:    return "10 Hell's Strike [Round 5-2].svgm";
        case TrackId::STAGE6:      return "11 Water Gate [Round 6].svgm";
        case TrackId::STAGE7:      return "12 Red Sunset [Round 7].svgm";
        case TrackId::STAGE8:      return "13 Tower of the Destiny [Round 8].svgm";
        case TrackId::STAGE9:      return "14 Stone Washer [Round 9].svgm";
        case TrackId::STAGE10:     return "15 Castle [Round 10-1].svgm";
        case TrackId::STAGE10B:    return "16 An Alter [Round 10-2].svgm";
        case TrackId::BOSS1:       return "17 I'll Destroy Your Mind [Boss 1].svgm";
        case TrackId::BOSS2:       return "18 Rhythm of Dark [Boss 2].svgm";
        case TrackId::STAGE_CLEAR: return "19 Dance Dance [Clear].svgm";
        case TrackId::EYECATCH:    return "20 Eye Catch.svgm";          // EC.PPS voice (5.99 s) is in the register log
        case TrackId::ALL_CLEAR:   return "22 All Over [Game clear].svgm";
        case TrackId::LASTBOSS:    return "21 Final Battle [Boss Final].svgm";
        case TrackId::ENDING1:     return "23 As if in a Dream [Ending 1].svgm";
        case TrackId::ENDING2:     return "24 Rising Sun [Ending 2].svgm";
        case TrackId::GAME_OVER:   return "25 Never Giveup [Game over].svgm";
        case TrackId::VISUAL1:     return "26 Sadness [Visual 1].svgm";
        case TrackId::VISUAL2:     return "27 Encounter [Visual 2].svgm";
        case TrackId::VISUAL3:     return "28 Light Room [Visual 3].svgm";
        case TrackId::VISUAL4:     return "29 Shooting Star [Visual 4].svgm";
        case TrackId::REST:        return "30 Embers [Rest].svgm";
        case TrackId::MENU:        return "31 Edge of the Night [Menu].svgm";
        case TrackId::HERO:        return "32 The Hero of Legend [Visual 5].svgm";
        default:                   return nullptr;
    }
}

// ---- Sound Test channel view -------------------------------------------------------------------------------
// UltimaChip R: channel names come from svgm (chip manifest); note starts are read from the register writes:
//   YM2608: 0x28 key on (FM1-6), 0x08-0x0A SSG volume + 0x07 mixer, 0x10 rhythm key (BD SD TOP HH TOM RIM),
//           port 1 0x00 bit 7 ADPCM-B start, 0x0B its level
//   S-DSP:  0x4C KON / 0x5C KOFF per voice, voice volume 0xv0 / 0xv1
//   DMG:    NRx4 trigger (0x14 / 0x19 / 0x1E / 0x23), envelope volume in NR12 / NR22 / NR32 / NR42
// YM2608 FM mode (PMD): the note of each part (FM1-6, SSG A-C, ADPCM, rhythm); a new note counts as a start.
void AudioEngine::setupChannelViewLocked() {
    pmdView_ = false;
    chan_.clear(); chanGroups_.clear(); ucChips_ = 0; ssgMix_ = 0x3F;
    std::memset(dspVol_, 0, sizeof(dspVol_));
    if (!svgm_) return;
    const uint32_t n = std::min<uint32_t>(svgm_chip_count(svgm_), 8);
    for (uint32_t c = 0; c < n; ++c) {
        svgm_chip_info ci{};
        if (svgm_chip_info_get(svgm_, c, &ci) != SVGM_OK) continue;
        ucChipType_[c] = ci.chip_type;
        ucBase_[c] = (int)chan_.size();
        ucChips_ = (int)c + 1;
        const char* cn = svgm_chip_name(ci.chip_type);
        chanGroups_.push_back(cn ? cn : "?");
        char nm[32];
        const uint32_t voices = svgm_channel_name(ci.chip_type, ci.rev_flags, 0, nm, sizeof nm);
        for (uint32_t v = 0; v < voices && chan_.size() < 64; ++v) {
            svgm_channel_name(ci.chip_type, ci.rev_flags, v, nm, sizeof nm);
            ChannelState cs; cs.name = nm; cs.group = (int)chanGroups_.size() - 1; cs.vol = 0.0f;
            chan_.push_back(cs);
        }
    }
}

// YM2608 writes -> channels base+0..15 (FM1-6, SSG-A..C, BD SD TOP HH TOM RIM, ADPCM), shared by both modes.
void AudioEngine::decodeYm2608Locked(int base, uint16_t reg, uint8_t val) {
    auto ch = [&](int i) -> ChannelState* { int k = base + i; return (k >= 0 && k < (int)chan_.size()) ? &chan_[k] : nullptr; };
    auto start = [&](int i, float vol) { if (auto* c = ch(i)) { c->hits++; c->on = true; if (vol >= 0) c->vol = vol; } };
    if (reg == 0x28) {
        const int c = val & 7, idx = c < 3 ? c : (c >= 4 && c <= 6 ? c - 1 : -1);
        if (idx >= 0) { if (val & 0xF0) start(idx, 1.0f); else if (auto* p = ch(idx)) p->on = false; }
    } else if (reg == 0x07) {
        ssgMix_ = val;
    } else if (reg >= 0x08 && reg <= 0x0A) {
        const int i = reg - 0x08;
        const bool audible = ((ssgMix_ >> i) & 9) != 9;   // tone or noise enabled (active low)
        const float v = (val & 0x10) ? 1.0f : (val & 0x0F) / 15.0f;
        if (auto* p = ch(6 + i)) {
            const bool now = audible && v > 0.0f;
            if (now && !p->on) p->hits++;
            p->on = now; p->vol = v;
        }
    } else if (reg == 0x10) {
        if (!(val & 0x80)) for (int b = 0; b < 6; ++b) if (val & (1 << b)) { start(9 + b, 1.0f); if (auto* p = ch(9 + b)) p->on = false; }
    } else if (reg == 0x100) {
        if (val & 0x80) start(15, -1.0f); else if (auto* p = ch(15)) p->on = false;
    } else if (reg == 0x10B) {
        if (auto* p = ch(15)) p->vol = val / 255.0f;
    }
}

// PMD (YM2608 FM mode) calls this from OPNAW::SetReg (tools/patches/pmdmini_rusty.patch), inside mix() / pmd_play
// with mtx_ held.
void AudioEngine::pmdRegTap(unsigned addr, unsigned data) {
    AudioEngine* self = gPmdTapOwner;
    if (!self || !self->pmdView_) return;
    self->decodeYm2608Locked(0, (uint16_t)addr, (uint8_t)data);
}

void AudioEngine::svgmWriteTap(void* user, uint32_t chip, uint16_t reg, uint8_t val, uint64_t) {
    auto* self = static_cast<AudioEngine*>(user);
    if ((int)chip >= self->ucChips_) return;
    const int base = self->ucBase_[chip];
    auto ch = [&](int i) -> ChannelState* { int k = base + i; return (k >= 0 && k < (int)self->chan_.size()) ? &self->chan_[k] : nullptr; };
    auto start = [&](int i, float vol) { if (auto* c = ch(i)) { c->hits++; c->on = true; if (vol >= 0) c->vol = vol; } };
    switch (self->ucChipType_[chip]) {
        case 4:   // YM2608
            self->decodeYm2608Locked(base, reg, val);
            break;
        case 16:  // S-DSP
            if (reg == 0x4C) { for (int v = 0; v < 8; ++v) if (val & (1 << v)) start(v, -1.0f); }
            else if (reg == 0x5C) { for (int v = 0; v < 8; ++v) if (val & (1 << v)) if (auto* p = ch(v)) p->on = false; }
            else if (reg < 0x80 && (reg & 0x0F) <= 1) {
                const int v = reg >> 4;
                self->dspVol_[v][reg & 1] = (int8_t)val;
                if (auto* p = ch(v)) p->vol = std::min(1.0f, std::max(std::abs((int)self->dspVol_[v][0]), std::abs((int)self->dspVol_[v][1])) / 100.0f);
            }
            break;
        case 17: { // DMG (registers 0x10..0x26 as NR10..NR52)
            static const int kTrig[4] = { 0x14, 0x19, 0x1E, 0x23 }, kEnv[4] = { 0x12, 0x17, 0x1C, 0x21 };
            for (int i = 0; i < 4; ++i) {
                if (reg == kEnv[i]) {
                    if (auto* p = ch(i)) p->vol = (i == 2) ? (((val >> 5) & 3) ? 1.0f / ((val >> 5) & 3) : 0.0f) : ((val >> 4) / 15.0f);
                } else if (reg == kTrig[i] && (val & 0x80)) {
                    start(i, -1.0f);
                    if (auto* p = ch(i)) p->on = false;   // envelope / length run on their own: shown as a decaying hit
                }
            }
            break;
        }
        default: break;
    }
}

void AudioEngine::channelSnapshot(std::vector<ChannelState>& out, std::vector<std::string>& groups) {
    if (!mtx_.try_lock()) return;
    std::lock_guard<AudioMutex> lock(mtx_, std::adopt_lock);
    out.clear(); groups.clear();
    if (svgm_ && activeUsingSvgm_.load()) { out = chan_; groups = chanGroups_; return; }
    if (activeUsingCd_.load() || !pmdPlaying_) return;
    if (!pmdView_) {   // same 16 channels as the YM2608 of UltimaChip R, fed by the PMD register tap
        static const char* kNames[16] = { "FM1", "FM2", "FM3", "FM4", "FM5", "FM6", "SSG-A", "SSG-B", "SSG-C",
                                          "BD", "SD", "TOP", "HH", "TOM", "RIM", "ADPCM" };
        chan_.clear(); chanGroups_.assign(1, "YM2608 (PMD)"); ssgMix_ = 0x3F;
        for (const char* n : kNames) { ChannelState c; c.name = n; c.vol = 0.0f; chan_.push_back(c); }
        pmdView_ = true;
    }
    out = chan_; groups = chanGroups_;
}

void AudioEngine::stopSvgmLocked() {
    if (svgm_) { svgm_player_destroy(svgm_); svgm_ = nullptr; }
    chan_.clear(); chanGroups_.clear(); ucChips_ = 0; pmdView_ = false;
    activeUsingSvgm_.store(false);
}

void AudioEngine::useCoresLocked(bool light) {
    const platform::Traits& t = platform::traits();
    static const char* test = std::getenv("RUSTY_CORES");      // test: "dmg=direct"
    cores::use(std::string(t.cores) + " " + (light ? t.coresLight : "") + " " + (test ? test : ""));
    tooSlow_ = false; busy_ = 0.0f;
}
void AudioEngine::setCoreChoice(int choice) {
    std::lock_guard<AudioMutex> lock(mtx_);
    coreChoice_ = platform::traits().coresChoice ? choice : 0;
    useCoresLocked(coreChoice_ == 2);
    if (svgm_) startSvgmLocked(currentTrack_);
}
std::string AudioEngine::cores() { std::lock_guard<AudioMutex> lock(mtx_); return cores::used(); }

bool AudioEngine::startSvgmLocked(TrackId id) {
    stopSvgmLocked();
    if (tooSlow_ && coreChoice_ == 0 && platform::traits().coresChoice) {
        useCoresLocked(true);
        std::printf("[UltimaChip R] this machine is slow: %s\n", cores::used().c_str());
    }
    const char* fn = svgmFileName(id);
    if (!fn) return false;
    if (!songBytes_.empty()) { svgmData_ = std::move(songBytes_); songBytes_.clear(); }        // read ahead (prepareSong)
    else if (!readSongFile(ucDir_ + "/" + fn, svgmData_)) return false;
    if (svgm_player_create(svgmData_.data(), svgmData_.size(), (uint32_t)SR, &svgm_) != SVGM_OK || !svgm_) {
        svgm_ = nullptr;
        return false;
    }
    setupChannelViewLocked();
    svgm_set_write_tap(svgm_, &AudioEngine::svgmWriteTap, this);
    if (svgm_start_track(svgm_, 0, 0, 0.0) != SVGM_OK) { stopSvgmLocked(); return false; }
    activeUsingSvgm_.store(true);
    std::printf("[UltimaChip R] %s\n", fn);
    return true;
}

void AudioEngine::setMusicMode(int mode) {
    dropSong();
    if (mode == 1 && !cdAny_) mode = musicMode() == 2 ? 0 : 2;     // a package without the CD songs: UltimaChip R in their place
    if (mode == 2 && !ucAny_) mode = 0;
    TrackId cur;
    cur = currentTrack_;                                        // only the game itself changes it: no lock to read it
    OggStream* fresh = (mode == 1 && cur != cdStreamId_) ? openCdStream(cur) : nullptr;
    std::lock_guard<AudioMutex> lock(mtx_);
    ucMode_.store(mode == 2);
    useCdMode_.store(mode == 1);
    stopSvgmLocked();
    if (fresh) { if (cur == currentTrack_) installCdStreamLocked(cur, fresh); else oggClose(fresh); }
    bool useCd = mode == 1 && cdStream_ && cdStreamId_ == currentTrack_;
    activeUsingCd_.store(useCd);
    if (currentTrack_ == TrackId::NONE) return;
    if (mode == 2 && startSvgmLocked(currentTrack_)) {
        if (pmdPlaying_) { pmd_stop(); pmdPlaying_ = false; }
    } else if (!useCd && !cdWait_) {
        startPmdLocked(currentTrack_);
    } else if (pmdPlaying_) {
        pmd_stop();
        pmdPlaying_ = false;
    }
}

static bool musicLog() { static const bool on = std::getenv("RUSTY_MUSICLOG") != nullptr; return on; }

void AudioEngine::endFade(bool snap) {
    fadeT_ = fadeLen_ = 0.0f; fadeNext_ = TrackId::NONE;
    if (snap) fadeSnap_.store(true);
    fadeGain_.store(1.0f);
}

void AudioEngine::fadeOutMusic(float sec) { changeTrack(TrackId::NONE, sec); }

void AudioEngine::changeTrack(TrackId id, float sec) {
    TrackId cur;
    cur = currentTrack_;                                        // only the game itself changes it: no lock to read it
    if (cur == id) { if (fadeLen_ > 0.0f) endFade(false); return; }   // back to what still plays: up again
    if (cur == TrackId::NONE || sec <= 0.0f) { playTrack(id, false); return; }
    prepareSong(id);
    if (fadeLen_ > 0.0f) {                                            // already on its way down: only the goal changes
        fadeNext_ = id;
        if (sec < fadeLen_ - fadeT_) { const float k = fadeT_ / fadeLen_; fadeLen_ = sec / (1.0f - k); fadeT_ = k * fadeLen_; }
        return;
    }
    fadeT_ = 0.0f; fadeLen_ = sec; fadeNext_ = id;
    if (musicLog()) std::printf("[music] %8.2f fade %.2f s, then %d\n", musicClock_, sec, (int)id);
}

void AudioEngine::tickMusic(float dt) {
    musicClock_ += dt;
    if (const int w = cdWait_.load()) {                               // here now, or not to be had: play it, or what stands in for it
        if (musicMode() != 1 || w != (int)currentTrack_) cdWait_ = 0;
        else if (platform::traits().fetched(cdPath_[w].c_str()) != 0) setMusicMode(1);
    }
    if (songLate_ && songDone_.load()) {                              // its file is here now
        const TrackId id = songId_;
        TrackId cur;
        cur = currentTrack_;                                        // only the game itself changes it: no lock to read it
        std::vector<uint8_t> bytes = takeSong();
        if (cur == id) startTrack(id, std::move(bytes));
    }
    if (fadeLen_ <= 0.0f) return;
    fadeT_ += dt;
    if (fadeT_ >= fadeLen_) { const TrackId next = fadeNext_; playTrack(next, false); return; }
    const float left = 1.0f - fadeT_ / fadeLen_;
    fadeGain_.store(left * left);
}

void AudioEngine::stopMusic() {
    songLate_ = false;
    endFade(true);
    std::lock_guard<AudioMutex> lock(mtx_);
    currentTrack_ = TrackId::NONE;
    activeUsingCd_.store(false);
    stopSvgmLocked();
    if (pmdPlaying_) {
        pmd_stop();
        pmdPlaying_ = false;
    }
}

// The songs are files of up to 8 MB. Read by the game itself they stopped the picture at every change of the music, so a thread of its own
// reads them while the old song fades; if it is not ready by then, the new one starts a moment later.
int AudioEngine::songSource(TrackId id) const { return id == TrackId::NONE ? 0 : id > TrackId::COUNT || ucMode_.load() ? 2 : useCdMode_.load() ? 1 : 0; }

void AudioEngine::prepareSong(TrackId id) {
    const int from = songSource(id);
    if (songThread_ && songId_ == id && songFrom_ == from) return;
    dropSong();
    if (!from || !platform::traits().threads || platform::traits().fetched) return;
    const char* fn = from == 2 ? svgmFileName(id) : nullptr;
    songPath_ = from == 2 ? (fn ? ucDir_ + "/" + fn : "") : (int)id < (int)TrackId::COUNT ? cdPath_[(int)id] : "";
    if (songPath_.empty()) return;
    songId_ = id; songFrom_ = from; songDone_ = false;
    songThread_ = SDL_CreateThread([](void* me) {
        auto* self = static_cast<AudioEngine*>(me);
        platform::ownThread(platform::Work::BACKGROUND);
        readSongFile(self->songPath_, self->songRead_);
        self->songDone_ = true;
        return 0;
    }, "RustySong", this);
}

std::vector<uint8_t> AudioEngine::takeSong() {
    if (songThread_) SDL_WaitThread(songThread_, nullptr);
    songThread_ = nullptr; songLate_ = false; songId_ = TrackId::NONE;
    return std::move(songRead_);
}

void AudioEngine::dropSong() { takeSong(); songRead_ = {}; }

void AudioEngine::playTrack(TrackId id, bool now, float level) {
    bool same;
    same = currentTrack_ == id;                                        // only the game itself changes it: no lock to read it
    songLevel_.store(level);
    if (same) { if (fadeLen_ > 0.0f) endFade(false); return; }
    if (musicLog()) std::printf("[music] %8.2f -> %d%s\n", musicClock_, (int)id, fadeLen_ > 0.0f && fadeT_ < fadeLen_ ? " (fade cut)" : "");
    if (!now || (songThread_ && songId_ == id)) prepareSong(id); else dropSong();
    if (songThread_ && !now && !songDone_.load()) {                   // silence until it is read
        songLate_ = true;
        std::lock_guard<AudioMutex> lock(mtx_);
        endFade(true);
        currentTrack_ = id;
        installCdStreamLocked(id, nullptr);
        stopSvgmLocked();
        activeUsingCd_.store(false);
        if (pmdPlaying_) { pmd_stop(); pmdPlaying_ = false; }
        return;
    }
    startTrack(id, songThread_ ? takeSong() : std::vector<uint8_t>());
}

void AudioEngine::startTrack(TrackId id, std::vector<uint8_t> bytes) {
    OggStream* fresh = nullptr;
    int rate = 0;
    if (useCdMode_.load() && !ucMode_.load() && id <= TrackId::COUNT) { fresh = bytes.empty() ? openCdStream(id) : oggOpenBytes(std::move(bytes), rate); bytes.clear(); }
    std::lock_guard<AudioMutex> lock(mtx_);
    songBytes_ = std::move(bytes);
    endFade(true);
    currentTrack_ = id;
    installCdStreamLocked(id, fresh);
    stopSvgmLocked();
    if (id == TrackId::NONE) {
        activeUsingCd_.store(false);
        if (pmdPlaying_) { pmd_stop(); pmdPlaying_ = false; }
        return;
    }
    const bool logo = id > TrackId::COUNT;                            // made for the virtual card, no other version exists
    if ((logo || ucMode_.load()) && (startSvgmLocked(id) || logo)) {
        activeUsingCd_.store(false);
        if (musicLog()) std::printf("[music] on the virtual card: %s\n", svgmFileName(id));
        if (pmdPlaying_) { pmd_stop(); pmdPlaying_ = false; }
        return;
    }
    bool useCd = useCdMode_.load() && cdStream_ != nullptr;
    activeUsingCd_.store(useCd);
    if (!useCd && !cdWait_) {
        startPmdLocked(id);
    } else if (pmdPlaying_) {
        pmd_stop();
        pmdPlaying_ = false;
    }
}

void AudioEngine::setCdMode(bool enabled) {
    dropSong();
    TrackId cur;
    cur = currentTrack_;                                        // only the game itself changes it: no lock to read it
    OggStream* fresh = (enabled && cur != cdStreamId_) ? openCdStream(cur) : nullptr;
    std::lock_guard<AudioMutex> lock(mtx_);
    ucMode_.store(false);
    stopSvgmLocked();
    useCdMode_.store(enabled);
    if (fresh) { if (cur == currentTrack_) installCdStreamLocked(cur, fresh); else oggClose(fresh); }
    bool useCd = enabled && cdStream_ && cdStreamId_ == currentTrack_;
    activeUsingCd_.store(useCd);
    if (!useCd && !cdWait_ && currentTrack_ != TrackId::NONE) {
        startPmdLocked(currentTrack_);
    } else if ((useCd || cdWait_) && pmdPlaying_) {
        pmd_stop();
        pmdPlaying_ = false;
    }
}

void AudioEngine::playVoice(int voiceId) {
    if (voiceId < 0 || voiceId > 71) {
        stopVoice();
        return;
    }
    char path[128];
    std::snprintf(path, sizeof(path), "%s/voice_%02d.wav", voicesDir_.c_str(), voiceId);
    WavData loaded;
    // CD mode: the clip restored to 48 kHz full band (assets/voices_cd, tools/restore_voices_sidon.py); FM / PC-98
    // and a missing file keep the original 8 kHz 4-bit recording.
    bool got = false;
    if (useCdMode_.load()) {
        char cdPath[160];
        std::snprintf(cdPath, sizeof(cdPath), "%s_cd/voice_%02d.wav", voicesDir_.c_str(), voiceId);
        got = loadWavInto(cdPath, loaded);
    }
    if (!got && !loadWavInto(path, loaded)) return;
    if (std::getenv("RUSTY_VOICELOG")) std::fprintf(stderr, "[voice] %d %s\n", voiceId, loaded.filename.c_str());   // test
    if (dev_ == 0) return;   // no audio device: the mixer never runs, VISUAL's WAITVOICE must not wait forever
    std::lock_guard<AudioMutex> lock(mtx_);
    activeVoice_ = std::move(loaded);
    voiceCursor_ = 0;
    voicePlaying_.store(true);
}

float AudioEngine::voiceSeconds(int voiceId) {
    if (voiceId < 0 || voiceId > 71) return 0.0f;
    char path[128];
    std::snprintf(path, sizeof(path), "%s/voice_%02d.wav", voicesDir_.c_str(), voiceId);   // the 1993 clip: the restored one says the same at the same pace
    WavData w;
    if (!loadWavInto(path, w)) return 0.0f;
    int peak = 0;
    for (int16_t s : w.samples) peak = std::max(peak, std::abs((int)s));
    size_t end = w.samples.size();
    while (end > 0 && std::abs((int)w.samples[end - 1]) < peak / 12) --end;
    return (float)(end / 2) / (float)SR;
}

void AudioEngine::stopAllSfx() {
    {
        std::lock_guard<AudioMutex> qlock(sfxCmdMtx_);
        pendingSfx_.clear();
    }
    std::lock_guard<AudioMutex> lock(mtx_);
    sfxPool_.clear();
    if (snesSfx_) snesSfx_->stopAll();
}

void AudioEngine::stopVoice() {
    std::lock_guard<AudioMutex> lock(mtx_);
    voicePlaying_.store(false);
    voiceCursor_ = 0;
}

// FM / CD mode: an UltimaChip-only slot plays the PC-98 effect it replaces (COUNT = silent).
static SfxId sfxFallback(SfxId id) {
    switch (id) {
        case SfxId::EXPLODE_SMALL: case SfxId::EXPLODE_CHAIN: case SfxId::COLLAPSE:
        case SfxId::BOSS_BLAST: case SfxId::BOSS_STOMP:            return SfxId::EXPLODE;
        case SfxId::CRUMBLE:                                       return SfxId::BREAK;
        case SfxId::ENEMY_HURT: case SfxId::BOSS_HURT:             return SfxId::HIT;
        case SfxId::THUNDER:                                       return SfxId::LIGHTNING;
        case SfxId::GATE_OPEN: case SfxId::GATE_SWING:             return SfxId::POWERUP;
        default:                                                   return SfxId::COUNT;
    }
}

// UltimaChip R effects: the original effect numbers the game plays (JO / ENEMYn API B 0x0C, GAMES.PPS) are swapped
// for the SNES driver render of the same kind of sound where one exists in assets/sfx_snes; the rest are their
// PC-98 effect BRR-encoded into the S-DSP. PC-98 effect mode never comes here.
static SfxId ultimaChipEquivalent(SfxId id) {
    switch (id) {
        case SfxId::SSG_1B:        return SfxId::EXPLODE_SMALL;   // object / enemy blown up (explosion 0x12..0x14)
        case SfxId::SSG_16:        return SfxId::EXPLODE_CHAIN;   // boss dying: blast every 2 ticks
        case SfxId::BOSS_DEATH_FULL: return SfxId::EXPLODE_SMALL; // boss 7: one flower gone
        case SfxId::BOSS_DEATH:
        case SfxId::BOSS_DEATH_LOW: return SfxId::BOSS_BLAST;     // boss blow-up
        case SfxId::SSG_0B:        return SfxId::BOSS_HURT;       // boss / boss part hit
        case SfxId::SSG_17:        return SfxId::CRUMBLE;         // fragments scatter
        case SfxId::SSG_25:        return SfxId::BOSS_STOMP;      // heavy landing, screen shake
        case SfxId::SSG_12:        return SfxId::LAND;            // falling block / platform hits the floor
        case SfxId::SSG_1E:        return SfxId::COLLAPSE;        // bridge drains away
        case SfxId::SSG_11:        return SfxId::BOSS_GATE;       // door shuts (AddDoor, API A 0x43)
        default:                   return id;
    }
}

// PMD.COM's effect table (0x2224: priority byte + address, tools/re). The driver has one effect channel: a new effect
// starts only if its priority is not below the one still sounding (0x1C7). A PCM shout (GAMES.PPS / CLEAR.PPS) stops the
// effect (JO 0x6A1A) and nothing else starts until it is over (JO 0x69C4), hence kVoicePrio.
static constexpr int kVoicePrio = 100;
static constexpr int kSfxFade = 96;   // 2 ms
static int sfxPriority(SfxId id) {
    switch (id) {
        case SfxId::RUSTY_CRASH_RING: case SfxId::RUSTY_CRASH_SHIELD: case SfxId::RUSTY_CRASH_TIME: case SfxId::RUSTY_DEATH:
        case SfxId::BOSS_DEATH: case SfxId::BOSS_DEATH_LOW: case SfxId::BOSS_DEATH_FULL: case SfxId::STAGE_CLEAR_VOICE:
            return kVoicePrio;
        case SfxId::SSG_11: case SfxId::SSG_2D: case SfxId::POWERUP:
        case SfxId::GATE_OPEN: case SfxId::GATE_SWING: case SfxId::BOSS_GATE: case SfxId::BOSS_BLAST:
        case SfxId::BOSS_RUIN_A: case SfxId::BOSS_RUIN_B:
            return 16;
        case SfxId::SSG_21: case SfxId::SSG_25: case SfxId::SSG_2C: case SfxId::LIGHTNING: case SfxId::THUNDER:
        case SfxId::GIANT_ROAR: case SfxId::GIANT_GLASS: case SfxId::GIANT_SLAM: case SfxId::GIANT_LASER: case SfxId::GIANT_FIRE:
        case SfxId::GIANT_BOOM: case SfxId::GIANT_INHALE: case SfxId::GIANT_MOON:
        case SfxId::COLLAPSE: case SfxId::BOSS_STOMP: case SfxId::HURT: case SfxId::EXPLODE: case SfxId::BLOCK_SLAM: case SfxId::BLAST_NEAR: case SfxId::BLAST_DEEP:
        case SfxId::FLOWER_BURST: case SfxId::FLOWER_DEATH: case SfxId::CENTAUR_DEATH:
            return 14;
        case SfxId::SSG_1B: case SfxId::SSG_1C: case SfxId::BREAK: case SfxId::EXPLODE_SMALL:
        case SfxId::DEATH_BONE: case SfxId::DEATH_FLESH: case SfxId::DEATH_BEAST: case SfxId::DEATH_GHOST: case SfxId::DEATH_FLYER:
        case SfxId::DEATH_ARMOR: case SfxId::DEATH_STONE: case SfxId::DEATH_WATER: case SfxId::DEATH_FIRE:
        case SfxId::BREAK_BONES: case SfxId::BREAK_SKULLS: case SfxId::BREAK_STONE: case SfxId::BREAK_SPLAT: case SfxId::BREAK_SMASH:
        case SfxId::ICE: case SfxId::CHARGE: case SfxId::BREAK_GHOST: case SfxId::BEAST_A: case SfxId::BEAST_B: case SfxId::SPARK:
        case SfxId::KNOCK_OFF: case SfxId::BREAK_THING: case SfxId::BREAK_ARMOR: case SfxId::WAIL_F: case SfxId::WHIP_BLOCK: case SfxId::SPRING_SHOT:
        case SfxId::GATEAU_OUT: case SfxId::GATEAU_IN: case SfxId::GATEAU_FLEE:
            return 11;
        case SfxId::BOSS_CRY_1: case SfxId::BOSS_CRY_2: case SfxId::BOSS_CRY_3: case SfxId::BOSS_CRY_4: case SfxId::BOSS_CRY_5: case SfxId::BOSS_CRY_6:
        case SfxId::BOSS_CRY_7: case SfxId::BOSS_CRY_8: case SfxId::BOSS_CRY_9: case SfxId::BOSS_CRY_10: case SfxId::BOSS_CRY_11: case SfxId::BOSS_CRY_12:
            return 90;   // UltimaChip R: the blasts of its end never take the voice of the cry
        case SfxId::HISS: return 6;
        case SfxId::SSG_29: return 10;
        case SfxId::WHIP: case SfxId::SUBWEAPON: case SfxId::MAGIC: return 5;
        case SfxId::SSG_07: case SfxId::LAND: return 1;
        default: return 2;
    }
}

static bool fireSfx(SfxId id) { return id >= SfxId::LOOP_FIRE && id <= SfxId::FIRE_POP_4; }   // the camp fire: nothing of 1993 to stand aside for, so the S-DSP plays it in every mode
static bool ambientSfx(SfxId id) { return id == SfxId::LOOP_WIND || id == SfxId::LOOP_CAVE_A || id == SfxId::LOOP_CAVE_B || id == SfxId::LOOP_RAIN; }
static bool softSfx(SfxId id) { return id >= SfxId::STEP_PLATE_1 && id <= SfxId::CAPE_2; }

void AudioEngine::playQuiet(SfxId id, float gain, float pitchMul) {
    if (dev_ == 0) {
        std::lock_guard<AudioMutex> lock(mtx_);
        playQuietLocked(id, gain, pitchMul);
        return;
    }
    std::lock_guard<AudioMutex> qlock(sfxCmdMtx_);
    if (pendingSfx_.size() < 128) pendingSfx_.push_back({ PendingSfxCmd::QUIET, id, pitchMul, gain });
}

void AudioEngine::playQuietLocked(SfxId id, float gain, float pitchMul) {
    if ((!sfxUsesUltimaChip() && !fireSfx(id)) || !snesSfx_) return;
    // The other effects play at 0.3 to 0.46: what is asked for above 0.42 only comes a little closer, or it would drown the song and crack.
    if (gain > 0.42f) gain = 0.42f + (gain - 0.42f) * 0.15f;
    if (id == SfxId::GIANT_BOOM) gain *= 0.70f; else if (id == SfxId::THUNDER) gain *= 0.85f;      // dense and low: they carry far
    snesSfx_->playQuiet((int)id, std::min(1.0f, gain * (softSfx(id) ? volSoft_ : volSfx_).load()), pitchMul);
    static const bool logSfx = std::getenv("RUSTY_LOG_SFX") != nullptr;
    if (logSfx) std::fprintf(stderr, "[sfx] %d quiet\n", (int)id);
}

void AudioEngine::runMachine(SfxId loop, float gain) {
    if (dev_ == 0) {
        std::lock_guard<AudioMutex> lock(mtx_);
        runMachineLocked(loop, gain);
        return;
    }
    std::lock_guard<AudioMutex> qlock(sfxCmdMtx_);
    // Coalesce repeated machine updates for the same loop id so pendingSfx_ never grows
    for (auto& c : pendingSfx_) {
        if (c.kind == PendingSfxCmd::MACHINE && c.id == loop) { c.a = gain; return; }
    }
    if (pendingSfx_.size() < 128) pendingSfx_.push_back({ PendingSfxCmd::MACHINE, loop, gain, 0.0f });
}

void AudioEngine::runMachineLocked(SfxId loop, float gain) {
    if ((sfxUsesUltimaChip() || fireSfx(loop)) && snesSfx_) snesSfx_->setLoop((int)loop, gain * (ambientSfx(loop) ? volAmbient_ : volSfx_).load());
    static const bool logSfx = std::getenv("RUSTY_LOG_SFX") != nullptr;
    if (logSfx) std::fprintf(stderr, "[sfx] %d machine\n", (int)loop);
}

void AudioEngine::playSfx(SfxId id, float pitchMul, float gain) {
    if (dev_ == 0) {
        std::lock_guard<AudioMutex> lock(mtx_);
        playSfxLocked(id, pitchMul, gain);
        return;
    }
    std::lock_guard<AudioMutex> qlock(sfxCmdMtx_);
    if (pendingSfx_.size() < 128) pendingSfx_.push_back({ PendingSfxCmd::PLAY, id, pitchMul, gain });
}

void AudioEngine::drainPendingSfxLocked() {
    drainSfx_.clear();
    {
        std::lock_guard<AudioMutex> qlock(sfxCmdMtx_);
        if (!pendingSfx_.empty()) pendingSfx_.swap(drainSfx_);
    }
    for (const auto& c : drainSfx_) {
        if (c.kind == PendingSfxCmd::PLAY)         playSfxLocked(c.id, c.a, c.b);
        else if (c.kind == PendingSfxCmd::QUIET)   playQuietLocked(c.id, c.b, c.a);
        else if (c.kind == PendingSfxCmd::MACHINE) runMachineLocked(c.id, c.a);
        else if (c.kind == PendingSfxCmd::OTHER)   playOtherLocked((int)c.a);
    }
}

void AudioEngine::playOther(int n) {
    if (dev_ == 0) {
        std::lock_guard<AudioMutex> lock(mtx_);
        playOtherLocked(n);
        return;
    }
    std::lock_guard<AudioMutex> qlock(sfxCmdMtx_);
    if (pendingSfx_.size() < 128) pendingSfx_.push_back({ PendingSfxCmd::OTHER, SfxId::COUNT, (float)n, 1.0f });
}

void AudioEngine::playOtherLocked(int n) {
    if (n < 0 || n >= (int)otherSfx_.size() || !otherSfx_[n].loaded) return;
    for (auto& o : sfxPool_) if (o.fade <= 0 && o.other && (o.slot >= 0x100) == (n >= 0x100)) o.fade = kSfxFade;      // one channel for the effects of the driver, another for the voices: a blow does not cut a shout short
    ActiveSfx s;
    s.slot = n; s.other = s.active = true; s.extra = true; s.gain = 0.40f;
    sfxPool_.push_back(s);
    static const bool log = std::getenv("RUSTY_LOG_SFX") != nullptr;
    if (log) std::fprintf(stderr, "[sfx] other %02x\n", n);
}

void AudioEngine::playSfxLocked(SfxId id, float pitchMul, float gain) {
    const bool rumble = id == SfxId::SSG_16;   // asked for on every tick (a dying boss, the lava arches): blasts that ring out
    if (sfxUsesUltimaChip() && snesSfx_) {
        SfxId u = ultimaChipEquivalent(id);
        if (u != id && snesSfx_->has((int)u)) id = u;
    }
    int slot = (int)id;
    if (slot < 0 || slot >= (int)SfxId::COUNT) return;
    bool uc = sfxUsesUltimaChip() && snesSfx_ && snesSfx_->has(slot);
    if (!uc && !sfxBanks_[slot].loaded) {
        SfxId fb = sfxFallback(id);
        if (fb == SfxId::COUNT || !sfxBanks_[(int)fb].loaded) return;
        id = fb; slot = (int)fb;
        uc = sfxUsesUltimaChip() && snesSfx_ && snesSfx_->has(slot);
    }

    ActiveSfx s;
    s.slot = slot;
    s.cursor = 0;
    s.cd = useCdMode_.load() && (size_t)slot < sfxCdBanks_.size() && sfxCdBanks_[(size_t)slot].loaded;
    // Balanced, quiet PCM voice & SFX attenuation so PCM voices never clip or overpower music!
    if (id == SfxId::STAGE_CLEAR_VOICE) s.gain = 0.28f;
    else if (id == SfxId::CLAB_BOOT)    s.gain = 0.36f;
    else if (id == SfxId::OP_CLIMAX_PCM)s.gain = 0.44f;
    else if (id == SfxId::ADPCM_DRUM)   s.gain = 0.36f;
    else if (id == SfxId::MENU_MOVE)    s.gain = 0.28f;
    else if (id == SfxId::MENU_OK)      s.gain = 0.34f;
    else if (id == SfxId::HURT)         s.gain = 0.42f;
    else if (id >= SfxId::BOSS_CRY_1 && id <= SfxId::BOSS_CRY_12) s.gain = 0.24f;   // under the blow-up
    else                                s.gain = 0.40f;
    s.active = true;
    if (uc) {
        // UltimaChip R: S-DSP effects (sources peak-normalised to 0.7) sit under the music; echo adds
        // body. Movement cues (jump / land) are only soft hints.
        float g = s.gain;
        switch (id) {
            case SfxId::JUMP:          g = 0.22f; break;
            case SfxId::LAND:          g = 0.30f; break;
            case SfxId::HIT:           g = 0.38f; break;
            case SfxId::ENEMY_HURT:    g = 0.38f; break;
            case SfxId::BOSS_HURT:     g = 0.36f; break;
            case SfxId::GIANT_SLAM:    g = 0.34f; break;
            case SfxId::GIANT_GLASS: case SfxId::GIANT_LASER: g = 0.32f; break;
            case SfxId::PICKUP: case SfxId::POWERUP: case SfxId::MENU_OK: g = 0.36f; break;
            case SfxId::GATE_SWING: case SfxId::GATE_OPEN: case SfxId::BOSS_GATE: g = 0.42f; break;
            case SfxId::COLLAPSE: case SfxId::BOSS_BLAST: case SfxId::THUNDER: g = 0.46f; break;
            case SfxId::DEATH_BONE: case SfxId::DEATH_FLESH: case SfxId::DEATH_BEAST: case SfxId::DEATH_GHOST: case SfxId::DEATH_FLYER:
            case SfxId::DEATH_ARMOR: case SfxId::DEATH_STONE: case SfxId::DEATH_WATER: case SfxId::DEATH_FIRE: g = 0.42f; break;
            case SfxId::BOSS_RUIN_A: case SfxId::BOSS_RUIN_B: g = 0.46f; break;
            case SfxId::CHARGE:        g = 0.30f; break;
            case SfxId::BLAST_NEAR: case SfxId::BLOCK_SLAM: case SfxId::JET_FIRE: g = 0.31f; break;   // dense, they carry far enough
            case SfxId::GATE_CREAK: case SfxId::DOOR_KEY: g = 0.26f; break;
            case SfxId::HISS: case SfxId::PETALS_1: case SfxId::PETALS_2: case SfxId::PETALS_3: case SfxId::PETALS_4: g = id == SfxId::HISS ? 0.18f : 0.35f; break;   // under everything else
            case SfxId::BREAK_BONES: case SfxId::BREAK_SKULLS: case SfxId::BREAK_STONE: case SfxId::BREAK_SPLAT: case SfxId::BREAK_SMASH: case SfxId::BREAK_GHOST:
            case SfxId::BREAK_ARMOR: case SfxId::BREAK_THING: case SfxId::KNOCK_OFF: case SfxId::BEAST_A: case SfxId::BEAST_B: case SfxId::SPARK: case SfxId::ICE:
                g = 0.30f; break;
            default: break;
        }
        const bool took = snesSfx_->play(slot, std::min(1.0f, g * gain * volSfx_.load()), 0.0f, rumble ? pitchMul * (0.90f + 0.05f * (float)(std::rand() % 5)) : pitchMul, rumble ? 1 : sfxPriority(id), rumble ? 0.26f : 0.05f);
        static const bool logSfx = std::getenv("RUSTY_LOG_SFX") != nullptr;   // test: which effects sound
        if (logSfx) std::fprintf(stderr, "[sfx] %d %s\n", slot, took ? "on" : "busy");
        return;
    }
    s.gain *= gain;
    s.prio = sfxPriority(id);
    s.extra = (id >= SfxId::BOSS_CRY_1 && id <= SfxId::BOSS_CRY_12) || id >= SfxId::BOOK_OPEN || id == SfxId::CLAB_BOOT || id == SfxId::OP_CLIMAX_PCM
           || id == SfxId::ADPCM_DRUM || id == SfxId::LOGO_CHIME;
    for (auto& o : sfxPool_) {
        if (o.fade > 0 || o.other || o.extra != s.extra) continue;
        if (!s.extra && s.prio < o.prio) return;   // the channel is busy with something more important
        o.fade = kSfxFade;                          // one effect at a time; a short fade so the cut does not click
    }
    static const bool logPcm = std::getenv("RUSTY_LOG_SFX") != nullptr;
    if (logPcm) std::fprintf(stderr, "[sfx] %d recorded\n", slot);
    sfxPool_.push_back(s);
}

void SDLCALL AudioEngine::audioCallback(void* userdata, Uint8* stream, int len) {
    auto* self = static_cast<AudioEngine*>(userdata);
    if (!self->audioThreadPinned_.exchange(true)) platform::ownThread(platform::Work::SOUND);
    const Uint64 t0 = SDL_GetPerformanceCounter();
    int16_t* out = reinterpret_cast<int16_t*>(stream);
    int frames = len / (2 * (int)sizeof(int16_t));
    self->mix(out, frames);
    const double spent = (double)(SDL_GetPerformanceCounter() - t0) / (double)SDL_GetPerformanceFrequency();
    platform::worked(spent);
    const float block = (float)frames / (float)SR;
    self->busy_ += ((float)spent / block - self->busy_) * std::min(1.0f, block / 2.0f);      // over about two seconds: one late block is no proof
    static const float limit = std::getenv("RUSTY_SLOWSOUND") ? 0.001f : 0.8f;              // test: as if on a slow machine
    if (self->activeUsingSvgm_.load() && self->busy_ > limit) self->tooSlow_ = true;
}

bool AudioEngine::cdJinglePlaying() {
    std::lock_guard<AudioMutex> lock(mtx_);
    return activeUsingCd_.load() && cdStream_ && cdStreamId_ == currentTrack_ && !cdStreamEnded_;
}

void AudioEngine::mix(int16_t* out, int frames) {
    mtx_.lockLast();
    std::lock_guard<AudioMutex> lock(mtx_, std::adopt_lock);
    drainPendingSfxLocked();
    bool cdMode = useCdMode_.load();
    int tidx = (int)currentTrack_;
    bool useSvgm = svgm_ != nullptr;
    bool useCd = !useSvgm && cdMode && tidx > 0 && tidx < (int)TrackId::COUNT && cdStream_ && cdStreamId_ == currentTrack_;
    activeUsingCd_.store(useCd);
    if (useSvgm) {
        if ((int)svgmBuf_.size() < frames * 2) svgmBuf_.resize((size_t)frames * 2);
        uint32_t got = svgm_render(svgm_, svgmBuf_.data(), (uint32_t)frames);
        for (int i = (int)got * 2; i < frames * 2; ++i) svgmBuf_[i] = 0;
    }

    if (!useCd && pmdPlaying_) {
        if ((int)pmdBuf_.size() < frames * 2) pmdBuf_.resize((size_t)frames * 2);
        pmd_renderer(pmdBuf_.data(), frames);
    }

    if (useCd) {
        // stream this block; the long tracks loop from the start, the jingles (clear, eyecatch, game over) play once
        const bool once = currentTrack_ == TrackId::STAGE_CLEAR || currentTrack_ == TrackId::ALL_CLEAR
                       || currentTrack_ == TrackId::EYECATCH || currentTrack_ == TrackId::GAME_OVER
                       || currentTrack_ == TrackId::CLAB_LOGO;
        if ((int)cdBuf_.size() < frames * 2) cdBuf_.resize((size_t)frames * 2);
        int got = 0;
        for (int guard = 0; got < frames && guard < 4; ++guard) {
            if (cdStreamEnded_) break;
            const int n = readCd(cdBuf_.data() + got * 2, frames - got);
            got += n;
            if (n <= 0) { if (once) cdStreamEnded_ = true; else oggRewind(cdStream_); }
        }
        std::fill(cdBuf_.begin() + got * 2, cdBuf_.begin() + frames * 2, (int16_t)0);
        // The PC-98 eyecatch song ends on a voice from EC.PPS (sample #6, at 5.97 s, a second after the last busy
        // bar, over the closing chord). The CD arrangement has no PPS part: the voice, as PMD renders it, comes in
        // the same way - over the decay after the arrangement's last hit at 9.85 s.
        if ((int)cdOverBuf_.size() < frames * 2) cdOverBuf_.resize((size_t)frames * 2);
        std::fill(cdOverBuf_.begin(), cdOverBuf_.begin() + frames * 2, 0.0f);
        if (currentTrack_ == TrackId::EYECATCH && !ecVoice_.samples.empty()) {
            static const int64_t kStart = (int64_t)(9.90 * SR);
            const int64_t vlen = (int64_t)ecVoice_.samples.size() / 2;
            for (int i = 0; i < frames; ++i) {
                const int64_t k = cdPos_ + i - kStart;
                if (k < 0 || k >= vlen) continue;
                cdOverBuf_[i * 2] = ecVoice_.samples[(size_t)k * 2] / 32768.0f * 0.86f;   // PMD's mix level
                cdOverBuf_[i * 2 + 1] = ecVoice_.samples[(size_t)k * 2 + 1] / 32768.0f * 0.86f;
            }
        }
        // CD logo jingle (a remake): the choir falls quiet at 3.0 s - the restored "C-Lab" voice comes in there,
        // as on the PC-98 the voice follows the FM jingle.
        if (currentTrack_ == TrackId::CLAB_LOGO && !clabVoiceCd_.samples.empty()) {
            static const int64_t kStart = (int64_t)(3.00 * SR);
            const int64_t vlen = (int64_t)clabVoiceCd_.samples.size() / 2;
            for (int i = 0; i < frames; ++i) {
                const int64_t k = cdPos_ + i - kStart;
                if (k < 0 || k >= vlen) continue;
                cdOverBuf_[i * 2] += clabVoiceCd_.samples[(size_t)k * 2] / 32768.0f * 0.55f;
                cdOverBuf_[i * 2 + 1] += clabVoiceCd_.samples[(size_t)k * 2 + 1] / 32768.0f * 0.55f;
            }
        }
        cdPos_ += frames;
    }

    bool snesActive = snesSfx_ && snesSfx_->active();
    if (snesActive) {
        if ((int)sfxBus_.size() < frames * 2) sfxBus_.resize((size_t)frames * 2);
        std::fill(sfxBus_.begin(), sfxBus_.begin() + frames * 2, 0.0f);
        snesSfx_->mixInto(sfxBus_.data(), frames, 1.0f);
    }

    bool duckForVoice = voicePlaying_.load();
    const float loud = platform::traits().loudness;
    float bgmDuck = (duckForVoice ? 0.58f : 1.0f) * volMusic_.load();
    const float volFx = volSfx_.load();
    const float kPmdGain = 1.8f * pmdLevel_;
    float peak = 0.0f, minGain = 1.0f;
    const float fadeTo = fadeGain_.load() * songLevel_.load();
    if (fadeSnap_.exchange(false)) fadeNow_ = fadeTo;
    static const float kFadeStep = 1.0f / (0.05f * (float)SR);   // the ramp between two frames of the game

    for (int i = 0; i < frames; ++i) {
        float l = 0.0f, r = 0.0f;
        fadeNow_ += std::clamp(fadeTo - fadeNow_, -kFadeStep, kFadeStep);
        if (useSvgm) {
            // UltimaChip R renders around -21 dBFS (peaks ~0.5): lift it ~5 dB, tanh catches the peaks.
            l = (svgmBuf_[i * 2] / 32768.0f) * 1.55f * bgmDuck;
            r = (svgmBuf_[i * 2 + 1] / 32768.0f) * 1.55f * bgmDuck;
        } else if (useCd) {
            l = (cdBuf_[i * 2] / 32768.0f) * 0.56f * bgmDuck + cdOverBuf_[i * 2];
            r = (cdBuf_[i * 2 + 1] / 32768.0f) * 0.56f * bgmDuck + cdOverBuf_[i * 2 + 1];
        } else if (pmdPlaying_) {
            l = (pmdBuf_[i * 2] / 32768.0f) * kPmdGain * bgmDuck;
            r = (pmdBuf_[i * 2 + 1] / 32768.0f) * kPmdGain * bgmDuck;
        }

        l *= fadeNow_; r *= fadeNow_;

        if (voicePlaying_.load()) {
            if (voiceCursor_ + 1 < activeVoice_.samples.size()) {
                l += (activeVoice_.samples[voiceCursor_] / 32768.0f) * 0.62f;
                r += (activeVoice_.samples[voiceCursor_ + 1] / 32768.0f) * 0.62f;
                voiceCursor_ += 2;
            } else {
                voicePlaying_.store(false);
            }
        }

        float fl = 0.0f, fr = 0.0f;   // effects bus
        for (auto& s : sfxPool_) {
            if (!s.active) continue;
            const WavData& w = s.other ? otherSfx_[s.slot] : s.cd ? sfxCdBanks_[s.slot] : sfxBanks_[s.slot];
            const auto& buf = w.samples;
            if (int v; !w.packed.empty()) {
                if (!s.packed.next(w.packed, brr::stepOf(w.packed, (int)SR), v)) { s.active = false; continue; }
                const float g = (s.fade > 0 ? s.gain * (float)s.fade / kSfxFade : s.gain) * volFx * (1.0f / 32768.0f);
                fl += (float)v * g; fr += (float)v * g;
                if (s.fade > 0 && --s.fade == 0) s.active = false;
            } else if (s.cursor + 1 < buf.size()) {
                const float g = (s.fade > 0 ? s.gain * (float)s.fade / kSfxFade : s.gain) * volFx;
                fl += (buf[s.cursor] / 32768.0f) * g;
                fr += (buf[s.cursor + 1] / 32768.0f) * g;
                s.cursor += 2;
                if (s.fade > 0 && --s.fade == 0) s.active = false;
            } else {
                s.active = false;
            }
        }

        if (snesActive) {
            fl += sfxBus_[i * 2];
            fr += sfxBus_[i * 2 + 1];
        }

        static const bool stage = std::getenv("RUSTY_LOG_LOUD") != nullptr;      // test: how hard each step of the mix is driven, second by second
        static struct { float song = 0, fx = 0, sum = 0, gFx = 1, gOut = 1; double song2 = 0, fx2 = 0; int cut = 0, n = 0; } st;
        if (stage) { st.song = std::max(st.song, std::fabs(l)); st.fx = std::max(st.fx, std::fabs(fl)); st.song2 += l * l; st.fx2 += fl * fl; if (useSvgm && std::abs((int)svgmBuf_[i * 2]) >= 32760) ++st.cut; }
        // The effects get their own ceiling, so a pile of them never pumps the music; then one for the whole mix.
        fxLimiter_.process(fl, fr);
        l = (l + fl) * loud; r = (r + fr) * loud;
        if (stage) st.sum = std::max(st.sum, std::fabs(l));
        outLimiter_.process(l, r);
        if (stage) {
            st.gFx = std::min(st.gFx, fxLimiter_.gain()); st.gOut = std::min(st.gOut, outLimiter_.gain());
            if (++st.n == (int)SR) { std::fprintf(stderr, "[loud] song peak %.2f rms %.1f cut %d | effects peak %.2f rms %.1f held %.1f | sum %.2f held %.1f dB\n", st.song, 10 * std::log10(st.song2 / SR + 1e-9), st.cut, st.fx, 10 * std::log10(st.fx2 / SR + 1e-9), 20 * std::log10(st.gFx), st.sum, 20 * std::log10(st.gOut)); st = {}; }
        }
        peak = std::max(peak, std::max(std::fabs(l), std::fabs(r)));
        minGain = std::min(minGain, outLimiter_.gain() * fxLimiter_.gain());
        out[i * 2]     = (int16_t)(l * 32767.0f);
        out[i * 2 + 1] = (int16_t)(r * 32767.0f);
    }

    sfxPool_.erase(
        std::remove_if(sfxPool_.begin(), sfxPool_.end(), [](const ActiveSfx& s) { return !s.active; }),
        sfxPool_.end()
    );
    const float decay = std::pow(0.1f, (float)frames / (float)SR);   // the meters fall 20 dB a second
    statPeak_.store(std::max(peak, statPeak_.load() * decay));
    statLimit_.store(std::min(20.0f * std::log10(std::max(minGain, 0.001f)), statLimit_.load() * decay));
    statSfx_.store((int)sfxPool_.size() + (snesActive ? snesSfx_->playing() : 0));
}
