#pragma once
#include "pc.h"
#include <ctime>

// From the switch to the prompt. The makers named on these screens never existed; the parts are of the kind a good machine had in 1994.
namespace boot {
inline ImageFile& picture(Pc& p, const char* name) { static std::map<std::string, ImageFile> all; ImageFile& i = all[name]; if (i.empty()) loadImage(p.assets + "/launcher/" + name + ".rgba", i); return i; }
inline std::string two(int v) { char b[8]; std::snprintf(b, sizeof b, "%02d", v); return b; }
inline std::tm today() { std::time_t t = std::time(nullptr); std::tm r{}; if (std::tm* l = std::localtime(&t)) r = *l; r.tm_year = 94; return r; }   // it is always 1994 here

// Settings of the machine: DEL on the start screen
inline void cmos(Pc& p) {
    Machine& m = p.m;
    m.canSkip = m.hurry = false; m.over = nullptr; m.cursor = false; m.forget();
    struct Item { const char* name; const char* key; const char* help[2][3]; };
    static const Item kItems[] = {
        { "Quick Power On Self Test", "quick", { { "Skip the memory count and", "get to DOS sooner.", "" }, { "Pomija test pamięci,", "żeby szybciej wejść", "do DOS-u." } } },
        { "Start RUSTY at Boot", "straight", { { "Go straight into the game", "without stopping at the", "prompt." }, { "Od razu uruchamia grę,", "bez czekania na", "polecenie." } } },
        { "Drive Noises", "noises", { { "The fan, the drives and", "the monitor.", "" }, { "Odgłosy wentylatora,", "dysków i monitora.", "" } } },
        { "Key Clicks", "keys", { { "The clatter of the", "keyboard.", "" }, { "Stukot klawiatury.", "", "" } } },
        { "Full Screen Launcher", "full", { { "For this program only.", "The game has its own", "setting in SETUP." }, { "Tylko dla tego programu.", "Grę ustawisz osobno", "w SETUP." } } },
    };
    const int n = (int)SDL_arraysize(kItems);
    const setupfile::Wishes was = p.cfg;
    int at = 0;
    for (;;) {
        m.cls(0x1F);
        m.middle(0, 80, 0, "ROM ISA/VLB BIOS (2A4GATE1)", 0x1F); m.middle(0, 80, 1, "BIOS FEATURES SETUP", 0x1F); m.middle(0, 80, 2, "MERIDIAN MICROSYSTEMS", 0x1F);
        for (int x = 0; x < 80; ++x) { m.put(x, 3, 0x2550, 0x1F); m.put(x, 20, 0x2500, 0x1F); }
        for (int y = 4; y < 20; ++y) m.put(46, y, 0x2502, 0x1F);
        for (int i = 0; i < n; ++i) { m.at(2, 5 + i * 2, kItems[i].name, 0x1E); m.at(31, 5 + i * 2, ":", 0x1E); m.at(33, 5 + i * 2, p.set(kItems[i].key) ? "Enabled " : "Disabled", i == at ? 0x4F : 0x1F); }
        m.at(2, 16, "Boot Sequence", 0x19); m.at(31, 16, ": C,A", 0x19); m.at(2, 18, "Energy Moon", 0x19); m.at(31, 18, ": After Dark", 0x19);
        m.at(49, 5, p.L("Item Help", "Opis"), 0x1E); for (int x = 49; x < 77; ++x) m.put(x, 6, 0x2500, 0x1E);
        for (int k = 0; k < 3; ++k) m.at(49, 7 + k, kItems[at].help[p.pl][k], 0x1F);
        m.at(2, 21, "Esc : Quit", 0x1E); m.at(2, 22, "F10 : Save & Exit", 0x1E); m.at(40, 21, "↑ ↓ : Select Item", 0x1E); m.at(40, 22, "← → : Modify", 0x1E); m.at(40, 23, "F5  : Old Values", 0x1E);
        const Key k = m.ask();
        if (k.code == Key::CLICK && k.y / 16 >= 5 && k.y / 16 < 5 + n * 2 && k.x / 9 < 46) { const int i = (k.y / 16 - 5) / 2; if (i == at) p.set(kItems[i].key) ^= 1; at = i; }
        if (k.code == Key::UP) at = (at + n - 1) % n;
        if (k.code == Key::DOWN) at = (at + 1) % n;
        if (k.code == Key::LEFT || k.code == Key::RIGHT || k.code == Key::ENTER || k.code == Key::PGUP || k.code == Key::PGDN || k.ch() == '+' || k.ch() == '-' || k.ch() == ' ') p.set(kItems[at].key) ^= 1;
        if (k.code == Key::F5) p.cfg = was;
        if (k.code == Key::F10) break;
        if (k.code == Key::ESC) { p.cfg = was; break; }
        m.noise.on = p.set("noises") != 0; m.noise.keys = p.set("keys") != 0;
    }
    m.noise.on = p.set("noises") != 0; m.noise.keys = p.set("keys") != 0;
    if (p.cfg != was) { if (p.set("full") != (int)m.isFull()) m.fullScreen(p.set("full") != 0); p.saveOwn(); }
}

// one start of the machine; false: the settings were opened, start again
inline bool post(Pc& p, bool quick) {
    Machine& m = p.m;
    m.over = nullptr; m.cursor = false; m.colours(); m.cls();
    bool setup = false;
    // like wait(), but DEL opens the settings and any other key hurries on
    auto pass = [&](double sec) { const double end = m.now + (m.hurry ? std::min(sec, .02) : sec); while (m.now < end) { m.frame(); while (Key k = m.peek()) { if (k.code == Key::DEL) setup = true; else m.hurry = true; } if (setup) return; if (m.hurry && end - m.now > .02) return; } };
    if (!quick) {
        m.mode = Machine::TEXT; m.warm(m.now);
        m.at(0, 0, "WESTGATE WG-64  Super VGA BIOS  Version 1.12", 0x0F); m.at(0, 1, "Copyright (C) 1992-1994 WestGate PC Works", 0x07);
        m.at(0, 3, "1024 KB DRAM,  VESA VBE 2.0,  VL-Bus", 0x07); m.at(0, 4, "HiColor 640 x 400  Ready", 0x07);
        m.cursor = true; m.cx = 0; m.cy = 6;
        pass(1.5);
        m.mode = Machine::DARK; m.cursor = false; pass(.35);
    }
    m.cls(); m.mode = Machine::TEXT; if (quick) m.warm(m.now);
    m.over = [&p, &m] { m.dots(picture(p, "MERIDIAN"), 4, 1); m.dots(picture(p, "ENERGY"), Machine::TW - 136 - 10, 2); };
    m.at(6, 0, "Meridian Modular BIOS v4.51, An Energy Moon Ally", 0x07); m.at(6, 1, "Copyright (C) 1984-94, Meridian Microsystems", 0x07);
    m.at(0, 4, "GATE-486 VLB  REV. B", 0x07);
    m.at(0, 6, "80486DX4 CPU at 100MHz", 0x07);
    m.at(0, 23, "Press ", 0x07); m.at(6, 23, "DEL", 0x0F); m.at(10, 23, "to enter SETUP", 0x07);
    const std::tm d = today();
    m.at(0, 24, two(d.tm_mon + 1) + "/" + two(d.tm_mday) + "/94-GATE486-2A4X5W21C-00", 0x07);
    pass(quick ? .12 : .5);
    m.at(0, 7, "Memory Test :", 0x07);
    for (int k = 0; k <= 16384 && !setup; k += quick ? 1024 : 128) { char b[16]; std::snprintf(b, sizeof b, "%6dK", k); m.at(14, 7, b, 0x0F); if (!m.hurry && k % 512 == 0) m.noise.play(Noise::TICK); pass(.012); }
    m.at(14, 7, " 16384K", 0x0F); m.at(22, 7, "OK", 0x0F);
    if (!setup) {
        pass(quick ? .05 : .4);
        static const char* kDrive[4][2] = { { "Detecting HDD Primary Master  ... ", "HALCYON HX-540A" }, { "Detecting HDD Primary Slave   ... ", "None" }, { "Detecting HDD Secondary Master... ", "TRISPIN CD-3X" }, { "Detecting HDD Secondary Slave ... ", "None" } };
        for (int i = 0; i < 4 && !setup; ++i) {
            m.at(0, 9 + i, kDrive[i][0], 0x07);
            if (!m.hurry) { if (i == 0) m.noise.play(Noise::SEEK4); if (i == 2) m.noise.seekCd(); }
            pass(quick ? .06 : i & 1 ? .3 : .65);
            m.at(34, 9 + i, kDrive[i][1], 0x0F);
        }
    }
    if (!setup) { m.noise.play(Noise::BEEP); if (!quick && !m.hurry) m.noise.play(Noise::FLOPPY); pass(quick ? .25 : 1.1); }
    if (setup) { cmos(p); return false; }
    m.over = nullptr;
    if (!quick) {
        m.cls();
        m.middle(0, 80, 1, "Meridian Microsystems", 0x07); m.middle(0, 80, 2, "System Configurations", 0x07);
        const uint8_t a = 0x07;
        m.box(1, 3, 78, 9, a, true, false);
        for (int x = 2; x < 78; ++x) m.put(x, 9, 0x2550, a);
        m.put(1, 9, 0x2560, a); m.put(78, 9, 0x2563, a);
        for (int y = 4; y < 9; ++y) m.put(40, y, 0x2502, a);
        static const char* kL[5][2] = { { "CPU Type", "80486DX4" }, { "Co-Processor", "Installed" }, { "CPU Clock", "100MHz" }, { "Cache Memory", "256K  Write-Back" }, { "Sound Card", "UltimaChip R" } };
        static const char* kR[5][2] = { { "Base Memory", "640K" }, { "Extended Memory", "15360K" }, { "Display Type", "SVGA  VL-Bus" }, { "Diskette Drive A", "1.44M, 3.5 in." }, { "Serial Port(s)", "3F8 2F8" } };
        for (int i = 0; i < 5; ++i) { m.at(3, 4 + i, kL[i][0], a); m.at(19, 4 + i, ":", a); m.at(21, 4 + i, kL[i][1], 0x0F); m.at(42, 4 + i, kR[i][0], a); m.at(59, 4 + i, ":", a); m.at(61, 4 + i, kR[i][1], 0x0F); }
        m.at(3, 10, "Pri. Master  Disk : LBA ,Mode 3,  540MB    Sec. Master Disk : CDROM,Mode 3", a);
        m.cx = 0; m.cy = 13; m.ink = 0x07; m.cursor = true;
        pass(.8);
        m.print("Verifying DMI Pool Data ........"); pass(.7);
        if (setup) { cmos(p); return false; }
    }
    return true;
}

// DOS and its drivers, up to the prompt
inline void dos(Pc& p, bool quick) {
    Machine& m = p.m;
    m.canSkip = true;
    if (quick) m.cls(); else { m.newline(); m.newline(); }
    m.ink = 0x07; m.cursor = true;
    m.print("Starting MS-DOS...\n"); m.noise.seek(); m.wait(quick ? .35 : 1.1);
    m.print("\n");
    auto line = [&](const char* s, double sec, bool disk) { m.print(s); if (disk && !m.hurry) m.noise.seek(); m.wait(quick ? sec * .15 : sec); };
    line("HIMEM is testing extended memory...", .9, false); line("done.\n", .25, true);
    if (!quick) {
        line("\nTRISPIN ATAPI CD-ROM device driver 1.12\n", .5, true);
        if (!m.hurry) m.noise.play(Noise::CD_SPIN);
        m.noise.loop(Noise::CD, .5f, 2.5f);
        line("   Drive 0:  TRISPIN CD-3X   Port 170h  IRQ 15\n", .7, false);
    }
    line("\nULTIMA.SYS  UltimaChip R driver 2.06    WestGate PC Works 1994\n", .35, true);
    line("   Port 220h  IRQ 5  DMA 1\n   YM2608 ", .25, false); line("OK   S-DSP ", .22, false); line("OK   S-DSP ", .22, false); line("OK   DMG ", .22, false); line("OK\n", .35, true);
    if (!quick) line("\nMSCDEX Version 2.23\n   Drive D: = Driver MSCD001 unit 0\n", .5, true);
    m.print("\n");
    m.canSkip = false; m.hurry = false; m.forget();
}

inline void start(Pc& p, bool quick) {
    Machine& m = p.m;
    m.noise.play(Noise::SWITCH); m.noise.play(Noise::TUBE, .8f);
    m.noise.loop(Noise::FAN, .8f, quick ? .8f : 2.0f); m.noise.loop(Noise::DISK, .8f, quick ? 1.2f : 3.5f);
    if (!quick) { const double end = m.now + .7; while (m.now < end) m.frame(); }
    m.hurry = false; m.forget();
    while (!post(p, quick)) { m.hurry = false; quick = p.set("quick") != 0 && p.set("installed") != 0; }
    dos(p, quick);
}
}
