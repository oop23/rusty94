#pragma once
#include "pc.h"
#include "vga.h"
#include "wire.h"

// SETUP.EXE of the disc, in the manner of the setup programs of 1993-95 (the kit: vga.h). It says what our handbook of 1994 says
// (tools/manual_texts_90s.py): the same directory, the same two sizes, first the copying and then SETSOUND with its three sounds.
// The game lies on the disk already, so nothing is copied, and the welcome tells so. Real are the language, the sound and the picture.
class Installer {
public:
    enum Result { LEFT, MENU, PLAY };
    explicit Installer(Pc& pc) : p(pc), m(pc.m) {}

    Result run() {
        load();
        p.sound().setMusicMode(2);
        m.mode = Machine::PICTURE; m.over = nullptr; m.cursor = false; m.forget();
        m.paint = [this] { draw(); };
        const Result res = pages();
        dark();
        p.sound().stopMusic();
        m.paint = nullptr; m.mode = Machine::TEXT; m.cls();
        m.noise.loop(Noise::CD, 0, 2);
        return res;
    }
    ~Installer() { g.close(); for (auto& t : pics) if (t.second) SDL_DestroyTexture(t.second); }

private:
    using V = Vga;
    Pc& p;
    Machine& m;
    Vga g;
    std::map<std::string, SDL_Texture*> pics;
    std::map<std::string, SDL_Point> size;
    int light = 0;                                           // 0 dark .. 8 full, in steps as a palette goes
    bool busy = false, music = false, full = true;            // no music by itself: the sound card is only set up in the last step

    enum Id { NONE = -1, NEXT = 100, BACK, LEAVE, HELP, YES, NO, GO, TOMENU, MUSIC, EFFECT, PORT, IRQ, DMA };
    enum Kind { PUSH, RADIO, CHECK };
    struct Item { SDL_Rect q; std::string name; int id; Kind kind = PUSH; bool on = true, chosen = false; };      // chosen of a PUSH: the chief button, red
    std::function<void()> page;                              // the picture of the page
    std::vector<Item> items;
    int hot = -1;                                            // what the keys or the pointer are at
    int pressed = -1;
    SDL_Point lastMouse{ -1, -1 };

    void load() {
        g.open(m.r);
        auto get = [&](const char* n, const std::string& path) { int w = 0, h = 0; pics[n] = m.texture(path, &w, &h); size[n] = { w, h }; };
        for (const char* n : { "CR01", "CR02", "CR03", "CR05", "GATOO" }) get(n, p.assets + "/west/" + n + ".rgba");
        for (const char* n : { "WALL" }) get(n, p.assets + "/launcher/" + n + ".rgba");
    }
    void tune(TrackId t) { if (music) p.sound().playTrack(t); else p.sound().stopMusic(); }

    // ---- drawing
    void put(const char* n, int x, int y, int k = 1) { if (SDL_Texture* t = pics[n]) { const SDL_Rect d{ x, y, size[n].x * k, size[n].y * k }; SDL_RenderCopy(m.r, t, nullptr, &d); } }
    void cut(const char* n, SDL_Rect from, int x, int y) { g.well(x - 2, y - 2, from.w + 4, from.h + 4); const SDL_Rect d{ x, y, from.w, from.h }; if (pics[n]) SDL_RenderCopy(m.r, pics[n], &from, &d); }   // a piece of a picture, dot for dot
    void wall() { const SDL_Point s = size["WALL"]; if (s.x) for (int y = 0; y < 400; y += s.y) for (int x = 0; x < 640; x += s.x) put("WALL", x, y); }
    void foot(bool copying = false, bool back = true) {
        g.footer(!back ? p.L("F1| Help   |TAB| Move   |ENTER| Select", "F1| Pomoc   |TAB| Dalej   |ENTER| Wybór") : copying ? p.L("ESC| Cancel", "ESC| Przerwij") : p.L("F1| Help   |TAB| Move   |ENTER| Select   |ESC| Back", "F1| Pomoc   |TAB| Dalej   |ENTER| Wybór   |ESC| Wstecz"));
        const std::string v = "RUSTY '94 SETUP"; int x = 632 - (int)v.size() * 8; g.fill(x - 8, 384, 1, 16, V::STEEL1); g.text(x, 384, v, V::WHITE);
    }
    void item(const Item& b, bool isHot, bool down) {
        if (b.kind == RADIO) g.radio(b.q.x, b.q.y, b.name, b.chosen, isHot);
        else if (b.kind == CHECK) g.check(b.q.x, b.q.y, b.name, b.chosen, isHot);
        else g.button(b.q, b.name, b.on, isHot && b.on, down && b.on, b.chosen);
    }
    void draw() {
        if (page) page();
        for (int i = 0; i < (int)items.size(); ++i) item(items[i], i == hot, i == pressed || (m.held && m.mouse && i == under()));
        if (light < 8) { const Uint8 v = (Uint8)(light * 255 / 8); SDL_SetRenderDrawBlendMode(m.r, SDL_BLENDMODE_MOD); SDL_SetRenderDrawColor(m.r, v, v, v, 255); SDL_RenderFillRect(m.r, nullptr); SDL_SetRenderDrawBlendMode(m.r, SDL_BLENDMODE_NONE); }
        if (m.mouse) g.pointer(m.mx, m.my, busy);
    }

