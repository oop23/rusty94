#pragma once
#include "audio.h"
#include "machine.h"
#include "setup_file.h"
#include "version.h"
#include <filesystem>
#include <fstream>
#include <thread>

// What all programs on this computer share: the machine, the game's own sound engine, the choices of the player.
struct Pc {
    Machine m;
    AudioEngine audio;
    bool pl = false;                                         // the installer and SETUP speak Polish; DOS never does
    std::string assets = "assets", save = "rusty_save.dat", video = "rusty_video.cfg", note = "rusty_setup.cfg", own = "rusty_launcher.cfg", game;
    setupfile::Wishes choice, cfg;                           // names: src/setup_file.h; the launcher's own settings
    bool played = false;

    const char* L(const char* en, const char* polish) const { return pl ? polish : en; }
    std::string S(const std::string& en, const std::string& polish) const { return pl ? polish : en; }
    int& set(const char* n) { return cfg[n]; }
    void saveOwn() { setupfile::write(own, cfg); }

    static std::string env(const char* name, const std::string& otherwise) { const char* e = std::getenv(name); return e ? e : otherwise; }
    void readFiles() {
        save = env("RUSTY_SAVE", save); video = env("RUSTY_CFG", video); note = env("RUSTY_SETUP", note); own = env("RUSTY_LAUNCHER", own);
        cfg = { { "installed", 0 }, { "quick", 0 }, { "noises", 1 }, { "keys", 1 }, { "full", 0 }, { "straight", 0 } };
        for (const auto& e : setupfile::read(own)) cfg[e.first] = e.second;
        for (const char* n : { "RustyWesternReboot.exe", "Rusty94.exe", "RustyWesternReboot", "Rusty94" }) if (std::filesystem::exists(n)) { game = n; break; }
        game = env("RUSTY_GAME", game);                       // tests
        readChoice();
    }
    // The player's files are only read here. No save yet: the game would start in the language of the system.
    void readChoice() {
        choice = { { "music", 1 }, { "effects", 0 }, { "picture", 3 }, { "crt", 0 }, { "aspect", 0 }, { "window", 0 }, { "language", platform::polishMachine() ? 1 : 0 } };
        if (std::ifstream f(video); f) {
            int v = 0, n = 0, all[28]; while (n < 28 && f >> v) all[n++] = v;
            if (n > 0) choice["picture"] = all[0] == 2 ? 2 : 3;
            if (n > 4) choice["crt"] = all[4] != 0;
            if (n > 6) choice["effects"] = std::clamp(all[6], 0, 2);
            if (n > 26) choice["window"] = std::clamp(all[26], 0, 2);
        }
        if (std::ifstream f(save); f) {
            std::string magic; int w = 1, l = 0, a = 0, mu = 1;
            if (f >> magic >> w >> l >> a >> mu && magic == "RSTY1994") { choice["language"] = std::clamp(l, 0, 2); choice["aspect"] = a == 1 || a == 3 ? 3 : 0; choice["music"] = std::clamp(mu, 0, 2); }
        }
        for (const auto& e : setupfile::read(note)) choice[e.first] = e.second;
        pl = choice["language"] == 1;
    }
    bool saveChoice() { return setupfile::write(note, choice); }

    // the sound engine reads its samples beside the start screens
    std::thread loading;
    void prepareSound() {
        loading = std::thread([this] { audio.setUltimaChipDir(assets + "/ultimachip_r"); audio.init(assets + "/cd_audio", assets + "/music_pc98", assets + "/sfx_pc98", m.testing); });
    }
    AudioEngine& sound() {
        while (!ready_) { if (loading.joinable()) loading.join(); ready_ = true; }
        return audio;
    }
    void tick(float dt) { if (!ready_) return; audio.tickMusic(dt); if (m.testing) audio.pumpForTest((int)(dt * 48000)); }
    std::string soundName(int v) const { return v == 2 ? "UltimaChip R" : v == 1 ? L("CD audio", "Płyta CD") : "PC-9801-86"; }
    std::string pictureName(int v) const { return v == 3 ? "SVGA HiColor 640 x 400" : L("VGA 640 x 200, double scan", "VGA 640 x 200, linie podwójne"); }
private:
    bool ready_ = false;
};