    // ---- pages
    void hold(double sec) { const double end = m.now + sec; while (m.now < end) m.frame(); }
    void dark() { while (light > 0) { --light; hold(.03); } }
    void bright() { while (light < 8) { ++light; hold(.03); } }
    // the next page stands at once, as they did; only from and to a dark screen the palette goes in steps
    void turn(std::function<void()> next, std::vector<Item> b, int at, bool fade = false) {
        if (fade) dark();
        page = std::move(next); items = std::move(b); hot = at; pressed = -1;
        bright();
        m.forget();
    }
    struct Leave { Installer& i; ~Leave() noexcept(false) { i.page = nullptr; i.items.clear(); } };     // a page draws what its function holds

    static Item push(int x, int y, int w, const char* name, int id, bool chief = false) { Item b{ { x, y, w, 28 }, name, id }; b.chosen = chief; return b; }
    static Item mark(Kind k, int x, int y, const std::string& name, int id, bool set) { return { { x, y, 24 + Vga::width(name), 16 }, name, id, k, true, set }; }
    int under() const { for (int i = 0; i < (int)items.size(); ++i) { const SDL_Point q{ m.mx, m.my }; if (items[i].on && SDL_PointInRect(&q, &items[i].q)) return i; } return -1; }
    void step(int d) { const int n = (int)items.size(); if (!n) return; int i = hot; for (int k = 0; k < n; ++k) { i = (i + d + n) % n; if (items[i].on) break; } hot = i; m.noise.play(Noise::KEY2, .5f); }
    int press(int i, bool mouse = false) { hot = i; m.noise.play(mouse ? Noise::MOUSE : Noise::KEY1, mouse ? 1.0f : .6f);     // the hand is heard, the program keeps quiet
        if (items[i].kind == PUSH) { pressed = i; hold(.09); pressed = -1; } return items[i].id; }
    static char letter(const std::string& name) { const size_t a = name.find('&'); return a == std::string::npos || a + 1 >= name.size() ? 0 : (char)std::tolower((unsigned char)name[a + 1]); }
    // one frame; the id of what was pressed. Arrows: up and down through all, left and right the same; a letter goes straight there
    int tick() {
        m.frame();
        if (m.mouse && (m.mx != lastMouse.x || m.my != lastMouse.y)) { lastMouse = { m.mx, m.my }; if (const int u = under(); u >= 0) hot = u; }
        while (Key k = m.peek()) {
            if (k.code == Key::DOWN || k.code == Key::RIGHT || k.code == Key::TAB) step(1);
            if (k.code == Key::UP || k.code == Key::LEFT) step(-1);
            if (k.code == Key::CLICK) { m.mx = k.x; m.my = k.y; if (const int u = under(); u >= 0) return press(u, true); }
            if ((k.code == Key::ENTER || k.ch() == ' ') && hot >= 0 && items[hot].on) return press(hot);
            if (k.code == Key::F1 && !busy) help();
            if (k.code == Key::ESC) { for (int i = 0; i < (int)items.size(); ++i) if (items[i].id == BACK || items[i].id == LEAVE || items[i].id == NO) return press(i); }
            else if (k.ch() > ' ') for (int i = 0; i < (int)items.size(); ++i) if (items[i].on && letter(items[i].name) == k.ch()) return press(i);
        }
        return NONE;
    }
    int click() { for (;;) if (const int id = tick(); id != NONE) return id; }
    // a window over the page, with buttons of its own
    int over(std::function<void()> what, std::vector<Item> b, int at) {
        const auto was = page; const auto old = items; const int h = hot;
        page = [&] { if (was) was(); for (const Item& q : old) item(q, false, false); what(); };
        items = std::move(b); hot = at; inHelp = true;
        const int id = click();
        inHelp = false; page = was; items = old; hot = h; m.forget();
        return id;
    }
    bool sure() {
        return over([&] { g.window(172, 144, 296, 116, p.L("EXIT SETUP?", "PRZERWAĆ INSTALACJĘ?")); g.middle(320, 186, p.L("Your choices will be lost.", "Twoje ustawienia przepadną."), V::WHITE); },
                    { push(186, 218, 130, p.L("&No, go on", "&Nie, wróć"), NO, true), push(324, 218, 130, p.L("&Yes, exit", "&Tak, wyjdź"), YES) }, 0) == YES;
    }
    bool inHelp = false;
    void help() {
        if (inHelp) return;
        over([&] {
            g.window(56, 24, 528, 336, "README.TXT"); g.well(70, 60, 500, 248);
            g.lines(82, 70, 480, p.L("RUSTY '94 SETUP - THE KEYS\n\n TAB, arrows   next item\n ENTER, SPACE  select\n ESC           back, or exit\n ALT+ENTER     full screen on and off\n\nThe gold letter in a button is its shortcut key. The mouse works as well.\n\nIN THE GAME\n\n F4  another soundtrack      F7  special effects",
                                     "INSTALATOR RUSTY '94 - KLAWISZE\n\n TAB, strzałki następna pozycja\n ENTER, SPACJA wybór\n ESC           wstecz albo wyjście\n ALT+ENTER     pełny ekran i z powrotem\n\nZłota litera na przycisku to jego skrót. Myszka oczywiście też działa.\n\nW GRZE\n\n F4  inna muzyka             F7  efekty specjalne"), V::STEEL3, 18);
        }, { push(252, 320, 136, p.L("&Close", "&Zamknij"), NO, true) }, 0);
    }
    // the hourglass: the program is busy and says with what
    void wait(const std::string& name, std::vector<std::string> what, double each, std::function<void(int)> noise) {
        int at = 0; busy = true;
        turn([&] { wall(); foot(true); g.window(136, 136, 368, 104, name); g.pointer(162, 180, true); g.text(196, 172, p.L("Please wait...", "Proszę czekać..."), V::GOLD3); g.text(196, 194, what[at], V::STEEL3); }, {}, -1);
        for (at = 0; at < (int)what.size(); ++at) { noise(at); hold(each); if (at + 1 == (int)what.size()) break; }
        busy = false; page = nullptr; m.forget();
    }

    Result pages() {
        for (int at = 0;;) {
            int go = 0;
            switch (at) {
                case 0: go = language(); break;
                case 1: go = welcome(); break;
                case 2: go = hardware(); break;
                case 3: go = options(); break;
                case 4: if (!copy()) return LEFT; soundCard(); return finish();
            }
            if (go == LEAVE) return LEFT;
            at = std::max(0, at + (go == NEXT ? 1 : -1));
        }
    }
    int language() {
        static const char* n[] = { "&English", "&Polski", "&Japanese (Nihongo)" };
        std::vector<Item> b;
        for (int i = 0; i < 3; ++i) b.push_back(mark(RADIO, 216, 152 + i * 24, n[i], i, p.choice["language"] == i));
        b.push_back(push(168, 278, 136, p.L("E&xit", "&Wyjście"), LEAVE)); b.push_back(push(336, 278, 136, "&OK", NEXT, true));
        turn([this] {
            wall(); foot(); g.window(152, 88, 336, 234, "LANGUAGE / JĘZYK"); g.group(168, 126, 304, 104, "");
            g.lines(176, 236, 296, p.choice["language"] == 2 ? "The game in Japanese,\nSetup in English." : p.L("English all the way,\nthe game included.", "Wszystko po polsku,\nrazem z grą."), V::STEEL2);
        }, b, 4);
        for (;;) {
            const int id = click();
            if (id == LEAVE) { if (sure()) return LEAVE; continue; }
            if (id == NEXT) return NEXT;
            p.choice["language"] = id; p.pl = id == 1; for (int i = 0; i < 3; ++i) items[i].chosen = i == id; items[3].name = p.L("E&xit", "&Wyjście");
        }
    }
    int welcome() {
        turn([this] {
            wall(); foot(); g.window(16, 12, 608, 356, p.L("RUSTY '94 - CD-ROM SETUP", "RUSTY '94 - INSTALACJA Z CD-ROM"));
            cut("CR01", { 116, 66, 224, 264 }, 32, 50);
            g.group(270, 48, 338, 268, p.L("WELCOME TO RUSTY '94", "WITAJ W RUSTY '94"));
            const int x = 280; int y = 78;
            static const char* k[4][4] = { { "Original game", "C-Lab, Japan, 1993", "Oryginał", "C-Lab, Japonia, 1993" }, { "PC version", "WestGate PC Works", "Wersja PC", "WestGate PC Works" }, { "Published by", "Nightwick Software", "Wydawca", "Nightwick Software" }, { "Price", "free, made by fans", "Cena", "za darmo, robota fanów" } };
            for (auto& l : k) { g.text(x, y, l[p.pl * 2], V::STEEL2); g.text(x + 104, y, ":", V::STEEL2); g.text(x + 120, y, l[p.pl * 2 + 1], V::WHITE); y += 18; }
            y = g.lines(x, y + 10, 320, p.L("Setup will check your computer, copy the game and get your sound card working.", "Teraz sprawdzimy komputer, skopiujemy grę i ustawimy kartę dźwiękową."), V::CYAN);
            g.lines(x, y + 10, 320, p.L("Between us: Rusty is on this disk already, so the copying is only for show. Language, picture and sound are for real.", "Między nami: Rusty jest już na tym dysku, więc kopiowanie to tylko pokaz. Za to język, obraz i dźwięk ustawiasz naprawdę."), V::STEEL3);
        }, { push(32, 328, 128, p.L("< &Back", "< &Wstecz"), BACK), push(256, 328, 128, p.L("&Help", "&Pomoc"), HELP), push(480, 328, 128, p.L("&Continue >", "&Dalej >"), NEXT, true) }, 2);
        for (;;) { const int id = click(); if (id != HELP) return id; help(); }
    }
    std::vector<Item> foot2(bool nextOn = true) { std::vector<Item> b{ push(32, 328, 128, p.L("< &Back", "< &Wstecz"), BACK), push(480, 328, 128, p.L("&Next >", "&Dalej >"), NEXT, true) }; b[1].on = nextOn; return b; }

    // Looks for the parts one after another, each turning as a model of lines; what is needed is what the handbook's table says
    int hardware() {
        struct Part { const char* name[2]; const char* need; const char* have; const char* probe[2]; int chips; };
        static const Part k[wire::PARTS] = {
            { { "Processor", "Procesor" }, "486DX2, 66 MHz", "486DX4, 100 MHz", { "Testing the processor", "Testuję procesor" }, 1 },
            { { "Memory", "Pamięć" }, "8 MB", "16 MB, 612 KB DOS", { "Counting extended memory", "Liczę pamięć rozszerzoną" }, 4 },
            { { "Graphics card", "Karta graficzna" }, "SVGA, 1 MB", "WESTGATE WG-64, 1 MB", { "Checking VESA modes", "Sprawdzam tryby VESA" }, 1 },
            { { "CD-ROM drive", "Napęd CD-ROM" }, "2x", "TRISPIN CD-3X, 3x", { "Looking for MSCDEX, drive D:", "Szukam MSCDEX, napęd D:" }, 1 },
            { { "Sound card", "Karta dźwiękowa" }, "UltimaChip R", "UltimaChip R", { "Probing ports 220h, 240h", "Sprawdzam porty 220h, 240h" }, 4 },
            { { "Hard disk", "Dysk twardy" }, "129 MB", "312 MB", { "Measuring drive C:", "Mierzę dysk C:" }, 1 } };
        int at = 0, lit = 0; double from = m.now + .3; bool done = false;
        turn([&] {
            wall(); foot(); g.window(16, 12, 608, 356, p.L("STEP 1 OF 4 - SYSTEM CHECK", "KROK 1 Z 4 - SPRAWDZENIE KOMPUTERA"));
            g.group(32, 48, 404, 220, ""); g.well(446, 48, 162, 220);
            g.text(44, 54, p.L("DEVICE", "URZĄDZENIE"), V::GOLD3); g.text(180, 54, p.L("FOUND", "ZNALEZIONO"), V::GOLD3); g.fill(44, 73, 380, 1, V::GOLD0);
            for (int j = 0; j < wire::PARTS; ++j) {
                const int y = 82 + j * 30; const bool ok = j < at || done, now = j == at && !done;
                g.text(44, y, k[j].name[p.pl], ok ? V::STEEL3 : now ? V::GOLD3 : V::STEEL1); g.text(164, y, ":", V::STEEL1);
                if (ok) { g.text(180, y, k[j].have, V::WHITE); g.text(376, y, "[    ]", V::STEEL2); g.text(392, y, "OK", V::GREEN); }
                else if (now) { static const char* w[] = { "|", "/", "-", "\\" }; g.text(180, y, std::string(1 + (int)((m.now - from) * 14) % 20, '.'), V::STEEL2); g.text(376, y, "[    ]", V::STEEL2); g.text(396, y, w[(int)(m.now * 12) % 4], V::GOLD3); }
            }
            const int i = std::min(at, (int)wire::PARTS - 1); const float t = (float)(m.now - from);
            const SDL_Rect in{ 448, 50, 158, 216 }; SDL_RenderSetClipRect(m.r, &in);
            for (int y = 50; y < 266; y += 18) g.fill(448, y, 158, 1, V::IND1);
            for (int x = 455; x < 606; x += 18) g.fill(x, 50, 1, 216, V::IND1);
            wire::draw(m.r, wire::model(i), 527, 150, i == wire::DISK ? 52 : i == wire::RAM || i == wire::SOUND ? 58 : 64, .5f + (float)m.now * .9f, .42f, done ? 9 : lit, t * 2.2f);
            SDL_RenderSetClipRect(m.r, nullptr);
            g.middle(527, 244, k[i].name[p.pl], V::GOLD2);
            g.well(32, 278, 576, 38);
            if (done) g.text(44, 289, p.L("Everything checks out. Press Next to go on.", "Sprzęt w porządku, można iść dalej."), V::GREEN);
            else { g.text(44, 289, k[i].probe[p.pl] + std::string("..."), V::CYAN); g.right(596, 289, p.S("needs: ", "potrzeba: ") + k[i].need, V::STEEL2); }
        }, foot2(false), 0);
        Leave leave{ *this };
        from = m.now; busy = true;
        double next = m.now + .7;
        for (;;) {
            const int id = tick();
            if (!done && m.now >= next) {
                if (lit < k[at].chips) {
                    ++lit; next = m.now + (k[at].chips > 1 ? .22 : .5);
                    if (at == wire::CDROM) m.noise.seekCd(); else if (at == wire::DISK) m.noise.play(Noise::SEEK4); else m.noise.play(Noise::BLIP);
                    if (at == wire::SOUND && lit == 4) { if (!music) m.noise.play(Noise::CHORD); next = m.now + 1.8; }
                } else if (at + 1 < wire::PARTS) { ++at; lit = 0; from = m.now; next = m.now + .75; }
                else { m.noise.play(Noise::READY); done = true; busy = false; items[1].on = true; hot = 1; }
            }
            if (id == NEXT || id == BACK) { busy = false; return id; }
        }
    }

    // What goes to the disk, and what the picture is made of
    int options() {
        std::vector<Item> b{ mark(RADIO, 44, 128, p.L("&Full installation, 129 MB", "&Pełna instalacja, 129 MB"), 1, full), mark(RADIO, 44, 172, p.L("&Standard installation, 39 MB", "P&odstawowa, 39 MB"), 0, !full),
                             mark(CHECK, 44, 292, p.L("Play &music during setup", "&Muzyka podczas instalacji"), MUSIC, music),
                             mark(RADIO, 336, 128, "SVGA &HiColor, 640x400", 3, p.choice["picture"] == 3), mark(RADIO, 336, 148, p.L("PC-98 &dots, 640x200", "P&unkty PC-98, 640x200"), 2, p.choice["picture"] == 2) };
        const auto f = foot2(); b.insert(b.end(), f.begin(), f.end());
        SDL_Texture* small = SDL_CreateTexture(m.r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 128, 64);
        if (small) SDL_SetTextureScaleMode(small, SDL_ScaleModeNearest);
        struct Drop { SDL_Texture* t; ~Drop() { if (t) SDL_DestroyTexture(t); } } drop{ small };
        turn([&] {
            wall(); foot(); g.window(16, 12, 608, 356, p.L("STEP 2 OF 4 - INSTALLATION OPTIONS", "KROK 2 Z 4 - OPCJE INSTALACJI"));
            g.group(32, 48, 576, 40, ""); g.text(44, 60, p.L("INSTALL FROM", "INSTALUJ Z"), V::GOLD3); g.well(148, 56, 56, 24); g.text(156, 60, "D:\\", V::WHITE);
            g.text(236, 60, p.L("TO DIRECTORY", "DO KATALOGU"), V::GOLD3); g.well(340, 56, 256, 24); g.text(348, 60, "C:\\RUSTY94", V::WHITE);
            g.group(32, 96, 284, 220, p.L("HARD DISK", "DYSK TWARDY"));
            g.text(64, 146, p.L("with speech and cutscenes", "razem z głosami i scenami"), V::STEEL2); g.text(64, 190, p.L("speech plays from the disc", "głosy czytane z płyty"), V::STEEL2);
            const int need = full ? 129 : 39;
            g.text(44, 218, p.L("Needed:", "Potrzeba:"), V::STEEL2); g.right(172, 218, std::to_string(need) + " MB", V::CYAN); g.text(190, 218, p.L("Free:", "Wolne:"), V::STEEL2); g.right(304, 218, "312 MB", V::CYAN);
            g.bar(44, 238, 260, 20, need / 312.0, V::CRIM4, V::CRIM3, V::CRIM1);
            g.fill(44, 270, 260, 1, V::GOLD0);
            g.group(324, 96, 284, 220, p.L("DISPLAY", "OBRAZ"));
            const SDL_Rect from{ 60, 52, 256, 128 }, to{ 338, 178, 256, 128 };
            cut("CR02", from, to.x, to.y);
            if (p.choice["picture"] == 2 && small && pics["CR02"]) { SDL_Texture* s = SDL_GetRenderTarget(m.r); SDL_SetRenderTarget(m.r, small); SDL_RenderCopy(m.r, pics["CR02"], &from, nullptr); SDL_SetRenderTarget(m.r, s); SDL_RenderCopy(m.r, small, nullptr, &to); }
        }, b, 6);
        Leave leave{ *this };
        for (;;) {
            const int id = click();
            if (id == NEXT || id == BACK) return id;
            if (id == MUSIC) { music = !music; items[2].chosen = music; tune(TrackId::REST); }
            else if (id < 2) { full = id == 1; items[0].chosen = full; items[1].chosen = !full; }
            else { p.choice["picture"] = id; items[3].chosen = id == 3; items[4].chosen = id == 2; }
        }
    }

    // the names that run by are those of the game's real files, cut to eight letters and three
    static std::string dosName(const std::filesystem::path& f) {
        std::string a, b;
        for (char c : f.stem().string()) if (std::isalnum((unsigned char)c) || c == '_') a += (char)std::toupper((unsigned char)c);
        for (char c : f.extension().string()) if (c != '.') b += (char)std::toupper((unsigned char)c);
        if (a.size() > 8) a = a.substr(0, 6) + "~1";
        return a + "." + b.substr(0, 3);
    }
    bool copy() {
        const double sec = full ? 48 : 16; const int mb = full ? 129 : 39;
        std::vector<std::string> files; std::error_code ec;
        for (auto i = std::filesystem::recursive_directory_iterator(p.assets, ec); !ec && i != std::filesystem::recursive_directory_iterator(); i.increment(ec)) if (i->is_regular_file(ec)) files.push_back(dosName(i->path()));
        if (files.empty()) files.push_back("RUSTY94.EXE");
        wait(p.L("PREPARING DRIVE C:", "PRZYGOTOWANIE DYSKU C:"), { p.L("Creating C:\\RUSTY94", "Zakładam katalog C:\\RUSTY94"), p.L("Reading the list of files", "Czytam spis plików") }, 1.1, [&](int i) { if (i) { m.noise.play(Noise::CD_SPIN, .8f); m.noise.seekCd(); } else m.noise.play(Noise::SEEK4); });
        struct Slide { const char* pic; SDL_Rect from; const char* name[2]; const char* text[2]; };
        static const Slide kSlides[] = {
            { "CR01", { 30, 34, 304, 144 }, { "THE HUNTRESS", "ŁOWCZYNI" }, { "Girls are going missing from the villages below the castle. Rusty picks up her whip and goes to fetch them.", "Z wiosek pod zamkiem znikają dziewczyny. Rusty bierze bicz i idzie po nie." } },
            { "CR02", { 60, 48, 304, 144 }, { "THE WHIP", "BICZ" }, { "It cracks, it catches, it swings her clean across the abyss.", "Trzaska, łapie za pierścienie i przenosi nad każdą przepaścią." } },
            { "CR03", { 50, 62, 304, 144 }, { "TEN ROUNDS", "DZIESIĘĆ RUND" }, { "Through a burnt-out village, a graveyard, a chapel and the caves below. The castle comes last.", "Zrujnowana wioska, cmentarz, kaplica, jaskinie. Zamek na sam koniec." } },
            { "GATOO", { 290, 28, 304, 144 }, { "BRIAN GATEAU", "BRIAN GATEAU" }, { "A mask, perfect manners, and always one step ahead of you. Nobody has seen his face.", "Maska, nienaganne maniery i zawsze o krok przed tobą. Twarzy nie widział nikt." } },
            { "CR05", { 328, 62, 304, 144 }, { "CHAPPY THE OWL", "SOWA HUKUŚ" }, { "Even in there you've got a friend. When things look bad, call the owl.", "Nawet tam masz przyjaciela. Kiedy zrobi się gorąco, wołaj sowę." } },
        };
        const int slides = full ? (int)SDL_arraysize(kSlides) : 2;
        double part = 0, own = 0, seek = 0, went = 0; size_t file = 0; int sl = 0, kb = 0;
        auto b = std::vector<Item>{ push(480, 340, 128, p.L("&Cancel", "&Przerwij"), LEAVE), push(32, 340, 160, music ? p.L("&Music: ON", "&Muzyka: TAK") : p.L("&Music: OFF", "&Muzyka: NIE"), MUSIC) };
        turn([&] {
            const Slide& s = kSlides[sl];
            wall(); foot(true);
            g.fill(16, 6, 608, 160, V::BLACK); g.mix(19, 9, 602, 154, V::IND1, V::IND0); g.edge(17, 7, 606, 158, V::GOLD2, V::GOLD0); g.edge(18, 8, 604, 156, V::GOLD1, V::BLACK);
            cut(s.pic, s.from, 26, 14); g.group(338, 12, 278, 148, s.name[p.pl]); g.lines(348, 44, 262, s.text[p.pl], V::STEEL3, 18);
            g.window(16, 176, 608, 200, p.L("STEP 3 OF 4 - COPYING FILES", "KROK 3 Z 4 - KOPIOWANIE PLIKÓW"));
            g.text(32, 212, p.L("FILE :", "PLIK :"), V::GOLD3); g.text(88, 212, "D:\\" + files[file], V::WHITE);
            const bool turning = m.now < seek;               // the drive looks for its place; then it reads and the disk writes
            g.lamp(312, 212, p.L("CD SEEK", "CD SZUKA"), turning, V::GOLD2); g.lamp(416, 212, p.L("CD READ", "CD CZYTA"), !turning, V::CYAN); g.lamp(520, 212, p.L("HD WRITE", "HD PISZE"), !turning && std::fmod(m.now, .5) < .3, V::GREEN);
            char t[48];
            g.text(32, 236, p.L("FILE", "PLIK"), V::STEEL2); g.bar(88, 233, 464, 22, own, V::BLUE2, V::BLUE, V::BLUE0); std::snprintf(t, sizeof t, "%d%%", (int)(own * 100)); g.right(608, 236, t, V::CYAN);
            g.text(32, 264, p.L("TOTAL", "RAZEM"), V::STEEL2); g.bar(88, 261, 464, 22, part, V::CRIM4, V::CRIM3, V::CRIM1); std::snprintf(t, sizeof t, "%d%%", (int)(part * 100)); g.right(608, 264, t, V::GOLD3);
            g.well(32, 294, 576, 30);
            g.text(44, 301, turning ? p.L("[SEEK]", "[SZUKA]") : p.L("[READ]", "[CZYTA]"), turning ? V::GOLD2 : V::CYAN); std::snprintf(t, sizeof t, "%3d KB/s", turning ? 0 : kb); g.text(116, 301, t, V::WHITE);
            std::snprintf(t, sizeof t, p.L("Sector %06d", "Sektor %06d"), 166 + (int)(part * mb * 512)); g.text(212, 301, t, V::STEEL3);
            std::snprintf(t, sizeof t, "%02d:%02d", (int)went / 60, (int)went % 60); g.text(340, 301, t, V::STEEL3);
            std::snprintf(t, sizeof t, p.L("Left: %d of %d MB", "Zostało: %d z %d MB"), mb - (int)(part * mb), mb); g.right(596, 301, t, V::GOLD3);
        }, b, 0);
        Leave leave{ *this };
        m.noise.loop(Noise::CD, .8f, 1);
        double start = m.now, next = m.now + .8, name = 0;
        while (part < 1) {
            const int id = tick();
            // it goes as those things went: in rushes, with stops while the drive looks for the next piece
            went = m.now - start;
            const double t = std::min(1.0, went / sec);
            if (m.now > next) { seek = m.now + .25 + .3 * std::fabs(std::sin(m.now * 3)); next = seek + 1.0 + 1.6 * std::fabs(std::sin(m.now * 5)); kb = 396 + (int)(m.now * 131) % 58; m.noise.seekCd(.7f); }
            if (m.now > seek || t >= 1) part = std::clamp(t, part, 1.0);
            file = std::min(files.size() - 1, (size_t)(part * (double)files.size()));
            if (m.now > seek && m.now > name) { m.noise.seek(.5f); name = m.now + .4 + .4 * std::fabs(std::sin(m.now * 7)); }
            own = std::min(1.0, std::fmod(part * sec / 1.35, 1.0) * 1.15); if (part >= 1) own = 1;
            sl = std::min(slides - 1, (int)(part * slides));
            if (id == MUSIC) { music = !music; items[1].name = music ? p.L("&Music: ON", "&Muzyka: TAK") : p.L("&Music: OFF", "&Muzyka: NIE"); tune(TrackId::REST); }
            if (id == LEAVE) { const double at = m.now; if (sure()) return false; start += m.now - at; }
        }
        m.noise.loop(Noise::CD, 0, 2);
        m.noise.play(Noise::READY);
        items.clear(); hold(1.2);
        return true;
    }

    // SETSOUND: whatever is chosen is heard at once
    void soundCard() {
        wait("SETSOUND", { p.L("Loading SETSOUND.EXE", "Uruchamiam SETSOUND.EXE") }, 1.4, [&](int) { p.sound().fadeOutMusic(.6f); m.noise.seek(); });
        static const char* kName[2][3] = { { "&UltimaChip R", "&CD audio", "&PC-98 (YM2608)" }, { "&UltimaChip R", "Płyta &CD", "&PC-98 (YM2608)" } }; static const int kMode[] = { 2, 1, 0 };
        static const char* kPort[] = { "220h", "240h" }; static const char* kIrq[] = { "5", "7" }; static const char* kDma[] = { "1", "5" };
        int port = 0, irq = 0, dma = 0; bool heard = false;
        std::vector<Item> b; for (int i = 0; i < 3; ++i) b.push_back(mark(RADIO, 44, 80 + i * 22, kName[p.pl][i], i, p.choice["music"] == kMode[i]));
        const int at[] = { 404, 404, 404 }; const char* first[] = { kPort[0], kIrq[0], kDma[0] };
        for (int i = 0; i < 3; ++i) b.push_back({ { at[i], 78 + i * 23, 72, 21 }, first[i], PORT + i });
        b.push_back({ { 492, 78, 104, 67 }, p.L("&Test card", "&Test karty"), EFFECT });
        b.push_back(push(424, 328, 184, p.L("&Save settings >", "&Zapisz ustawienia >"), NEXT, true));
        std::vector<ChannelState> ch; std::vector<std::string> gr; std::vector<float> bar(64, 0.f); std::vector<uint32_t> hits(64, 0);
        turn([&] {
            wall(); foot(false, false); g.window(16, 12, 608, 356, p.L("STEP 4 OF 4 - SETSOUND", "KROK 4 Z 4 - SETSOUND"));
            g.group(32, 48, 284, 144, p.L("MUSIC", "MUZYKA")); g.group(324, 48, 284, 144, p.L("SOUND CARD", "KARTA DŹWIĘKOWA"));
            g.text(336, 80, "PORT", V::STEEL3); g.text(336, 103, "IRQ", V::STEEL3); g.text(336, 126, "DMA", V::STEEL3);
            g.fill(334, 154, 264, 1, V::GOLD0); g.text(336, 163, p.L("UltimaChip R found", "Znaleziono UltimaChip R"), V::GREEN);
            const int v = p.choice["music"];
            g.lines(44, 150, 264, v == 2 ? p.L("Tunes from 1993, played by all four chips of the card.", "Melodie z 1993 roku na wszystkich czterech układach karty.") : v == 1 ? p.L("Straight off the disc, with a real band.", "Prosto z płyty, w wykonaniu zespołu.") : p.L("One chip, exactly as Japan heard it in 1993.", "Jeden układ, dokładnie tak brzmiała w Japonii."), V::STEEL2);
            g.group(32, 200, 576, 116, p.L("CHANNELS", "KANAŁY"));
            p.sound().channelSnapshot(ch, gr);
            const bool disc = p.choice["music"] == 1;
            if (!heard) { g.middle(320, 254, p.L("Pick a card to hear it play.", "Wybierz muzykę, a zagra próbka."), V::CYAN); return; }
            if (disc || ch.empty()) for (int s = 0; s < 2; ++s) {                     // a CD has only its two sides
                const float peak = std::min(1.0f, p.sound().outputPeak() * (s ? 1.0f : .93f)); bar[s] = std::max(peak, bar[s] - .02f);
                g.text(44, 240 + s * 30, s ? p.L("RIGHT", "PRAWY") : p.L("LEFT", "LEWY"), V::STEEL3);
                for (int i = 0; i < 44; ++i) { const bool on = disc && i < (int)(bar[s] * 44 + .5f); g.fill(108 + i * 11, 241 + s * 30, 9, 14, on ? (i > 38 ? V::CRIM3 : i > 30 ? V::GOLD2 : V::GREEN) : V::IND2); }
            }
            else {                                           // the channels of each chip side by side, a pillar for every one
                const int n = std::min((int)ch.size(), 64), w = std::min(20, (548 - ((int)gr.size() - 1) * 12) / std::max(1, n)); int x = 320 - (n * w + ((int)gr.size() - 1) * 12) / 2, was = -1;
                for (int i = 0; i < n; ++i) {
                    if (ch[i].hits != hits[i]) { hits[i] = ch[i].hits; bar[i] = ch[i].on ? std::max(.4f, ch[i].vol) : 0; }
                    bar[i] = std::max(0.0f, bar[i] - .025f);
                    if (ch[i].group != was) { if (was >= 0) x += 12; was = ch[i].group; if (was >= 0 && was < (int)gr.size()) g.text(x, 292, gr[was].substr(0, 10), V::STEEL2); }
                    for (int y = 0; y < 13; ++y) g.fill(x, 286 - y * 4, w - 3, 3, y < (int)(bar[i] * 13 + .5f) ? (y > 10 ? V::CRIM3 : y > 7 ? V::GOLD2 : V::GREEN) : V::IND2);
                    x += w;
                }
            }
        }, b, 7);
        Leave leave{ *this };
        for (;;) {
            const int id = click();
            if (id == NEXT) { p.sound().setSfxMode(2); p.sound().setMusicMode(2); p.sound().stopMusic(); return; }
            if (id == EFFECT) { p.sound().stopMusic(); heard = false; m.noise.play(Noise::CHORD); }
            else if (id == PORT) items[3].name = kPort[port ^= 1]; else if (id == IRQ) items[4].name = kIrq[irq ^= 1]; else if (id == DMA) items[5].name = kDma[dma ^= 1];
            else if (id < 3) { p.choice["music"] = kMode[id]; heard = true; std::fill(bar.begin(), bar.end(), 0.f); for (int i = 0; i < 3; ++i) items[i].chosen = i == id; p.sound().setMusicMode(kMode[id]); p.sound().playTrack(TrackId::STAGE1); }
        }
    }
    Result finish() {
        turn([this] {
            wall(); foot(false, false); g.window(16, 12, 608, 356, p.L("SETUP COMPLETE", "INSTALACJA ZAKOŃCZONA"));
            cut("CR05", { 330, 66, 224, 264 }, 32, 50);
            g.group(270, 48, 338, 268, p.L("RUSTY IS READY", "RUSTY JEST GOTOWA"));
            const std::string rows[4][2] = { { p.L("Directory", "Katalog"), "C:\\RUSTY94" }, { p.L("Installed", "Pakiet"), full ? p.L("full, 129 MB", "pełny, 129 MB") : p.L("standard, 39 MB", "podstawowy, 39 MB") }, { p.L("Music", "Muzyka"), p.soundName(p.choice["music"]) }, { p.L("Display", "Obraz"), p.choice["picture"] == 3 ? "SVGA HiColor" : "PC-98 640x200" } };
            for (int i = 0; i < 4; ++i) { g.text(280, 80 + i * 18, rows[i][0], V::STEEL2); g.text(368, 80 + i * 18, ":", V::STEEL2); g.text(384, 80 + i * 18, rows[i][1], V::WHITE); }
            g.lines(280, 164, 320, p.L("To start it from DOS, type:", "Tak uruchomisz ją z DOS-u:"), V::STEEL3);
            g.well(280, 188, 318, 60); g.text(292, 198, "C:\\>CD \\RUSTY94", V::STEEL3); g.text(292, 218, "C:\\RUSTY94>RUSTY94", V::WHITE); if (std::fmod(m.now, .53) < .27) g.fill(292 + 18 * 8, 231, 8, 2, V::WHITE);
            g.lines(280, 260, 320, p.L("Type MENU if you'd rather point and choose. Good luck in there.", "Wolisz wybierać z listy? Wpisz MENU.\nPowodzenia w zamku."), V::CYAN);
        }, { push(270, 328, 160, p.L("&Exit to DOS", "&Wyjdź do DOS-u"), TOMENU), push(448, 328, 160, p.L("&Play now >", "&Graj teraz >"), GO, true) }, 1);
        return click() == GO ? PLAY : MENU;
    }
};
